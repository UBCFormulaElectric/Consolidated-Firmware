#pragma once
#include <numbers>
#include <cstdint>

// =============================================================================
// MATHEMATICAL CONSTANTS
// =============================================================================

inline constexpr float M_PI_F  = std::numbers::pi_v<float>;
inline constexpr float M_2PI_F = 2.0f * M_PI_F;

// =============================================================================
// TIME CONVERSIONS
// =============================================================================

// Convert seconds to milliseconds
[[nodiscard]] inline constexpr uint32_t S_TO_MS(const float time_s)
{
    return static_cast<uint32_t>(time_s * 1000.0f);
}

inline constexpr float MIN_TO_HOUR = 60.0f;

// Convert seconds to hours
[[nodiscard]] inline constexpr float SECONDS_TO_HOUR(const float s)
{
    return s * (1.0f / 3600.0f);
}

// Convert frequency (Hz) to period (ms)
[[nodiscard]] inline constexpr uint32_t HZ_TO_MS(const uint32_t hz)
{
    return 1000U / hz;
}

// =============================================================================
// LENGTH CONVERSIONS
// =============================================================================

inline constexpr float INCH_TO_KM = 0.0000254f;
inline constexpr float IN_TO_M    = 0.0254f;
inline constexpr float MM_TO_M    = 0.001f;
inline constexpr float CM_TO_M    = 0.01f;

// =============================================================================
// ANGULAR UNIT CONVERSIONS
// =============================================================================

// Convert radians to degrees
[[nodiscard]] inline constexpr float RAD_TO_DEG(const float radians)
{
    return radians * 180.0f / M_PI_F;
}

// Convert degrees to radians
[[nodiscard]] inline constexpr float DEG_TO_RAD(const float degrees)
{
    return degrees * M_PI_F / 180.0f;
}

// Convert RPM to radians per second
[[nodiscard]] inline constexpr float RPM_TO_RADPS(const float rpm)
{
    return rpm * M_PI_F / 30.0f;
}

// Convert radians per second to RPM
[[nodiscard]] inline constexpr float RADPS_TO_RPM(const float radps)
{
    return radps * 30.0f / M_PI_F;
}

// =============================================================================
// VEHICLE-SPECIFIC CONSTANTS
// =============================================================================

inline constexpr float WHEEL_DIAMETER_IN = 18.0f; // Wheel diameter in inches
inline constexpr float GEAR_RATIO        = 14.3f; // Verified by Noah

// =============================================================================
// VELOCITY CONVERSIONS
// =============================================================================

// Convert motor RPM to vehicle speed (km/h)
[[nodiscard]] inline constexpr float MOTOR_RPM_TO_KMH(const float rpm)
{
    return rpm * WHEEL_DIAMETER_IN * M_PI_F * INCH_TO_KM * MIN_TO_HOUR / GEAR_RATIO;
}

// Convert vehicle speed (km/h) to motor RPM
[[nodiscard]] inline constexpr int MOTOR_KMH_TO_RPM(const float kmh)
{
    return static_cast<int>(kmh / (WHEEL_DIAMETER_IN * M_PI_F * INCH_TO_KM * MIN_TO_HOUR / GEAR_RATIO));
}

// Convert motor RPM to wheel angular velocity (rad/s), through the gearbox
[[nodiscard]] inline constexpr float MOTOR_RPM_TO_WHEEL_RADPS(const float motor_rpm)
{
    return RPM_TO_RADPS(motor_rpm) / GEAR_RATIO;
}

// Convert wheel angular velocity (rad/s) to motor RPM, through the gearbox
[[nodiscard]] inline constexpr float WHEEL_RADPS_TO_MOTOR_RPM(const float wheel_radps)
{
    return wheel_radps * GEAR_RATIO * 30.0f / M_PI_F;
}

// Convert vehicle speed (km/h) to wheel RPM (no gear ratio)
[[nodiscard]] inline constexpr int WHEEL_KMH_TO_RPM(const float kmh)
{
    return static_cast<int>(kmh / (WHEEL_DIAMETER_IN * M_PI_F * INCH_TO_KM * MIN_TO_HOUR));
}

// Convert meters per second to kilometers per hour
[[nodiscard]] inline constexpr float MPS_TO_KMH(const float mps)
{
    return mps * 3.6f;
}

// Convert kilometers per hour to meters per second
[[nodiscard]] inline constexpr float KMH_TO_MPS(const float kmh)
{
    return kmh / 3.6f;
}