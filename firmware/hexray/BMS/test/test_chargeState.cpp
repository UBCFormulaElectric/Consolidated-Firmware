#include "test_fakes.hpp"
#include "test_BMSBase.hpp"
#include "app_states.hpp"
#include "app_precharge.hpp"
#include "io_irs.hpp"
#include "app_canAlerts.hpp"

using namespace app::can_utils;
using namespace app::states;
using namespace app::precharge;

class BmsChargeStateTest : public BMSBaseTest
{
  protected:
    // Drives the charge state into a "clean" precondition: charger connected, user enabled,
    // contactors closed, and all Elcon faults cleared.
    // Individual tests override whichever knobs they care about.
    void EnterChargeStateClean()
    {
        fakes::irs::setNegativeState(ContactorState::CONTACTOR_STATE_CLOSED);
        fakes::charger::setConnectionStatus(ChargerConnectedType::CHARGER_CONNECTED_WALL);
        app::can_rx::Debug_StartCharging_update(true);

        app::can_rx::Elcon_HardwareFailure_update(false);
        app::can_rx::Elcon_ChargerOverTemperature_update(false);
        app::can_rx::Elcon_InputVoltageError_update(false);
        app::can_rx::Elcon_ChargingDisabled_update(false);
        app::can_rx::Elcon_CommunicationTimeout_update(false);
        app::can_rx::Elcon_OutputCurrent_update(5.0f);
        app::can_rx::Elcon_OutputVoltage_update(400.0f);

        app::StateMachine::set_current_state(&charge_state);
    }
};

// =============================================================================
// runOnEntry
// =============================================================================

TEST_F(BmsChargeStateTest, entry_sets_can_state_and_resets_flags_and_closes_positive)
{
    // Pre-dirty the flags so we know entry actually clears them.
    app::can_tx::BMS_ChargingFaulted_set(true);
    app::can_tx::BMS_ChargingDone_set(true);
    io::irs::setPositive(ContactorState::CONTACTOR_STATE_OPEN);

    EnterChargeStateClean();

    ASSERT_STATE_EQ(charge_state);
    ASSERT_EQ(app::can_tx::BMS_State_get(), BmsState::BMS_CHARGE_STATE);
    ASSERT_FALSE(app::can_tx::BMS_ChargingFaulted_get());
    ASSERT_FALSE(app::can_tx::BMS_ChargingDone_get());
    ASSERT_EQ(io::irs::positiveState(), ContactorState::CONTACTOR_STATE_CLOSED);
}

// =============================================================================
// runOnExit (transition charge_state -> init_state via !user_enable)
// =============================================================================

TEST_F(BmsChargeStateTest, exit_opens_positive_clears_debug_charging_and_sends_stop_frame)
{
    EnterChargeStateClean();
    LetTimePass(10); // settle one tick in charge state

    app::can_rx::Debug_StartCharging_update(false);
    LetTimePass(10); // tick decides to leave; runOnExit runs on the SAME tick

    ASSERT_STATE_EQ(init_state);
    ASSERT_EQ(io::irs::positiveState(), ContactorState::CONTACTOR_STATE_OPEN);
    ASSERT_FALSE(app::can_rx::Debug_StartCharging_get());
    ASSERT_NEAR(app::can_tx::BMS_MaxChargingVoltage_get(), 0.0f, 0.02f);
    ASSERT_NEAR(app::can_tx::BMS_MaxChargingCurrent_get(), 0.0f, 0.02f);
    ASSERT_TRUE(app::can_tx::BMS_StopCharging_get());
}

// =============================================================================
// Fault paths
//
// Two-step behavior:
//   Tick 1 (in chargeState): runOnTick100Hz detects the fault, calls the charger module
//          to see if there was a charger fault. If there was, there is a stop command sent to the charger
//          and the state machine queues a transition to init_state.
//   Tick 2 (transition):    statemachine runs the run on exit and runOn100Hz
//          function for the new state on the next tick.
// =============================================================================

static void ExpectStopFrameSent()
{
    ASSERT_NEAR(app::can_tx::BMS_MaxChargingVoltage_get(), 0.0f, 0.02f);
    ASSERT_NEAR(app::can_tx::BMS_MaxChargingCurrent_get(), 0.0f, 0.02f);
    ASSERT_TRUE(app::can_tx::BMS_StopCharging_get());
}

