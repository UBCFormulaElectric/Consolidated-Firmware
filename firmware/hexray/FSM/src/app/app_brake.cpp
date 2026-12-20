#include "app_brake.hpp"
#include "io_brake.hpp"
#include "app_canTx.hpp"
#include "app_canAlerts.hpp"
#include <algorithm>
#include <cmath>

namespace app::brake
{
void broadcast()
{
    static constexpr float MIN_BRAKE_PRESSURE_PSI = 0.0f;
    static constexpr float MAX_BRAKE_PRESSURE_PSI = 1000.0f;
    static constexpr float BRAKE_PEDAL_MARGIN_PSI = 20.0f; // pedal range inside the out-of-range limits
    static constexpr float BRAKE_PEDAL_MIN_PSI    = MIN_BRAKE_PRESSURE_PSI + BRAKE_PEDAL_MARGIN_PSI;
    static constexpr float BRAKE_PEDAL_MAX_PSI    = MAX_BRAKE_PRESSURE_PSI - BRAKE_PEDAL_MARGIN_PSI;

    const bool  brake_pressed             = io::brake::isActuated();
    const float front_pressure            = io::brake::getFrontPressurePsi();
    const bool  front_brake_pressure_ocsc = io::brake::OCSC();

    can_tx::FSM_BrakeActuated_set(brake_pressed);
    can_tx::FSM_FrontBrakePressure_set(static_cast<uint16_t>(roundf(front_pressure)));
    // TODO: calibrate BRAKE_PEDAL_MAX_PSI as 100 % pedal (hardest stop the driver uses)
    can_tx::FSM_FrontBrakePedalPercentage_set(
        front_brake_pressure_ocsc ? 0.0f
                                  : std::clamp(
                                        100.0f * (front_pressure - BRAKE_PEDAL_MIN_PSI) /
                                            (BRAKE_PEDAL_MAX_PSI - BRAKE_PEDAL_MIN_PSI),
                                        0.0f, 100.0f));
    can_alerts::infos::FrontBrakePressureOCSC_set(front_brake_pressure_ocsc);
    can_alerts::infos::FrontBrakePressureOutOfRange_set(
        front_pressure >= MAX_BRAKE_PRESSURE_PSI || front_pressure < MIN_BRAKE_PRESSURE_PSI);
}
} // namespace app::brake