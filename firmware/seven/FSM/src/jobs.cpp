#include "jobs.hpp"
#include "app_suspension.hpp"
#include "io_time.hpp"
#include "app_imu.hpp"
#include "app_brake.hpp"
#include "app_steering.hpp"



void jobs_init() {
    // Initialization code for jobs can be added here
}
void jobs_run1Hz_tick() {
    // Code to run every 1 second can be added here
}
void jobs_run100Hz_tick() {
    // Code to run every 10ms can be added here
    app::suspension::broadcast();
    app::brake::broadcast();
    app::steering::broadcast();
}
void jobs_run1kHz_tick() {
    // Code to run every 1ms can be added here
}
void jobs_runImu_tick() {
    app::imu::broadcast();
}