TEST_F(BmsChargeStateTest, exit_charging_when_negative_contactor_opens)
{
    constexpr uint32_t ir_negative_debounce_period = 200U;
    EnterChargeStateClean();
    fakes::irs::setNegativeState(ContactorState::CONTACTOR_STATE_OPEN);
    // Need to wait for the debounce period for irs- in order for jobs to send state machine to init
    // added +20 is because the first tick the timer for debounce is started.
    LetTimePass(ir_negative_debounce_period + 10);
    // The state machine is called before jobs in the 100Hz task so runOnExit is called the tick after.
    LetTimePass(10);
    ExpectStopFrameSent();
    ASSERT_FALSE(app::can_rx::Debug_StartCharging_get());
    // Allow runOnEntry of init_state to set current state status.
    LetTimePass(10);
    ASSERT_STATE_EQ(init_state);
    ASSERT_EQ(io::irs::positiveState(), ContactorState::CONTACTOR_STATE_OPEN);
}

// Charger physical disconnect is NOT a fault — it's a clean exit to init, mirrors the
// user-disable path.
TEST_F(BmsChargeStateTest, charger_disconnect_returns_to_init_without_fault)
{
    EnterChargeStateClean();
    fakes::charger::setConnectionStatus(ChargerConnectedType::CHARGER_DISCONNECTED);
    LetTimePass(10);

    ASSERT_STATE_EQ(init_state);
    ASSERT_FALSE(app::can_tx::BMS_ChargingDone_get());
    ASSERT_EQ(io::irs::positiveState(), ContactorState::CONTACTOR_STATE_OPEN);
    ASSERT_FALSE(app::can_rx::Debug_StartCharging_get());
    ASSERT_TRUE(app::can_tx::BMS_StopCharging_get());
}

TEST_F(BmsChargeStateTest, exit_charging_on_elcon_hardware_failure)
{
    EnterChargeStateClean();
    app::can_rx::Elcon_HardwareFailure_update(true);
    LetTimePass(10);
    ExpectStopFrameSent();

    LetTimePass(10);
    ASSERT_STATE_EQ(init_state);
}

TEST_F(BmsChargeStateTest, exit_charging_on_elcon_over_temperature)
{
    EnterChargeStateClean();
    app::can_rx::Elcon_ChargerOverTemperature_update(true);
    LetTimePass(10);
    ExpectStopFrameSent();

    LetTimePass(10);
    ASSERT_STATE_EQ(init_state);
}

TEST_F(BmsChargeStateTest, exit_charging_on_elcon_input_voltage_error)
{
    EnterChargeStateClean();
    app::can_rx::Elcon_InputVoltageError_update(true);
    LetTimePass(10);
    ExpectStopFrameSent();

    LetTimePass(10);
    ASSERT_STATE_EQ(init_state);
}

TEST_F(BmsChargeStateTest, exit_charging_on_elcon_charging_disabled)
{
    EnterChargeStateClean();
    app::can_rx::Elcon_ChargingDisabled_update(true);
    LetTimePass(10);
    ExpectStopFrameSent();

    LetTimePass(10);
    ASSERT_STATE_EQ(init_state);
}

TEST_F(BmsChargeStateTest, exit_charging_on_elcon_comm_timeout)
{
    EnterChargeStateClean();
    app::can_rx::Elcon_CommunicationTimeout_update(true);
    LetTimePass(10);
    ExpectStopFrameSent();

    LetTimePass(10);
    ASSERT_STATE_EQ(init_state);
}

// Ensure we exit charging even for a transient fault.
TEST_F(BmsChargeStateTest, transient_charger_fault_still_exits_charge_state)
{
    EnterChargeStateClean();
    app::can_rx::Elcon_HardwareFailure_update(true);
    LetTimePass(10);
    ExpectStopFrameSent();

    // Clear the Elcon fault before the transition tick.
    app::can_rx::Elcon_HardwareFailure_update(false);
    LetTimePass(10);

    // But the queued fault_state transition (from the previous tick) still completes.
    ASSERT_STATE_EQ(init_state);
}

// =============================================================================
// User-disable path — transition to init, stop sent
// =============================================================================

TEST_F(BmsChargeStateTest, transition_to_init_when_user_disables)
{
    EnterChargeStateClean();
    LetTimePass(10);
    ASSERT_STATE_EQ(charge_state);

    app::can_rx::Debug_StartCharging_update(false);
    LetTimePass(10);

    ASSERT_STATE_EQ(init_state);
}
