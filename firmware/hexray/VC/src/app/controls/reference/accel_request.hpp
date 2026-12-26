#pragma once

#include <cstdint>
#include "controls/datatypes/decimal_dual.hpp"

namespace app::controls::reference::accel_request
{

enum class RegenMode : int32_t
{
    OFF       = 0, // no regen: accelerator requests drive only
    ONE_PEDAL = 1, // first part of accelerator travel requests regen, rest requests drive
    BLENDED   = 2, // request is apps - brake, so brake pedal requests regen on top of mechanical brakes
};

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
 * @brief Compute an acceleration request from the pedals. Selects one of three pedal maps via regen_mode:
 *   - OFF: the accelerator requests drive only
 *   - ONE_PEDAL: the first part of the accelerator travel requests regen, the rest requests drive
 *   - BLENDED: the request is accelerator - brake, so the brake pedal requests regen on top of the mechanical brakes
 *
 * @note vx_mps is only used to derate regen request as rules require no regen below 5 kmh.
 *
 * @param apps accelerator pedal, 0..1
 * @param brake brake pedal, 0..1
 * @param vx_mps longitudinal vehicle body speed in m/s
 * @param regen_mode pedal map / regen mode selection
 *
 * @return Acceleration request, -1..1 of MAX_AX_mps2, and the derate factors
 */
AccelRequest compute(float apps, float brake, float vx_mps, RegenMode regen_mode);
} // namespace app::controls::reference::accel_request