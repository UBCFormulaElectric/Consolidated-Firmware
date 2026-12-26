#pragma once
#include <cstdint>
#include <algorithm>
#include <cassert>

namespace app
{
class PID
{
  public:
    struct Config
    {
        // Gains and coefficients
        float Kp;
        float Ki;
        float Kd;
        float Kb;
        float Kff;             // often the inverse of Kp
        float smoothing_coeff; // set to 1 for no smoothing

        // Limits
        float out_max;
        float out_min;
        float max_integral; // limits of the I term, in output units
        float min_integral;

        bool  clamp_output;
        bool  clamp_integral;
        bool  back_calculation;
        bool  feed_forward;
        float sample_time;
    };

    explicit constexpr PID(const Config &conf) : conf_(conf)
    {
        assert(conf.out_max >= conf.out_min);
        assert(conf.max_integral >= conf.min_integral);
        assert(conf.sample_time > 0.0f);
    }

    [[nodiscard]] float compute(const float setpoint, const float input, const float disturbance = 0.0f);
    /**
     * Same as compute(), with gains that change at run time (gain scheduling).
     * The integral holds the I term, so a change of the scheduled Ki does not make a step in the output.
     * @param gain_schedule called with the configured (Kp, Ki, Kd), returns the gains to use for this step
     */
    template <typename Callable>
    [[nodiscard]] float
        compute(const float setpoint, const float input, Callable &&gain_schedule, const float disturbance = 0.0f)
    {
        const auto [gs_Kp, gs_Ki, gs_Kd] = gain_schedule(conf_.Kp, conf_.Ki, conf_.Kd);
        return compute_(setpoint, input, disturbance, gs_Kp, gs_Ki, gs_Kd);
    }
    void                reset();
    [[nodiscard]] float getIntegral();
    [[nodiscard]] float getDerivative();

  private:
    Config conf_{};

    // Internal state
    float error            = 0.0f;
    float integral         = 0.0f;
    float derivative       = 0.0f;
    float prev_derivative  = 0.0f;
    float prev_disturbance = 0.0f;
    float prev_error       = 0.0f;

    [[nodiscard]] float compute_(
        const float setpoint,
        const float input,
        const float disturbance,
        const float Kp,
        const float Ki,
        const float Kd);
};
} // namespace app
