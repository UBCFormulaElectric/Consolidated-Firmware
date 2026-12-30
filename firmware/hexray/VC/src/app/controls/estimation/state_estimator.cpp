#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include "io_math.hpp"
#include "util_utils.hpp"
#include "controls/controls_debug.h"
#include "controls/estimation/state_estimator.hpp"
#include "controls/estimation/steering_model.hpp"
#include "controls/estimation/tire_model.hpp"
#include "controls/params.hpp"
#include "controls/datatypes/pair.hpp"

using namespace app::controls::params;

namespace app::controls::estimation
{
namespace
{
    using namespace state_estimator;

    // -------------------------------------------------------------------------
    // Types, Indices, and Shared Internal State
    // -------------------------------------------------------------------------

    // Latest vehicle snapshot, shared with the EKF measurement and noise callbacks.
    DTCM_BSS VehicleState vehicle_state{};

    // -------------------------------------------------------------------------
    // Vehicle Dynamics Helpers
    // -------------------------------------------------------------------------

    [[nodiscard]] float safeVx(const float vx_mps)
    {
        if (std::fabs(vx_mps) >= params::SMALL_EPSILON)
            return vx_mps;
        return vx_mps < 0.0f ? -params::SMALL_EPSILON : params::SMALL_EPSILON;
    }

    // AERODYNAMIC EFFECTS
    // these might use internal state later??
    [[nodiscard]] constexpr float dynamicCOPFront()
    {
        return 1.0f - params::COP_REAR;
    }
    [[nodiscard]] constexpr float dynamicCOPRight()
    {
        return params::COP_RIGHT;
    }
    [[nodiscard, maybe_unused]] constexpr float estDragFx_N(const float vx_mps)
    {
        return 0.5f * params::AIR_DENSITY_kgpm3 * params::FRONTAL_AREA_m2 * params::DRAG_COEFF * vx_mps * vx_mps;
    }
    [[nodiscard]] constexpr float estDownforceFz_N(const float vx_mps)
    {
        return 0.5f * params::AIR_DENSITY_kgpm3 * params::FRONTAL_AREA_m2 * params::LIFT_COEFF * vx_mps * vx_mps;
    }

    // =============================================================================
    // VEHICLE DYNAMICS - VERTICAL LOAD TRANSFER
    // Reference: https://www.zotero.org/groups/5809911/vehicle_controls_2024/items/N4TQBR67/reader
    // =============================================================================

    /**
     * Longitudinal load transfer component (page 21)
     * Positive long_accel transfers load to rear axle
     * @return Load transfer force (N)
     */
    [[nodiscard]] constexpr float longAccelTermVerticalForce(const float ax_mps2)
    {
        return (params::CAR_MASS_AT_CG_kg * ax_mps2 * params::DIST_HEIGHT_CG_m) / params::WHEELBASE_m;
    }
    /**
     * Lateral load transfer component (page 21)
     * Transfers load to outside wheels during cornering
     * @return Load transfer force per side (N)
     */
    [[nodiscard]] constexpr float latAccelTermVerticalForce(const float ay_mps2)
    {
        return (params::CAR_MASS_AT_CG_kg * ay_mps2 * params::DIST_HEIGHT_CG_m) / (2.0f * params::TRACK_WIDTH_m);
    }

