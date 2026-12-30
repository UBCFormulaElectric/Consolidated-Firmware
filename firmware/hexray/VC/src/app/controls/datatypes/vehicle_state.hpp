#pragma once
#include "controls/datatypes/wheel_set.hpp"
#include "controls/params.hpp"
#include "controls/datatypes/decimal_dual.hpp"

namespace app::controls
{
struct VehicleState
{
    // state variables
    Pair<float>            v_mps{};
    Pair<float>            a_mps2{};
    float                  r_radps           = 0.0f;
    float                  apps              = 0.0f; // accelerator pedal, 0..1
    float                  brake             = 0.0f; // brake pedal, 0..1
    float                  charge_limit_W    = 0.0f; // battery power limits from the BMS
    float                  discharge_limit_W = 0.0f;
    wheel_set<float>       wheel_angle_rad{};   // road wheel steer angles
    wheel_set<float>       wheel_omega_radps{}; // wheel speeds
    wheel_set<float>       motor_omega_radps{}; // motor speeds
    wheel_set<float>       measured_kappa{};
    wheel_set<float>       wheel_Fz_N{};
    wheel_set<Pair<float>> v_tire{};
    wheel_set<float>       alpha{}; // tire slip angles (rad)
    float                  beta_rad = 0.0f;

    wheel_set<float> prev_motor_torque_Nm{};

    /**
     * @param tire_forces_N tire forces
     * @return Given certain tire forces, what would be the resulting yaw moment Mz about the CG?
     */
    template <DecimalOrDual F> [[nodiscard]] F estMz_Nm(wheel_set<Pair<F>> tire_forces_N) const
    {
        // TODO aligning moment contributions to the yaw moment equation
        // Tire forces are in each tire's (steered) frame; bring them into the body frame, i.e. rotate by
        // +wheel_angle_rad. rotate() goes body -> tire (by -wheel_angle_rad), so it is given the negated steer angles.
        // TODO: I dont like hidden state modification, this should return a new wheelset
        tire_forces_N.rotate(wheel_angle_rad);
        const F fl_moment =
            (params::DIST_FRONT_AXLE_CG_m * tire_forces_N.fl.y) - (params::HALF_TRACK_m * tire_forces_N.fl.x);
        const F fr_moment =
            (params::DIST_FRONT_AXLE_CG_m * tire_forces_N.fr.y) + (params::HALF_TRACK_m * tire_forces_N.fr.x);
        const F rl_moment =
            (-params::DIST_REAR_AXLE_CG_m * tire_forces_N.rl.y) - (params::HALF_TRACK_m * tire_forces_N.rl.x);
        const F rr_moment =
            (-params::DIST_REAR_AXLE_CG_m * tire_forces_N.rr.y) + (params::HALF_TRACK_m * tire_forces_N.rr.x);
        return fl_moment + fr_moment + rl_moment + rr_moment;
    }
};
} // namespace app::controls
