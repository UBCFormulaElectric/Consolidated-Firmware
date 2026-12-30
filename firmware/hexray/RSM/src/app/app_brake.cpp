#include "app_brake.hpp"
#include "io_brake.hpp"
#include <algorithm>
#include <cmath>
#include "app_canTx.hpp"
#include "app_canAlerts.hpp"

static constexpr float MIN_BRAKE_PRESSURE_PSI       = 0.0f;
static constexpr float MAX_BRAKE_PRESSURE_PSI       = 1000.0f;
static constexpr float BRAKE_ACTUATED_THRESHOLD_PSI = 20.0f;
static constexpr float BRAKE_PEDAL_MARGIN_PSI       = 20.0f; // pedal range inside the out-of-range limits
static constexpr float BRAKE_PEDAL_MIN_PSI          = MIN_BRAKE_PRESSURE_PSI + BRAKE_PEDAL_MARGIN_PSI;
static constexpr float BRAKE_PEDAL_MAX_PSI          = MAX_BRAKE_PRESSURE_PSI - BRAKE_PEDAL_MARGIN_PSI;

namespace app::brake
{
bool isActuated()
{
    return io::brake::getRearPressurePsi() > BRAKE_ACTUATED_THRESHOLD_PSI;
}

void broadcast()
{
    const float rear_pressure = io::brake::getRearPressurePsi();
    const bool  brake_pressed = isActuated();

    can_tx::RSM_BrakeActuated_set(brake_pressed);
    can_tx::RSM_RearBrakePressure_set(roundf(rear_pressure));
    // TODO: calibrate BRAKE_PEDAL_MAX_PSI as 100 % pedal (hardest stop the driver uses)
    // clamped by can from 0 to 100
    can_tx::RSM_RearBrakePedalPercentage_set(
        100.0f * (rear_pressure - BRAKE_PEDAL_MIN_PSI) / (BRAKE_PEDAL_MAX_PSI - BRAKE_PEDAL_MIN_PSI));

    can_alerts::infos::RearBrakePressureOutOfRange_set(
        (rear_pressure >= MAX_BRAKE_PRESSURE_PSI) || (rear_pressure < MIN_BRAKE_PRESSURE_PSI));
}
} // namespace app::brake