    [[nodiscard]] wheel_set<float> estFz_N(const Pair<float> &a_mps2, const float vx_mps)
    {
        // static loads
        static constexpr float STATIC_FRONT_AXLE_LOAD_N =
            params::CAR_WEIGHT_N * (params::DIST_REAR_AXLE_CG_m / params::WHEELBASE_m);
        static constexpr float STATIC_REAR_AXLE_LOAD_N =
            params::CAR_WEIGHT_N * (params::DIST_FRONT_AXLE_CG_m / params::WHEELBASE_m);
        static constexpr float STATIC_FRONT_WHEEL_LOAD_N = 0.5f * STATIC_FRONT_AXLE_LOAD_N;
        static constexpr float STATIC_REAR_WHEEL_LOAD_N  = 0.5f * STATIC_REAR_AXLE_LOAD_N;

        // load transfer
        const float long_load_transfer_N = longAccelTermVerticalForce(a_mps2.x);
        const float lat_load_transfer_N  = latAccelTermVerticalForce(a_mps2.y);

        // downforce and cop components
        const float downforce_N = estDownforceFz_N(vx_mps);
        // Assuming COP is a fraction of the total downforce
        const float front_cop = dynamicCOPFront(), rear_cop = 1.0f - front_cop, right_cop = dynamicCOPRight(),
                    left_cop = 1.0f - right_cop;
        return {
            .fl = std::fmax(
                0.0f, STATIC_FRONT_WHEEL_LOAD_N - (0.5f * long_load_transfer_N) - lat_load_transfer_N +
                          downforce_N * front_cop * left_cop),
            .fr = std::fmax(
                0.0f, STATIC_FRONT_WHEEL_LOAD_N - (0.5f * long_load_transfer_N) + lat_load_transfer_N +
                          downforce_N * front_cop * right_cop),
            .rl = std::fmax(
                0.0f, STATIC_REAR_WHEEL_LOAD_N + (0.5f * long_load_transfer_N) - lat_load_transfer_N +
                          downforce_N * rear_cop * left_cop),
            .rr = std::fmax(
                0.0f, STATIC_REAR_WHEEL_LOAD_N + (0.5f * long_load_transfer_N) + lat_load_transfer_N +
                          downforce_N * rear_cop * right_cop),
        };
    }

    [[nodiscard]] wheel_set<float> motorOmegas(const wheel_set<float> &wheel_omega_radps)
    {
        return {
            .fl = wheel_omega_radps.fl * GEAR_RATIO,
            .fr = wheel_omega_radps.fr * GEAR_RATIO,
            .rl = wheel_omega_radps.rl * GEAR_RATIO,
            .rr = wheel_omega_radps.rr * GEAR_RATIO,
        };
    }

    /**
     * @return vector of vy each in the frame of the respective tire
     */
    [[nodiscard]] wheel_set<Pair<float>>
        vInTireFrame(const Pair<float> &v_mps, const float r_radps, const wheel_set<float> &wheel_angle_rad)
    {
        wheel_set<Pair<float>> v = {
            {
                v_mps.x - r_radps * params::HALF_TRACK_m,
                v_mps.y + r_radps * params::DIST_FRONT_AXLE_CG_m,
            },
            {
                v_mps.x - r_radps * -params::HALF_TRACK_m,
                v_mps.y + r_radps * params::DIST_FRONT_AXLE_CG_m,
            },
            {
                v_mps.x - r_radps * params::HALF_TRACK_m,
                v_mps.y + r_radps * -params::DIST_FRONT_AXLE_CG_m,
            },
            {
                v_mps.x - r_radps * -params::HALF_TRACK_m,
                v_mps.y + r_radps * -params::DIST_FRONT_AXLE_CG_m,
            },
        };
        v.rotate(wheel_angle_rad);
        return v;
    }

    [[nodiscard]] wheel_set<float> alphas(const wheel_set<Pair<float>> &v_tire)
    {
        // v_tire has already rotated each wheel velocity by its steer angle, so steer must not be
        // subtracted again here. The tire fit uses the TYDEX / ISO-W convention alpha = -atan(v_y / |v_x|) (positive
        // alpha -> positive Fy), with |v_x| floored so near-standstill noise in v_y / yaw rate cannot produce
        // +-90 deg slip angles.
        const auto &[fl_v, fr_v, rl_v, rr_v] = v_tire;
        const auto slipAngle                 = [](const Pair<float> &v)
        { return -std::atan2(v.y, std::max(std::abs(v.x), params::SLIP_REGULARIZATION_SPEED_mps)); };
        return { slipAngle(fl_v), slipAngle(fr_v), slipAngle(rl_v), slipAngle(rr_v) };
    }

