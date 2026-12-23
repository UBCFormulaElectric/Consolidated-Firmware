#pragma once
#include <expected>
#include "util_errorCodes.hpp"
#include <cstdint>

enum class BalancingState
{
    DISABLED,
    SETTLE,
    BALANCE
};
enum class BalancingPhase
{
    ODD,
    EVEN
};
enum class ChargeState
{
    STOPPED,
    CHARGING
};
struct MinCell
{
    uint8_t index;
    float   value;
};
struct MaxCell
{
    uint8_t index;
    float   value;
};
namespace app::lowVoltageBattery
{
inline constexpr float    DISCHARGE_THRESHOLD_V{10e-3f}; // Balance up to here
inline constexpr float    VUV{2.6f};  // Do not charge a cell under this
inline constexpr float    VOV{4.15f}; // Do not charge a cell over this

inline constexpr uint32_t SETTLE_TIME_MS{5 * 1000}; 
inline constexpr uint32_t BALANCE_TIME_MS{20 * 1000}; // Js copied over from the IC's automous balancing cooldown period
inline constexpr uint32_t BALANCE_READBACK_MS{1000};  // A new balance mask takes up to 1 s to take effect

inline constexpr uint8_t  SAFETY_A_FAULTS{0xFC}; // every non-reserved Safety Status A bit
inline constexpr uint8_t  SAFETY_B_FAULTS{0xF7}; // every non-reserved Safety Status B bit

inline constexpr float    BALANCE_MIN_CELL_V{3.9f}; // only balance near the top of charge
inline constexpr float    BALANCE_MIN_CURRENT_A{-0.1f}; // only balance while charging or resting, not under load
inline constexpr float    CHARGE_START_SOC{80.0f}; // %, start charging below this (about 3.95 V per cell at rest)
inline constexpr float    CHARGE_STOP_SOC{90.0f}; // %, stop charging at this (about 4.05 V per cell at rest)
inline constexpr float    CHARGE_RESTART_V{4.0f}; // highest cell must relax below this before charging starts again
} // namespace app::lowVoltageBattery

namespace app::batteryMonitoring
{
result<void> init();
result<void> update();
} // namespace app::batteryMonitoring
