#pragma once
#include <array>
#include <concepts>
#include <cstdint>
#include <cstring>

#include "io_batteryMonitoring_datatypes.hpp"
#include "util_errorCodes.hpp"

namespace io::batteryMonitoring
{
#if defined(REFACTORED_CODE_BUILD) && REFACTORED_CODE_BUILD

/**
 * @brief Gets the cell voltage
 * @param request The voltage to read (ie: CELL1_V or PACK_V)
 * @return The voltage on success, errorcode if messed up
 */
template <typename T>
    requires(std::same_as<T, cellReading> || std::same_as<T, systemReading>)
result<float> getVoltage(const T request);
/**
 * @brief Gets the current through pack
 * @param void
 * @return float value of current
 */
result<float> getCurrent();
/**
 * @brief Gets the temperature of the die 
 * @param void
 * @return float value of temperature
 */
result<float> getTemperature();
/**
 * @brief initialize configs on chip
 * @param void
 */
result<void> init();
/**
 * @brief Reads a status register, the type picks which one
 * @param T SafetyStatusA (cell over/undervoltage, overcurrent, short circuit), SafetyStatusB (temperature faults) or
 * AlertStatus (latched alarms, ie: SSA, SSBC)
 * @return the status bits on success, errorcode if messed up
 */
template <typename T> result<T> getStatus();
/**
 * @brief Reads the cell voltages captured when a COV/CUV fault fired
 * @param request OV_SNAPSHOT or UV_SNAPSHOT
 * @return Cell voltages in mV, indexed by the chip's cell inputs (1-5)
 */
result<std::array<uint16_t, 5>> getCellSnapshot(const snapshotReading request);
/**
 * @brief Starts balancing the given cells. The chip stops by itself after its balance interval (20 s by default)
 * @param mask CellBalance_BitMask bits of the cells to balance, 0 turns balancing off
 */
result<void> setBalancing(uint16_t mask);
/**
 * @brief Reads which cells the chip is balancing right now. A new mask can take up to ~1 s to take effect
 * @return CellBalance_BitMask bits
 */
result<uint16_t> getBalancing();
/**
 * @brief Gets the accumulated passed charge (upper 32 bits integer, lower 32 bits fractional, userAh)
 * @param void
 */
result<uint64_t> getIntegratedCharge();
/**
 * @brief Gets the raw CC1 current reading
 * @param void
 * @return current in userA
 */
result<int16_t> getCC1Current();
/**
 * @brief ALERT pin ISR handler, flags that the chip raised an alert
 * @param void
 */
void alertHandler();
/**
 * @brief Checks and clears the pending alert flag
 * @param void
 * @return true if an alert fired since the last call
 */
bool consumeAlertPending();

#else

result<void>                    Init();
result<float>                   get_voltage_cell(CellReading cell);
result<float>                   get_voltage_system(SystemReading system);
result<float>                   get_current();
result<uint64_t>                get_integrated_charge();
result<float>                   get_temperatureIC();
result<SafetyStatusA>           get_safety_alert_a();
result<SafetyStatusB>           get_safety_alert_b();
result<void>                    send_balancing_subcommand(CellBalance_BitMask cell);
result<void>                    stop_balancing_subcommand();
result<uint16_t>                read_balancing_subcommand();
result<uint16_t>                balacing_time_elapsed();
result<std::array<uint16_t, 5>> get_voltage_OV(uint16_t sub_cmd);
result<std::array<uint16_t, 5>> get_voltage_UV(uint16_t sub_cmd);
void                            alert_handler();
bool                            consume_alert_pending();

result<AlertStatus> read_alarm_status();
result<int16_t>     read_currentcc1();

// result<uint32_t> raw_voltages_and_currents(CellNum cell, Measurement measurement_type);
// result<void>     OTP(void);

#endif
} // namespace io::batteryMonitoring
