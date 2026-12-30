#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include "io_math.hpp"
#include "util_utils.hpp"
#include "controls/controls_debug.h"
#include "controls/estimation/state_estimator.hpp"
#include "controls/estimation/steering_model.hpp"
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
        const auto  vx_val_mps = static_cast<float>(autodiff::val(vx_mps));
        const auto  fz_N       = vehicle_state.estFz_N();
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
                             std::abs(vehicle_state.ax_mps2) < ZERO_SPEED_ACCEL_mps2;
        const bool vy_zero = std::abs(vehicle_state.ay_mps2) < ZERO_SPEED_ACCEL_mps2 &&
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

    [[nodiscard]] VehicleState estimate(const Measurements &meas)
    {
        // Control inputs and vehicle snapshot (read by EKF callbacks)
        InputVector u = InputVector::Zero();
        u(U_R)        = meas.r_radps;
        u(U_AX)       = meas.ax_mps2;
        u(U_AY)       = meas.ay_mps2;

        vehicle_state = {
            .r_radps           = meas.r_radps,
            .ax_mps2           = meas.ax_mps2,
            .ay_mps2           = meas.ay_mps2,
            .apps              = meas.apps,
            .brake             = meas.brake,
            .charge_limit_W    = meas.charge_limit_W,
            .discharge_limit_W = meas.discharge_limit_W,
            .wheel_angle_rad   = app::controls::estimation::steering::wheelSteerAngles(meas.steering_wheel_angle_rad),
            .wheel_omega_radps = meas.wheel_omega_radps,
            .prev_motor_torque_Nm = meas.motor_torque_request_Nm,
        };

        // Build per-sensor measurement vectors
        const auto wheelspeed_meas = WheelMeas(
            meas.wheel_omega_radps.fl, meas.wheel_omega_radps.fr, meas.wheel_omega_radps.rl, meas.wheel_omega_radps.rr);

        auto gps_meas = GpsMeas::none();
#ifdef TARGET_EMBEDDED
        if (meas.sbg_ekf_status == app::can_utils::VcEkfStatus::POSITION)
        {
            gps_meas = GpsMeas(meas.gps_vx_mps, meas.gps_vy_mps);
        }
#else
        if (meas.enable_gps)
        {
            gps_meas = GpsMeas(meas.gps_vx_mps, meas.gps_vy_mps);
        }
#endif

        const auto [vx_zero, vy_zero]         = updateZeroSpeed();
        auto zerospeed_meas                   = ZspeedMeas(0.0f, 0.0f);
        zerospeed_meas.valid[0]               = vx_zero;
        zerospeed_meas.valid[1]               = vy_zero;
        tv_debug_data.ekf_info.zero_vx_active = vx_zero ? 1.0f : 0.0f;
        tv_debug_data.ekf_info.zero_vy_active = vy_zero ? 1.0f : 0.0f;

        // Run EKF predict + update
        const Filter::Measurements z               = { wheelspeed_meas, gps_meas, zerospeed_meas };
        const StateVector          estimated_state = filter_.estimated_states(u, z);

        // Publish debug signals and return updated state
        tv_debug_data.ekf_info.est_vx_mps = estimated_state(VX);
        tv_debug_data.ekf_info.est_vy_mps = estimated_state(VY);

        const Covariance &P                  = filter_.covariance();
        tv_debug_data.ekf_info.covariance[0] = P(0, 0);
        tv_debug_data.ekf_info.covariance[1] = P(0, 1);
        tv_debug_data.ekf_info.covariance[2] = P(1, 0);
        tv_debug_data.ekf_info.covariance[3] = P(1, 1);

        vehicle_state.vx_mps = estimated_state(VX);
        vehicle_state.vy_mps = estimated_state(VY);

        return vehicle_state;
    }

    const Covariance &covariance()
    {
        return filter_.covariance();
    }
} // namespace state_estimator
} // namespace app::controls::estimation
