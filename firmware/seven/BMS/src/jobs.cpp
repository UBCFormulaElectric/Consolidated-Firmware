#include "jobs.hpp"
#include "app_charger.hpp"

void jobs_run100Hz_tick()
{
    app::charger::broadcastEvseStatus();
}