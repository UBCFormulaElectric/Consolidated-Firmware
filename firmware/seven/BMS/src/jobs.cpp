#include "jobs.hpp"
#include "app_charger.hpp"
#include "app_tractiveSystem.hpp"

void jobs_run100Hz_tick()
{
    app::charger::broadcastEvseStatus();
    app::ts::broadcast();
}