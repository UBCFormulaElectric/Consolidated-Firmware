#pragma once

#include <stdbool.h> // Simulink parses this header as C, where bool needs stdbool.h
#include <stdint.h>

#include "controls_debug.h" // debug bus types (same folder: Simulink only searches this folder)

#ifdef __cplusplus
extern "C"
{
#endif
    /**
     * Matlab wrapper for the full controller: estimator, update (high level controller + optimizer) and kappaUpdate
     * (motor speed setpoints + speed controller with the tire force feedforward + power limits)
     * All inputs are in the plant's SAE frame (y right); the accelerations are in g, apps and brake are 0..1, and the
     * wheel speeds are converted to motor speeds inside. v_x / v_y are not inputs: the estimator calculates them. The
     * slip targets, speed setpoints, tire feedforward and torque limits are in debug. regen_mode is a
     * app::controls::RegenMode value (0 off, 1 one-pedal, 2 blended) and selects the pedal map (driver_sim: the Regen
     * drop-down of the controller block, through veh.REGEN_MODE). drive_mode is a can_utils::DriveMode value
     * (0 vanilla, 1 track, 2 acceleration) and selects the optimizer weights (driver_sim: the Drive mode drop-down,
     * through veh.DRIVE_MODE).
     */
    void update_matlab(
        double       r_radps,
        double       ax_g,
        double       ay_g,
        double       apps,
        double       brake,
        double       steering_wheel_angle_rad,
        double       gps_vx_mps,
        double       gps_vy_mps,
        bool         enable_gps,
        const double wheel_omega_radps[4],
        double       discharge_limit_W,
        double       charge_limit_W,
        int32_t      regen_mode,
        int32_t      drive_mode,
        double       torque_request_Nm[4],
        tv_debug    *debug);
#ifdef __cplusplus
}
#endif
