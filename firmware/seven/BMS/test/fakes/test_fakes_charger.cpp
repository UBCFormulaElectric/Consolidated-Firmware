#include "test_fakes_charger.hpp"
#include "io_charger.hpp"

namespace io::charger
{
    static bool connected = false;
    static float evse_duty_cycle = 0.0f;
    static float evse_frequency = 0.0f;

    bool isEvseConnected()
    {
        return connected;
    }
    float getCPDutyCycle()
    {
        return evse_duty_cycle;
    }
    float getCPFrequency()
    {
        return evse_frequency;
    }
} // namespace io::charger

namespace fakes::charger
{
    void setConnectionStatus(bool connected)
    {
        io::charger::connected = connected;
    }
    void setCPDutyCycle(float duty_cycle)
    {
        io::charger::evse_duty_cycle = duty_cycle;
    }
    void setCPFrequency(float frequency)
    {
        io::charger::evse_frequency = frequency;
    }
} // namespace fakes::charger