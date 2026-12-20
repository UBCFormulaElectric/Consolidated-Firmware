#pragma once

namespace fakes::ts
{
void setVoltage(float voltage);
void setCurrentLowResolution(float amps);
void setCurrentHighResolution(float amps);
void setVoltageSnsDiagState(bool ok);
void setCurrentSnsDiagState(bool ok);
void reset();
} // namespace fakes::ts