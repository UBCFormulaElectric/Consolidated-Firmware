#include "app_math.hpp"

namespace app::math
{

float linearDerating(
    const float x,
    const float max_y,
    const float roll_off_x,
    const float limit_x,
    const bool  derating_direction)
{
    const float span = limit_x - roll_off_x;
    if (span > 0.0f || span < 0.0f)
    {
        return linearDerating(x, max_y, roll_off_x, limit_x);
    }
    return (derating_direction ? (x <= roll_off_x) : (x >= roll_off_x)) ? max_y : 0.0f;
}

} // namespace app::math