    /**
     * Measured slip ratios (not the setpoints): kappa = (omega * R_e - v_x) / max(|v_x|,
     * SLIP_REGULARIZATION_SPEED_mps), from the measured wheel speeds and each wheel's estimated v_x in its tire frame.
     * Same R_e and regularization as the controller's motor speed setpoints, so the two are directly comparable.
     */
    [[nodiscard]] wheel_set<float> measuredKappas(
        const wheel_set<float>       &wheel_omega_radps,
        const wheel_set<float>       &fz_N,
        const wheel_set<Pair<float>> &v_tire)
    {
        const auto slipRatio = [](const float omega_radps, const float fz, const float v_long_mps)
        {
            const float rolling_radius_m  = estimation::tire_model.effectiveRollingRadius_m(fz, std::abs(v_long_mps));
            const float v_regularized_mps = std::max(std::abs(v_long_mps), params::SLIP_REGULARIZATION_SPEED_mps);
            return (omega_radps * rolling_radius_m - v_long_mps) / v_regularized_mps;
        };
        return {
            .fl = slipRatio(wheel_omega_radps.fl, fz_N.fl, v_tire.fl.x),
            .fr = slipRatio(wheel_omega_radps.fr, fz_N.fr, v_tire.fr.x),
            .rl = slipRatio(wheel_omega_radps.rl, fz_N.rl, v_tire.rl.x),
            .rr = slipRatio(wheel_omega_radps.rr, fz_N.rr, v_tire.rr.x),
        };
    }

    /**
     * Get body slip
     * @return
     */
    [[nodiscard]] float estBeta_rad(const Pair<float> &v_mps)
    {
        return std::atan2(v_mps.y, safeVx(v_mps.x));
    }

    using StateInput  = Filter::state_inp_mtx;
    using State       = Filter::state_mtx;
    using StateVector = Filter::N_1;
    using InputVector = Filter::U_1;

    using WheelMeas  = Filter::Measurement<WHEEL_DIM>;
    using GpsMeas    = Filter::Measurement<GPS_DIM>;
    using ZspeedMeas = Filter::Measurement<ZSPEED_DIM>;

    // Augmented state-input vector indices [v_x, v_y, r, a_x, a_y]
    constexpr Eigen::Index VX = 0;
    constexpr Eigen::Index VY = 1;
    constexpr Eigen::Index R  = 2;
    constexpr Eigen::Index AX = 3;
    constexpr Eigen::Index AY = 4;

    // Control input vector indices [r, a_x, a_y]
    constexpr Eigen::Index U_R  = 0;
    constexpr Eigen::Index U_AX = 1;
    constexpr Eigen::Index U_AY = 2;

    constexpr float ESTIMATOR_DT_s = 0.01f; // Matches the 100 Hz control task.

    // -------------------------------------------------------------------------
    // Predict Step
    // -------------------------------------------------------------------------

    [[nodiscard]] Filter::N_N processNoise()
    {
        return Filter::N_1(0.0001f, 0.0001f).asDiagonal();
    }

    [[nodiscard]] DecimalDual<float> stateTransitionVx(const StateInput &x)
    {
        const DecimalDual<float> &vx_mps  = x(VX);
        const DecimalDual<float> &vy_mps  = x(VY);
        const DecimalDual<float> &r_radps = x(R);
        const DecimalDual<float> &ax_mps2 = x(AX);

        const DecimalDual<float> pred_vx_mps = vx_mps + (ESTIMATOR_DT_s * (ax_mps2 + (vy_mps * r_radps)));
        tv_debug_data.ekf_info.pred_vx_mps   = autodiff::val(pred_vx_mps);

        return pred_vx_mps;
    }

