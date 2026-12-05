#include "app_pid.hpp"
#include <stdexcept>
#include <assert.h>

namespace app
{
/**
 * PID controller effort implementation with derivative-on-error and discrete time handling. Includes:
 * - Integral anti-wind up in the form of clamping and optional back calculation (requires valid min and max output
 * values)
 * - Derivative Filtering in the form of first order exponential smoothing
 * - Static Gain feed forward model
 * @param setpoint setpoint
 * @param input also "measurement"/"process variable"
 * @param disturbance feedforward/"disturbance" variable
 * @return controller output/"effort"
 */

[[nodiscard]] float PID::compute(const float setpoint, const float input, const float disturbance, const Gains &g)
{
    error = setpoint - input;

    integral += error * conf_.sample_time;

    // Conditional Anti-Windup
    if (conf_.clamp_integral)
    {
        integral = std::clamp(integral, conf_.min_integral, conf_.max_integral);
    }

    // First order exponential smoothing (https://en.wikipedia.org/wiki/Exponential_smoothing)
    float raw_derivative = (error - prev_error) / conf_.sample_time;
    derivative           = conf_.smoothing_coeff * raw_derivative + (1.0f - conf_.smoothing_coeff) * prev_derivative;

    // Feed Forward
    float u_ff = 0.0f;
    if (conf_.feed_forward)
    {
        u_ff = conf_.Kff * disturbance;
    }

    float output = g.Kp * error + g.Ki * integral + g.Kd * derivative + u_ff;

    // Anti-Windup with back calculation (https://www.cds.caltech.edu/~murray/books/AM08/pdf/am08-pid_04Mar10.pdf)
    // equation 10.16
    if (conf_.back_calculation)
    {
        float out_clamp = std::clamp(output, conf_.out_min, conf_.out_max);
        integral += g.Kb * (out_clamp - output);
    }

    if (conf_.clamp_output)
    {
        output = std::clamp(output, conf_.out_min, conf_.out_max);
    }

    prev_error       = error;
    prev_disturbance = disturbance;
    prev_derivative  = derivative;

    return output;
}

void PID::reset()
{
    error            = 0.0f;
    integral         = 0.0f;
    derivative       = 0.0f;
    prev_derivative  = 0.0f;
    prev_disturbance = 0.0f;
    prev_error       = 0.0f;
}

[[nodiscard]] float PID::getIntegral()
{
    return integral;
}

[[nodiscard]] float PID::getDerivative()
{
    return derivative;
}

} // namespace app
