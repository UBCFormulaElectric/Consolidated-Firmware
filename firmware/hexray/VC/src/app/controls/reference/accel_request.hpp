#pragma once

#include "controls/datatypes/decimal_dual.hpp"

namespace app::controls::reference::accel_request
{

struct AccelRequest
{
    float normalized;              // -1..1, fraction of MAX_AX_mps2 (negative = regen)
    float regen_derate_factor;     // 0..1 with speed: 0 below MIN_SPEED_REGEN_kmh, 1 from twice that speed
    float brake_derate_factor;     // 0..1 with brake pedal, see brakeDerateFactor()
    float low_pedal_derate_factor; // 0..1 with the drive request: 0 without one, 1 from LOW_PEDAL_DERATE_RANGE
};

/**
 * Fraction of the drive torque that is permitted at this brake pedal: 1 up to BRAKE_ACTIVE_THRESHOLD, then linearly
 * down to 0 at BRAKE_NO_DRIVE_THRESHOLD.
 * @param brake brake pedal, 0..1
 * @return 0..1
 */
float brakeDerateFactor(float brake);

/**
 * @brief Compute an acceleration request based on pedals and if regen is enabled.
 *
 * @note vx_mps is only used to derate regen request as rules require no regen below 5 kmh.
 *
 * @param apps accelerator pedal, 0..1
 * @param brake brake pedal, 0..1
 * @param vx_mps longitudinal vehicle body speed in m/s
 * @param regen_enabled
 *
 * @return Acceleration request, -1..1 of MAX_AX_mps2, and the derate factors
 */
AccelRequest compute(float apps, float brake, float vx_mps, bool regen_enabled);
} // namespace app::controls::reference::accel_request