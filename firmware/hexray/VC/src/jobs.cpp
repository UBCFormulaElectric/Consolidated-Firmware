#include "jobs.hpp"

#include "app/app_inverter.hpp"
#include "app/app_powerManager.hpp"
#include "app_canUtils.hpp"
#include "app_jsoncan.hpp"
#include "app_heartbeatMonitors.hpp"
#include "app_canTx.hpp"
#include "app_canRx.hpp"
#include "app_lowVoltageBattery.hpp"
#include "app_powerMonitoring.hpp"
#include "app_sbgEllipse.hpp"
#include "app/states/app_states.hpp"
#include "app_stateMachine.hpp"
#include "app_timer.hpp"
#include "app_commitInfo.hpp"
#include "app_imu.hpp"
#include "app_pumpControl.hpp"
#include "app_vcShdnLoop.hpp"
#include "app_shdnLast.hpp"

#include "io_canMsg.hpp"
#include "io_canTx.hpp"
#include "io_canQueues.hpp"
#include "io_time.hpp"
#include "io_batteryMonitoring.hpp"
#include "io_canReroute.hpp"
#include "io_sbgEllipse.hpp"
#include "io_pcm.hpp"

#include "controls/params.hpp"
#include "controls/torque_limits.hpp"
#include "controls/controls.hpp"
#include "controls/estimation/state_estimator.hpp"
#include "controls/controls_debug.h"

#include <util_errorCodes.hpp>
#include "util_units.hpp"

static void fdcan_tx(const JsonCanMsg &tx_msg)
{
    const io::CanMsg msg = app::jsoncan::copyToCanMsg(tx_msg);
    LOG_IF_ERR(fdcan_tx_queue.push(msg));
}
static void invcan_tx(const JsonCanMsg &tx_msg)
{
    const io::CanMsg msg = app::jsoncan::copyToCanMsg(tx_msg);
    LOG_IF_ERR(invcan_tx_queue.push(msg));
}

static constexpr uint32_t AIR_MINUS_OPEN_DEBOUNCE_MS = 100U;
static app::Timer         air_minus_open_debounce_timer{ AIR_MINUS_OPEN_DEBOUNCE_MS };

void jobs_init()
{
    fdcan_tx_queue.init();
    invcan_tx_queue.init();
    can_rx_queue.init();

    io::can_tx::init(fdcan_tx, invcan_tx);
    io::can_tx::enableMode_FDCAN(app::can_utils::FDCANMode::FDCAN_MODE_DEFAULT, true);
    io::can_tx::enableMode_InvCAN(app::can_utils::InvCANMode::INVCAN_MODE_DEFAULT, true);

    io::can_reroute::init(fdcan_tx, invcan_tx);

    app::can_tx::VC_Hash_set(GIT_COMMIT_HASH);
    app::can_tx::VC_Clean_set(GIT_COMMIT_CLEAN);
    app::can_tx::VC_Heartbeat_set(true);

    io::can_tx::VC_Bootup_sendAperiodic();

    app::pumpControl::restart();

    app::StateMachine::init(&app::states::init_state);
}
void jobs_initImu()
{
    app::imu::init();
}
// Call this after jobs_initImu() and directly before the 100 Hz loop. The IMU init blocks for more than 100 ms. If the
// SBG reception started before it, the data of that time would wait in the stream buffer, and the first tick would have
// to parse all of it.
void jobs_initSbgEllipse()
{
    app::sbgEllipse::init();
}

void jobs_run1Hz_tick() {}
void jobs_run100Hz_tick()
{
    // before the state machine, so that the controls use the newest IMU data
    app::imu::broadcast();

    // gps: parse the data the UART received since the last tick
    io::sbgEllipse::handleLogs();

    if (app::can_alerts::AnyBoardHasFault())
    {
        app::StateMachine::set_next_state(&app::states::fault_state);
    }

    app::StateMachine::tick100Hz();

    app::sbgEllipse::broadcast();

    if (app::StateMachine::get_current_state() == &app::states::inverterOn_state ||
        app::StateMachine::get_current_state() == &app::states::hvInit_state ||
        app::StateMachine::get_current_state() == &app::states::hv_state ||
        app::StateMachine::get_current_state() == &app::states::drive_state ||
        app::StateMachine::get_current_state() == &app::states::inverter_fault_handling_state)
    {
        app::inverter::FaultCheck();
    }

    // pcm state broadcasting
    app::can_tx::VC_PcmEnable_set(io::pcm::enabled());

    // efuse set
    app::powerManager::efuseProtocolTick_100Hz();
    app::powerManager::broadcastRetryCounts();

    // heartbeats
    hb_monitor.checkIn();
    hb_monitor.broadcastFaults();

    // shdn
    app::shdnLoop::broadcast();
    app::shdnLast::broadcast();

    // pumps
    app::pumpControl::MonitorPumps();

    // can
    io::can_tx::enqueue100HzMsgs();
}
void jobs_run1kHz_tick()
{
    io::can_tx::enqueueOtherPeriodicMsgs(io::time::getCurrentMs());
}
void jobs_runBatteryMonitoring_tick()
{
    LOG_IF_ERR(app::batteryMonitoring::update());
}
void jobs_runPowerMonitoring_tick()
{
    LOG_IF_ERR(app::powerMonitoring::update());
}