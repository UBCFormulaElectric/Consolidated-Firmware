// to be written 
#pragma once
#include "app_canUtils.hpp"

namespace io::charger
{

/**
 * @brief Check whether the EVSE is connected.
 *
 * @return true if the EVSE is connected, false otherwise.
 */
bool isEvseConnected();

/**
 * @brief Get the duty cycle of the Control Pilot (CP) signal.
 * 
 * @return float Duty cycle in the range [0.0, 1.0].
 */
float getCPDutyCycle();

/**
 * @brief Get the frequency of the Control Pilot (CP) signal.
 * 
 * @return float Frequency in Hz.
 */
float getCPFrequency();

} // namespace io::charger