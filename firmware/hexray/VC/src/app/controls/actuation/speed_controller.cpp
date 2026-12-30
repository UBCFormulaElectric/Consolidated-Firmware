#include "app_math.hpp"
#include "controls/actuation/speed_controller.hpp"
#include "controls/params.hpp"
#include "controls/controls_debug.h"
#include <algorithm>
#include <array>

using namespace app::controls::params;

namespace app::controls::actuation::speed_controller
{
// Kp 0.1 / Ki 1.0 (was 0.2 / 4.0): the wheel speeds are up to 10 ms old (inverter ActualVelocity every 10 ms, not
// synchronized) and the torque request takes 3-8 ms more. The old gains have a ~14 Hz limit cycle in the sim with that
// delay; these pass with up to 20 ms of wheel speed delay at no cost in lap time.
static constexpr app::PID::Config PID_SPEED_config{
    .Kp               = 0.1f,
    .Ki               = 1.0f,
    .Kd               = 0.0f,
    .Kb               = 0.0f,
    .Kff              = 1.0f,
    .smoothing_coeff  = 1.0f,
    .out_max          = 21.0f,
    .out_min          = -15.0f,
    .max_integral     = 21.0f,
    .min_integral     = -15.0f,
    .clamp_output     = true,
    .clamp_integral   = true,
    .back_calculation = false,
    .feed_forward     = true,
    .sample_time      = 0.01f // 10 ms sample time (100 Hz)
};

DTCM static PID pid_fl(PID_SPEED_config);
DTCM static PID pid_fr(PID_SPEED_config);
DTCM static PID pid_rl(PID_SPEED_config);
DTCM static PID pid_rr(PID_SPEED_config);

static float motorTorque(
    PID        &pid,
    const float motor_omega_setpoint_radps,
    const float motor_omega_radps,
    const float tire_ffb_Nm,
    const float alpha_rad,
    const float torque_max_Nm,
    const float torque_min_Nm)
{
    // The tire feedforward goes in as the PID's disturbance input, and the result is limited to this wheel's torque
    // limits.
    return std::clamp(
        pid.compute(
            motor_omega_setpoint_radps, motor_omega_radps,
            [&](const float Kp, const float Ki, const float Kd)
            {
                const float p_gs = std::max(1.0f - 3.0f * std::abs(alpha_rad), 0.3f);
                // Full Ki up to 0.05 rad, then down to 0 at 0.15 rad: a tire at its lateral limit gives almost no
                // longitudinal stiffness, and the integrator hunts against it
                const float i_gs = app::math::linearDerating(std::abs(alpha_rad), 1.0f, 0.05f, 0.15f);
                return std::array<float, 3>{ { p_gs * Kp, i_gs * Ki, Kd } };
            },
            tire_ffb_Nm),
        torque_min_Nm, torque_max_Nm);
}

static float calculateTireForceFeedback(const float fx_N, const float radial_deflection_m, const float my_Nm)
{
    const float loaded_radius_m = std::fmax(WHEEL_RADIUS_m - radial_deflection_m, 0.0f);
    const float wheel_torque_Nm = my_Nm - fx_N * loaded_radius_m;
    return -wheel_torque_Nm / GEAR_RATIO;
}

wheel_set<float> computeTorque(
    const wheel_set<float> &motor_omega_setpoint_radps,
    const wheel_set<float> &motor_omega_radps,
    const wheel_set<float> &fx_N,
    const wheel_set<float> &radial_deflection_m,
    const wheel_set<float> &my_Nm,
    const wheel_set<float> &alpha_rad,
    const wheel_set<float> &torque_max_Nm,
    const wheel_set<float> &torque_min_Nm)
{
    const wheel_set<float> tire_ffb_Nm = {
        .fl = calculateTireForceFeedback(fx_N.fl, radial_deflection_m.fl, my_Nm.fl),
        .fr = calculateTireForceFeedback(fx_N.fr, radial_deflection_m.fr, my_Nm.fr),
        .rl = calculateTireForceFeedback(fx_N.rl, radial_deflection_m.rl, my_Nm.rl),
        .rr = calculateTireForceFeedback(fx_N.rr, radial_deflection_m.rr, my_Nm.rr),
    };

    const wheel_set<float> motor_torque_Nm = {
        .fl = motorTorque(
            pid_fl, motor_omega_setpoint_radps.fl, motor_omega_radps.fl, tire_ffb_Nm.fl, alpha_rad.fl, torque_max_Nm.fl,
            torque_min_Nm.fl),
        .fr = motorTorque(
            pid_fr, motor_omega_setpoint_radps.fr, motor_omega_radps.fr, tire_ffb_Nm.fr, alpha_rad.fr, torque_max_Nm.fr,
            torque_min_Nm.fr),
        .rl = motorTorque(
            pid_rl, motor_omega_setpoint_radps.rl, motor_omega_radps.rl, tire_ffb_Nm.rl, alpha_rad.rl, torque_max_Nm.rl,
            torque_min_Nm.rl),
        .rr = motorTorque(
            pid_rr, motor_omega_setpoint_radps.rr, motor_omega_radps.rr, tire_ffb_Nm.rr, alpha_rad.rr, torque_max_Nm.rr,
            torque_min_Nm.rr),
    };

    motor_omega_setpoint_radps.copyTo(tv_debug_data.speed_ctrl.motor_omega_setpoint_radps);
    tire_ffb_Nm.copyTo(tv_debug_data.speed_ctrl.tire_ffb_Nm);
    motor_torque_Nm.copyTo(tv_debug_data.speed_ctrl.desired_torque_Nm);

    return motor_torque_Nm;
}

void reset()
{
    pid_fl.reset();
    pid_fr.reset();
    pid_rl.reset();
    pid_rr.reset();
}

} // namespace app::controls::actuation::speed_controller
