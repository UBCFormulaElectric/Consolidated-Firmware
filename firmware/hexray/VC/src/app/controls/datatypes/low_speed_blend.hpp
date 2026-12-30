#pragma once

#include "app_math.hpp"

namespace app::controls
{

// Below this speed, tire-force-based optimization is not meaningful because the wheel-speed/slip
// calculation becomes numerically fragile and the tire model can predict unrealistically large forces.
static constexpr float SPEED_MIN_mps = 0.5f;

// Above this speed, the low-speed safeguard is fully inactive and the nominal model is used.
static constexpr float SPEED_MAX_mps = 3.0f;

// Returns 0.0 at or below SPEED_MIN_mps, 1.0 at or above SPEED_MAX_mps,
// and linearly blends between them in the transition region.
[[nodiscard]] inline float velocityBlend(const float vehicle_speed_mps)
{
    return app::math::linearDerating(vehicle_speed_mps, 1.0f, SPEED_MAX_mps, SPEED_MIN_mps);
}

} // namespace app::controls
