#pragma once
#include <cstdint>
#include <algorithm>
#include <cassert>
#include <functional>

namespace app
{
struct Gains
{
    float Kp = 0.0f;
    float Ki = 0.0f;
    float Kd = 0.0f;
    float Kb = 0.0f;
};

template <typename F>
concept GainSchedule =
    std::invocable<F &, const Gains &> && std::convertible_to<std::invoke_result_t<F &, const Gains &>, const Gains &>;

class PID
{
  public:
    struct Config
    {
        Gains base_gains;
        float Kff;
        float smoothing_coeff;

        float out_max;
        float out_min;
        float max_integral;
        float min_integral;

        bool  clamp_output;
        bool  clamp_integral;
        bool  back_calculation;
        bool  feed_forward;
        float sample_time;
    };

    explicit constexpr PID(const Config &conf) : conf_(conf)
    {
        assert(conf_.out_max >= conf_.out_min);
        assert(conf_.max_integral >= conf_.min_integral);
        assert(conf_.sample_time > 0.0f);
    }

    // Using base, fixed gains
    [[nodiscard]] float compute(const float setpoint, const float input, const float disturbance = 0.0f)
    {
        return compute(setpoint, input, disturbance, conf_.base_gains);
    }

    // Callers lambda schedules these gains
    template <GainSchedule F>
    [[nodiscard]] float compute(const float setpoint, const float input, const float disturbance, F &&schedule)
    {
        const Gains g = std::invoke(std::forward<F>(schedule), conf_.base_gains);
        return compute(setpoint, input, disturbance, g);
    }

    [[nodiscard]] float compute(const float setpoint, const float input, const float disturbance, const Gains &gains);
    void                reset();
    [[nodiscard]] float getIntegral();
    [[nodiscard]] float getDerivative();

  private:
    Config conf_;

    // Internal state
    float error            = 0.0f;
    float integral         = 0.0f;
    float derivative       = 0.0f;
    float prev_derivative  = 0.0f;
    float prev_disturbance = 0.0f;
    float prev_error       = 0.0f;
};
} // namespace app
