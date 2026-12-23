#pragma once
#include <array>
#include <cstdint>
#include <span>
#include "util_errorCodes.hpp"
/*
SOC algorithm based on coulomb counting and follows these steps:
1) Estimate the initial charge from the resting cell voltage using the OCV curve
2) Integrate current with respect to time to get the change in charge
3) Add the change in charge to the running total
4) goto 2
*/

// Number of cells in series in the LV pack (4S1P)
inline constexpr std::size_t LV_PACK{4};

namespace app::lvSOC 
{
/**
 * Initialize SOC from the open circuit voltage. Call once, while the pack is close to resting.
 * @param cellOCV_V voltage of each series cell (per cell, not pack)
 */
result<void> init(std::span<const float> cellOCV_V);
/**
 * Update SOC with trapezoidal sum/coulomb counting
 * @param current_A pack current, positive into the battery (charging)
 */
void update(float current_A);
/**
 * Getter for pack SOC percent, which is the lowest series cell's SOC.
 * @return the current SOC percent (not clamped, can leave [0, 100] if the model drifts)
 */
float getPercent(void);
/**
 * Broadcasts SOC over CAN
 */
void broadcast(void);

/**
 * Gets charge (in coulombs) from a cell voltage, see ocv_charge_spline_anchors for details
 * @param cellOCV_V average cell voltage
 * @return coulombs of charge in the batteries
 */
float getChargeFromOCV(float cellOCV_V);

} // namespace app:lvSOC