    [[nodiscard]] DecimalDual<float> stateTransitionVy(const StateInput &x)
    {
        const DecimalDual<float> &vx_mps  = x(VX);
        const DecimalDual<float> &vy_mps  = x(VY);
        const DecimalDual<float> &r_radps = x(R);
        const DecimalDual<float> &ay_mps2 = x(AY);

        const DecimalDual<float> pred_vy_mps = vy_mps + (ESTIMATOR_DT_s * (ay_mps2 - (vx_mps * r_radps)));
        tv_debug_data.ekf_info.pred_vy_mps   = autodiff::val(pred_vy_mps);

        return pred_vy_mps;
    }

    const Filter::PredictStep predict = { { stateTransitionVx, stateTransitionVy } };

    // -------------------------------------------------------------------------
    // Wheelspeed Update Step
    // -------------------------------------------------------------------------
    // Measurement: the four wheel angular velocities [fl, fr, rl, rr] in rad/s (from the inverters).
    // h maps the predicted body velocity to the angular velocity each wheel would have if it rolled without slip:
    //   1. velocity of the wheel centre (rigid body, ISO axes: x forward, y left, yaw rate r positive CCW)
    //        v_x,i = v_x - r * y_i        v_y,i = v_y + r * x_i
    //   2. component along the wheel's rolling direction (rotate by the wheel's steer angle delta_i)
    //        v_long,i = v_x,i * cos(delta_i) + v_y,i * sin(delta_i)
    //   3. angular velocity  omega_i = v_long_i / R_e,i
    // Same convention as VehicleState::vInTireFrame().
    // R_e is the effective rolling radius, the same one kappaUpdate() uses to turn speed back into a wheel speed
    // request. Using the unloaded radius here would bias v_x ~2% high, and the speed controller would chase it.

    constexpr std::array<app::controls::Pair<float>, WHEEL_DIM> WHEEL_POSITIONS = { {
        { DIST_FRONT_AXLE_CG_m, HALF_TRACK_m },  // fl
        { DIST_FRONT_AXLE_CG_m, -HALF_TRACK_m }, // fr
        { -DIST_REAR_AXLE_CG_m, HALF_TRACK_m },  // rl
        { -DIST_REAR_AXLE_CG_m, -HALF_TRACK_m }, // rr
    } };

    // Variance of each wheel's angular velocity: R = WHEEL_VAR * (1 + WHEEL_VAR_PER_TORQUE2 * T^2), T = the wheel's
    // last motor torque request. The model assumes free rolling, but under torque the measured speed includes slip
    // (~5-10 % near the tire's peak). So a wheel without torque corrects the estimate, and a wheel with torque has
    // little effect (T = 10 Nm: R = 968)
    constexpr float WHEEL_VAR             = 8.0f; // base gain
    constexpr float WHEEL_VAR_PER_TORQUE2 = 1.2f; // scheduled

    [[nodiscard]] Filter::M_M<WHEEL_DIM> wheelspeedMeasNoise()
    {
        const auto variance = [](const float torque_Nm)
        { return WHEEL_VAR * (1.0f + WHEEL_VAR_PER_TORQUE2 * torque_Nm * torque_Nm); };

        const auto &t = vehicle_state.prev_motor_torque_Nm;
        return Filter::M_1<WHEEL_DIM>(variance(t.fl), variance(t.fr), variance(t.rl), variance(t.rr)).asDiagonal();
    }

