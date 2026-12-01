#include "jobs.hpp"

#include "app_precharge.hpp"

void jobs_run100Hz_tick()
{
    app::precharge::poll();
}