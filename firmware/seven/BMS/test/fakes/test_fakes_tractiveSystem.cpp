#include "test_fakes_tractiveSystem.hpp"
#include "io_tractiveSystem.hpp"

namespace io::ts
{
static float voltage                = 0.0f;
static float current_low_res        = 0.0f;
static float current_high_res       = 0.0f;
static bool  voltage_sns_diag_state = true;
static bool  current_sns_diag_state = true;

float getVoltage() { return voltage; }
float getCurrentLowResolution() { return current_low_res; }
float getCurrentHighResolution() { return current_high_res; }
bool  getVoltageSnsDiagState() { return voltage_sns_diag_state; }
bool  getCurrentSnsDiagState() { return current_sns_diag_state; }
} // namespace io::ts

namespace fakes::ts
{
void setVoltage(float voltage) { io::ts::voltage = voltage; }
void setCurrentLowResolution(float amps) { io::ts::current_low_res = amps; }
void setCurrentHighResolution(float amps) { io::ts::current_high_res = amps; }
void setVoltageSnsDiagState(bool ok) { io::ts::voltage_sns_diag_state = ok; }
void setCurrentSnsDiagState(bool ok) { io::ts::current_sns_diag_state = ok; }

void reset()
{
    io::ts::voltage = io::ts::current_low_res = io::ts::current_high_res = 0.0f;
    io::ts::voltage_sns_diag_state = io::ts::current_sns_diag_state = true;
}
} // namespace fakes::ts