    // One h function per wheel; WHEEL selects the row (FL, FR, RL, RR).
    template <Wheel WHEEL> [[nodiscard]] DecimalDual<float> wheelspeedMeas(const State &x)
    {
        const DecimalDual<float> &vx_mps          = x(VX);
        const DecimalDual<float> &vy_mps          = x(VY);
        const float               r_radps         = vehicle_state.r_radps;
        const float               wheel_angle_rad = vehicle_state.wheel_angle_rad[WHEEL];

        const auto              &pos_m        = WHEEL_POSITIONS[static_cast<std::size_t>(WHEEL)];
        const DecimalDual<float> vx_i_mps     = vx_mps - r_radps * pos_m.y;
        const DecimalDual<float> vy_i_mps     = vy_mps + r_radps * pos_m.x;
        const auto [s, c]                     = io::math::fast::sincos(wheel_angle_rad);
        const DecimalDual<float> v_long_i_mps = vx_i_mps * c + vy_i_mps * s;

        // Same load model and radius as kappaUpdate(). R_e is held constant for the Jacobian (its v_x dependence is
        // tiny).
        const float vx_val_mps = static_cast<float>(autodiff::val(vx_mps));
        const auto  fz_N       = estFz_N(vehicle_state.a_mps2, vx_val_mps);
        const float re_m       = tire_model.effectiveRollingRadius_m(fz_N[WHEEL], std::abs(vx_val_mps));

        const DecimalDual<float> pred_wheel_omega_radps = v_long_i_mps / re_m;
        tv_debug_data.ekf_info.pred_wheel_omega_radps[static_cast<std::size_t>(WHEEL)] =
            autodiff::val(pred_wheel_omega_radps);
        return pred_wheel_omega_radps;
    }

    const Filter::UpdateStep<WHEEL_DIM> wheelspeedUpdate = {
        .h                     = { { wheelspeedMeas<Wheel::FL>, wheelspeedMeas<Wheel::FR>, wheelspeedMeas<Wheel::RL>,
                                     wheelspeedMeas<Wheel::RR> } },
        .R                     = wheelspeedMeasNoise, // gain-scheduled each cycle from prev_motor_torque_Nm
        .innovation_gate_thres = 9.0f,
    };

    // -------------------------------------------------------------------------
    // GPS Update Step
    // -------------------------------------------------------------------------

    [[nodiscard]] Filter::M_M<GPS_DIM> gpsMeasNoise()
    {
        return Filter::M_1<GPS_DIM>(0.001f, 0.001f).asDiagonal();
    }

    [[nodiscard]] DecimalDual<float> gpsMeasVx(const State &x)
    {
        return x(VX);
    }

    [[nodiscard]] DecimalDual<float> gpsMeasVy(const State &x)
    {
        return x(VY);
    }

    const Filter::UpdateStep<GPS_DIM> gpsUpdate = {
        .h = { { gpsMeasVx, gpsMeasVy } },
        .R = gpsMeasNoise,
    };

    // -------------------------------------------------------------------------
    // Zero-Speed Update Step
    // -------------------------------------------------------------------------
    // Zero-speed detection, separately for each axis.
    //   v_x = 0: wheels stopped AND no longitudinal acceleration AND accelerator released. The a_x check rejects a
    //            locked-wheel skid, where the wheels read 0 but the car is still decelerating. The accelerator check
    //            keeps the row off at a launch. The brake pedal is not checked, so the driver does not have to hold the
    //            brake at standstill.
    //   v_y = 0: no lateral acceleration AND no yaw rate, at any speed. With no lateral tire force and no yaw moment
    //            the slip angles are ~0, so v_y is ~0 (e.g. driving or accelerating in a straight line). Rejects the
    //            car sliding sideways, which needs lateral tire force. No pedal check.
    // Thresholds are sized for worst-case sensor noise (wheel speed sigma 0.5 rad/s, acceleration sigma 0.8 m/s^2 with
    // a 0.6 m/s^2 bias) so the checks still pass at standstill. A locked-wheel skid (a_x ~ -8 m/s^2) is still rejected.
    // TODO: Tune the thresholds on the actual car

    constexpr float    ZERO_SPEED_WHEEL_radps = 1.5f; // 3 sigma of wheel speed noise, ~0.35 m/s at the tire
    constexpr float    ZERO_SPEED_ACCEL_mps2  = 2.0f; // bias + ~1.75 sigma of acceleration noise
    constexpr float    ZERO_SPEED_YAW_radps   = 0.1f;
    constexpr float    ZERO_SPEED_MAX_APPS    = 0.02f; // accelerator pedal, 0..1
    constexpr uint32_t ZERO_SPEED_CONFIRM     = 4U;    // consecutive cycles (40 ms at 100 Hz) before the row is used

    uint32_t vx_zero_cycles = 0U;
    uint32_t vy_zero_cycles = 0U;

