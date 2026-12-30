#include "app_math.hpp"
#include "controls/controls_debug.h"
#include "controls/reference/accel_request.hpp"
#include "controls/params.hpp"

using namespace app::controls::params;

namespace app::controls::reference::accel_request
{
float brakeDerateFactor(const float brake)
{
    return app::math::linearDerating(brake, 1.0f, BRAKE_ACTIVE_THRESHOLD, BRAKE_NO_DRIVE_THRESHOLD);
}

namespace
{
    /**
     * With Regen enabled, we remap the acceleration pedal to enable one pedal driving:
     *
     * If regen is not enabled:
     * Apps: [0 ... 1] -> positive pedal percentage means positive acceleration, and no regen
     *
     * If regen is enabled:
     * Apps: [-0.2 ... 0) [0 ... 0.1) [0.1 ... 1]
     *
     * [-0.2 ... 0) -> This is your actual regen region, the pedal will output a negative value,
     * and this interval gets remapped to a value from 0 to -1, with -1 meaning maximum regenerative
     * braking force. When driving the car at speed, fully lifting off apps would put the pedal into
     * the negative/regen region and cause a regenerative braking request on the motors.
     *
     * [0 ... 0.1) -> This is a deadzone area where apps pedal percentages correspond to 0 acceleration.
     *
     * [0.1 ... 1] -> This is the acceleration region, where all apps pedal requests would result in
     * positive acceleration and positive torque requests (mostly).
     *
     * Within the regen and acceleration intervals specified above, we make those map from
     * [-1 ... 0] and [0 .. 1] so that they can properly request minimum or maximum acceleration
     *
     * Intuitively it can be thought of like this as you are pressing the pedal:
     *
     * Without regen the pedal acts like this [0 ... 1]
     *
     * With regen, [0 ... 0.2) [0.2 ... 0.3) [0.3 ... 1]
     *
     * AKA the first 20% will regen, the next 10% is a deadzone, the last 70% is positive acceleration
     */
    float onePedalRegen(const float apps, const float regen_derate_factor)
    {
        const float apps_remap = apps - REGEN_PEDAL_REGION;

        if (apps_remap < 0.0f)
        {
            return (apps_remap / REGEN_PEDAL_REGION) * regen_derate_factor;
        }
        if (apps_remap < PEDAL_DEADZONE)
        {
            return 0.0f;
        }
        return (apps_remap - PEDAL_DEADZONE) / (1.0f - PEDAL_DEADZONE - REGEN_PEDAL_REGION);
    }

    // One pedal request from both pedals, -1..1. Positive: drive, as without regen. Negative: regen in proportion
    // to the brake pedal. The request does not include the force of the mechanical brakes.
    float blendedRegen(const float apps, const float brake, const float regen_derate_factor)
    {
        const float pedal = apps - brake;
        return pedal < 0.0f ? pedal * regen_derate_factor : pedal;
    }
} // namespace

AccelRequest compute(float apps, float brake, float vx_mps, RegenMode regen_mode)
{
    const float vx_kmh = MPS_TO_KMH(vx_mps);

    /**
     * Regen derating based on speed is rules required. We must not produce significant and
     * intentional regen torque below 5 kmh. Now in the cases like traction control, the
     * motor may still produce a negative torque to reduce wheelspin below 5 kmh but this in
     * theory is fine
     *
     * TODO: is it actually fine also reference the actual rule for this
     *
     * Thus we perform a linear derate from 10 kmh to 5 kmh, so at 5 kmh and below we do not
     * produce any intentional regen torque
     *
     * When driving the car, this would feel like a deadzone for the first 30% of pedal travel,
     * and then the last 70% would produce a positive torque
     */
    const float regen_derate_factor =
        app::math::linearDerating(vx_kmh, 1.0f, 2.0f * MIN_SPEED_REGEN_kmh, MIN_SPEED_REGEN_kmh);
    const float brake_derate_factor = brakeDerateFactor(brake);

    float accel_request = 0.0f;
    switch (regen_mode)
    {
        case RegenMode::ONE_PEDAL:
            accel_request = onePedalRegen(apps, regen_derate_factor);
            break;
        case RegenMode::BLENDED:
            accel_request = blendedRegen(apps, brake, regen_derate_factor);
            break;
        case RegenMode::OFF:
        default:
            accel_request = apps; // no dead zone here: the FSM already has one at the pedal sensor
            break;
    }

    // Without a drive request, an axle must not get a net positive torque: the yaw moment, sensor noise or an error of
    // the speed estimate can move the car at standstill, and while the driver brakes lightly, the speed controllers
    // push against the mechanical brakes (enough pack current to trip the hardware BSPD). The ramp starts at the drive
    // request and not at the pedal, so the dead zone and the regen region are included.
    const float low_pedal_derate_factor =
        app::math::linearDerating(accel_request, 1.0f, LOW_PEDAL_DERATE_RANGE, 0.0f);

    // While the driver brakes, the motors must not work against the mechanical brakes (this also covers throttle and
    // brake pressed together): the drive request goes down linearly to 0 between BRAKE_ACTIVE_THRESHOLD and
    // BRAKE_NO_DRIVE_THRESHOLD. Regen requests pass through.
    if (accel_request > 0.0f)
    {
        accel_request *= brake_derate_factor;
    }

    tv_debug_data.accel_req.accel_request = accel_request;

    return { accel_request, regen_derate_factor, brake_derate_factor, low_pedal_derate_factor };
}
} // namespace app::controls::reference::accel_request