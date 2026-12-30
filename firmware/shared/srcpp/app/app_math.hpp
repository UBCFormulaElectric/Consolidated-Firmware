#pragma once
#include <cmath>
#include <algorithm>
#include "util_utils.hpp"

#define APPROX_EQUAL_FLOAT(a, b, threshold) ((bool)(std::fabs((a) - (b)) < threshold))
#define REDUCE_X true
#define INCREASE_X false

namespace app::math
{

/**
 * Trapezoidal approximation used to approximate a definite integral
 * @param integral Reference to the current value of the integral
 * @param f_prev Reference to the previous value of f(x)
 * @param f_curr The current value of f(x)
 * @param d_x The uniform delta-x of each trapezoid
 */
inline void trapezoidalRule(double &integral, float &f_prev, const float f_curr, const double d_x)
{
    // Calculate the trapezoid and add to the previous integral
    integral += (d_x * static_cast<double>(f_prev + f_curr) * 0.5);

    // Update previous value for the next iteration
    f_prev = f_curr;
}

/**
 * Linear derating algorithm. Direction is inferred from roll_off_x vs limit_x:
 * @param x Value on x axis
 * @param max_y Value corresponding to 100% of the y value
 * @param roll_off_x The x value where derating begins (100% output)
 * @param limit_x The x value where output reaches 0%
 * @return Linearly derated value in [0, max_y]
 */
[[nodiscard]] inline constexpr float
    linearDerating(const float x, const float max_y, const float roll_off_x, const float limit_x)
{
    const float span = limit_x - roll_off_x;
    if (span > 0.0f || span < 0.0f)
    {
        return max_y * std::clamp((limit_x - x) / span, 0.0f, 1.0f);
    }
    return x < limit_x ? max_y : 0.0f;
}

/**
 * Legacy 5-argument linear derating overload (kept for callers passing REDUCE_X / INCREASE_X).
 * @param x Value on x axis
 * @param max_y Value corresponding to 100% of the y value
 * @param roll_off_x The value to begin derating the power
 * @param limit_x The x value where you want y to be 0%
 * @param derating_direction True if x needs to be decreased, False if x needs to be increased
 * @return Linearly derated value
 */
[[nodiscard]] float linearDerating(float x, float max_y, float roll_off_x, float limit_x, bool derating_direction);

} // namespace app::math