    [[nodiscard]] Filter::M_M<ZSPEED_DIM> zeroSpeedMeasNoise()
    {
        return Filter::M_1<ZSPEED_DIM>(0.0001f, 0.01f).asDiagonal();
    }

    [[nodiscard]] DecimalDual<float> zeroSpeedMeasVx(const State &x)
    {
        return x(VX);
    }

    [[nodiscard]] DecimalDual<float> zeroSpeedMeasVy(const State &x)
    {
        return x(VY);
    }

    const Filter::UpdateStep<ZSPEED_DIM> zeroSpeedUpdate = {
        .h = { { zeroSpeedMeasVx, zeroSpeedMeasVy } },
        .R = zeroSpeedMeasNoise,
    };

    [[nodiscard]] bool wheelsStopped()
    {
        const auto &w = vehicle_state.wheel_omega_radps;
        return std::abs(w.fl) < ZERO_SPEED_WHEEL_radps && std::abs(w.fr) < ZERO_SPEED_WHEEL_radps &&
               std::abs(w.rl) < ZERO_SPEED_WHEEL_radps && std::abs(w.rr) < ZERO_SPEED_WHEEL_radps;
    }

    // Counts consecutive true cycles; returns true once the condition has held for ZERO_SPEED_CONFIRM cycles.
    [[nodiscard]] bool confirm(uint32_t &cycles, const bool condition)
    {
        cycles = condition ? std::min(cycles + 1U, ZERO_SPEED_CONFIRM) : 0U;
        return cycles >= ZERO_SPEED_CONFIRM;
    }

    // Call once per estimate() cycle. Returns which axes are confirmed at zero velocity: {v_x, v_y}.
    [[nodiscard]] std::array<bool, ZSPEED_DIM> updateZeroSpeed()
    {
        const bool vx_zero = wheelsStopped() && vehicle_state.apps < ZERO_SPEED_MAX_APPS &&
                             std::abs(vehicle_state.a_mps2.x) < ZERO_SPEED_ACCEL_mps2;
        const bool vy_zero = std::abs(vehicle_state.a_mps2.y) < ZERO_SPEED_ACCEL_mps2 &&
                             std::abs(vehicle_state.r_radps) < ZERO_SPEED_YAW_radps;

        return { { confirm(vx_zero_cycles, vx_zero), confirm(vy_zero_cycles, vy_zero) } };
    }

    // -------------------------------------------------------------------------
    // Filter Construction
    // -------------------------------------------------------------------------

    const Filter::UpdateSteps updateSteps = { wheelspeedUpdate, gpsUpdate, zeroSpeedUpdate };

    [[nodiscard]] Filter createFilter()
    {
        return Filter(predict, processNoise(), updateSteps);
    }
} // namespace

namespace state_estimator
{
    Filter filter_ = createFilter();

    void resetFilter()
    {
        vehicle_state  = {};
        filter_        = createFilter();
        vx_zero_cycles = 0U;
        vy_zero_cycles = 0U;
    }

