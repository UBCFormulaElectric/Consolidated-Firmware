#pragma once

#include "ecuTestBase.hpp"
#include "jobs.hpp"
#include <cstdint>

class FSMBaseTest : public EcuTestBase
{   
    protected: 
        uint32_t ticks_100hz = 0;
        uint32_t ticks_1hz = 0;

    void board_setup() override
    {
        jobs_init();
        // Setup code for FSM tests can be added here
        ticks_100hz = 0;
        ticks_1hz   = 0;
        register_task(jobs_run1Hz_tick, 10);
        register_task(jobs_run100Hz_tick, 10);
        register_task(jobs_run1kHz_tick, 10);
        register_task(jobs_runImu_tick, 10);
    }
    void board_teardown() override 
    {
        // Teardown code for FSM tests can be added here
        ticks_100hz = 0;
        ticks_1hz   = 0;
    }
    void tick_100hz() 
    {
        // Code to run every 10ms for FSM tests can be added here
        ++ticks_100hz;
    }
    void tick_1hz() 
    {
        // int i = 0;
        ++ticks_1hz;
    }

  public:
};
