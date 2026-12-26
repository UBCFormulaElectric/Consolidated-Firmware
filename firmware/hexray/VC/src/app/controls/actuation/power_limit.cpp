#include "controls/actuation/power_limit.hpp"
#include "controls/controls_debug.h"
#include "controls/torque_limits.hpp"

namespace app::controls::actuation::power_limit
{

using Wheel = app::controls::Wheel;
using namespace app::controls::torque_limits;

namespace
{
    // Pack (electrical) power for a motor (mechanical) power: the pack gives more than the motors make in drive and
    // gets less than they give in regen.
    float packPower_W(const float motor_power_W)
    {
        return motor_power_W >= 0.0f ? motor_power_W / params::DRIVETRAIN_EFFICIENCY
                                     : motor_power_W * params::DRIVETRAIN_EFFICIENCY;
    }
} // namespace

wheel_set<float> limitPower(
    wheel_set<float> motor_omega_radps,
    wheel_set<float> motor_torque_Nm,
    wheel_set<float> torque_max_Nm,
    wheel_set<float> torque_min_Nm,
    float            discharge_limit_W,
    float            charge_limit_W)
{
    float sum_motor_omega_radps = 0;
    float motor_power_W         = 0;

    for (const Wheel wheel : { Wheel::FL, Wheel::FR, Wheel::RL, Wheel::RR })
    {
        sum_motor_omega_radps += motor_omega_radps[wheel];
        motor_power_W += motor_omega_radps[wheel] * motor_torque_Nm[wheel];
    }

    // The BMS limits are pack (electrical) power: compare the pack power, then turn the excess back into motor power
    const float desired_power_W = packPower_W(motor_power_W);
    float       delta_torque_Nm;

    if (desired_power_W < -1 * charge_limit_W)
    {
        // regen: motor power = pack power / efficiency
        delta_torque_Nm = (desired_power_W + charge_limit_W) / params::DRIVETRAIN_EFFICIENCY / sum_motor_omega_radps;
    }
    else if (desired_power_W > discharge_limit_W)
    {
        // drive: motor power = pack power * efficiency
        delta_torque_Nm = (desired_power_W - discharge_limit_W) * params::DRIVETRAIN_EFFICIENCY / sum_motor_omega_radps;
    }
    else
    {
        delta_torque_Nm = 0;
    }

    const wheel_set<float> limited_torque_Nm = {
        .fl = std::clamp(motor_torque_Nm.fl - delta_torque_Nm, torque_min_Nm.fl, torque_max_Nm.fl),
        .fr = std::clamp(motor_torque_Nm.fr - delta_torque_Nm, torque_min_Nm.fr, torque_max_Nm.fr),
        .rl = std::clamp(motor_torque_Nm.rl - delta_torque_Nm, torque_min_Nm.rl, torque_max_Nm.rl),
        .rr = std::clamp(motor_torque_Nm.rr - delta_torque_Nm, torque_min_Nm.rr, torque_max_Nm.rr),
    };

    float limited_motor_power_W = 0;
    for (const Wheel wheel : { Wheel::FL, Wheel::FR, Wheel::RL, Wheel::RR })
    {
        limited_motor_power_W += motor_omega_radps[wheel] * limited_torque_Nm[wheel];
    }
    const float limited_power_W = packPower_W(limited_motor_power_W);

    tv_debug_data.plim = { .desired_power_W   = desired_power_W,
                           .limited_power_W   = limited_power_W,
                           .discharge_limit_W = discharge_limit_W,
                           .charge_limit_W    = charge_limit_W };

    return limited_torque_Nm;
}

// don't forget to make an explicit instatiation request so the compiler compiles your function in the .lib file!

} // namespace app::controls::actuation::power_limit