    [[nodiscard]] const VehicleState &estimate(const Measurements &meas)
    {
        // Control inputs and vehicle snapshot (read by EKF callbacks)
        InputVector u = InputVector::Zero();
        u(U_R)        = meas.r_radps;
        u(U_AX)       = meas.a_mps2.x;
        u(U_AY)       = meas.a_mps2.y;

        // Pre-EKF: populate velocity-independent measurements and derived fields
        const wheel_set<float> wheel_angle_rad   = steering::wheelSteerAngles(meas.steering_wheel_angle_rad);
        const wheel_set<float> motor_omega_radps = motorOmegas(meas.wheel_omega_radps);

        vehicle_state.a_mps2               = meas.a_mps2;
        vehicle_state.r_radps              = meas.r_radps;
        vehicle_state.apps                 = meas.apps;
        vehicle_state.brake                = meas.brake;
        vehicle_state.charge_limit_W       = meas.charge_limit_W;
        vehicle_state.discharge_limit_W    = meas.discharge_limit_W;
        vehicle_state.wheel_angle_rad      = wheel_angle_rad;
        vehicle_state.wheel_omega_radps    = meas.wheel_omega_radps;
        vehicle_state.motor_omega_radps    = motor_omega_radps;
        vehicle_state.prev_motor_torque_Nm = meas.motor_torque_request_Nm;

        // Build per-sensor measurement vectors
        const auto wheelspeed_meas = WheelMeas(
            meas.wheel_omega_radps.fl, meas.wheel_omega_radps.fr, meas.wheel_omega_radps.rl, meas.wheel_omega_radps.rr);

        auto gps_meas = GpsMeas::none();
#ifdef TARGET_EMBEDDED
        if (meas.sbg_ekf_status == app::can_utils::VcEkfStatus::POSITION)
        {
            gps_meas = GpsMeas(meas.gps_v_mps.x, meas.gps_v_mps.y);
        }
#else
        if (meas.enable_gps)
        {
            gps_meas = GpsMeas(meas.gps_v_mps.x, meas.gps_v_mps.y);
        }
#endif

        const auto [vx_zero, vy_zero] = updateZeroSpeed();
        auto zerospeed_meas           = ZspeedMeas(0.0f, 0.0f);
        zerospeed_meas.valid[0]       = vx_zero;
        zerospeed_meas.valid[1]       = vy_zero;

        // Run EKF predict + update
        const Filter::Measurements z               = { wheelspeed_meas, gps_meas, zerospeed_meas };
        const StateVector          estimated_state = filter_.estimated_states(u, z);

        // Post-EKF: compute velocity-dependent fields in compiler-enforced dependency order
        const Pair<float>            v_mps          = { estimated_state(VX), estimated_state(VY) };
        const wheel_set<float>       wheel_Fz_N     = estFz_N(meas.a_mps2, v_mps.x);
        const wheel_set<Pair<float>> v_tire         = vInTireFrame(v_mps, meas.r_radps, wheel_angle_rad);
        const wheel_set<float>       alpha          = alphas(v_tire);
        const wheel_set<float>       measured_kappa = measuredKappas(meas.wheel_omega_radps, wheel_Fz_N, v_tire);
        const float                  beta_rad       = estBeta_rad(v_mps);

        vehicle_state.v_mps          = v_mps;
        vehicle_state.wheel_Fz_N     = wheel_Fz_N;
        vehicle_state.v_tire         = v_tire;
        vehicle_state.alpha          = alpha;
        vehicle_state.measured_kappa = measured_kappa;
        vehicle_state.beta_rad       = beta_rad;

        // Publish debug signals and return updated state
        tv_debug_data.veh_state.beta_rad = vehicle_state.beta_rad;
        vehicle_state.alpha.copyTo(tv_debug_data.veh_state.alpha_rad);
        vehicle_state.wheel_Fz_N.copyTo(tv_debug_data.veh_state.fz_N);
        vehicle_state.measured_kappa.copyTo(tv_debug_data.veh_state.kappa_measured);

        tv_debug_data.ekf_info.zero_vx_active = vx_zero ? 1.0f : 0.0f;
        tv_debug_data.ekf_info.zero_vy_active = vy_zero ? 1.0f : 0.0f;

        tv_debug_data.ekf_info.est_vx_mps = estimated_state(VX);
        tv_debug_data.ekf_info.est_vy_mps = estimated_state(VY);

        const Covariance &P                  = filter_.covariance();
        tv_debug_data.ekf_info.covariance[0] = P(0, 0);
        tv_debug_data.ekf_info.covariance[1] = P(0, 1);
        tv_debug_data.ekf_info.covariance[2] = P(1, 0);
        tv_debug_data.ekf_info.covariance[3] = P(1, 1);

        return vehicle_state;
    }

    const Covariance &covariance()
    {
        return filter_.covariance();
    }
} // namespace state_estimator
} // namespace app::controls::estimation
