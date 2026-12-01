#include <gtest/gtest.h>

#include "ecuTestBase.hpp"
#include "app_precharge.hpp"
#include "app_segments.hpp"
#include "app_canAlerts.hpp"
#include "app_canTx.hpp"
#include "test_fakes.hpp"
#include "jobs.hpp"

using namespace app::can_utils;
using namespace app::precharge;

class BmsPrechargeTest : public EcuTestBase
{
  protected:
    void board_setup() override 
    {
        register_task(jobs_run100Hz_tick, 10);
    }
    void board_teardown() override {}
    
    // Drives precharge into a start precondition: irs closed, TS voltage at 0, pack voltage 600V
    // Individual tests override whichever knobs they care about

    void StartOfPrecharge()
    {
        fakes::irs::setNegativeState(ContactorState::CONTACTOR_STATE_CLOSED);
        fakes::ts::setTsVoltage(0.0f);
        fakes::segments::setPackVoltage(600.0f);
        init();
        restart();
    }
};

// note: expected timing is 2700 ms base on RC curve. Lower bound timer is 50% of this, upper bound is 50% of this.

// upper bound timer expires (EXPIRED), Vts < Vthreshold (Vpack * 0.9) - FAILED
TEST_F(BmsPrechargeTest, not_charging_ts_voltage_rising_slowly)
{
    StartOfPrecharge();
    LetTimePass(PRECHARGE_COMPLETION_UPPER_BOUND - 10);
    fakes::ts::setTsVoltage(500);
    LetTimePass(20);
    ASSERT_EQ(app::can_tx::BMS_PrechargeFailureReason_get(), PrechargeFailure::RISING_SLOWLY);
    ASSERT_FALSE(app::can_tx::BMS_Info_CriticalPrechargeFailure_get());
    ASSERT_EQ(poll(), State::COOLDOWN);
}

// ts voltage rising too quickly (lower bound timer RUNNING) - FAILED
TEST_F(BmsPrechargeTest, not_charging_ts_voltage_rising_quickly)
{
    StartOfPrecharge();
    LetTimePass(PRECHARGE_COMPLETION_LOWER_BOUND - 500);
    fakes::ts::setTsVoltage(570);
    LetTimePass(10);
    ASSERT_EQ(app::can_tx::BMS_PrechargeFailureReason_get(), PrechargeFailure::RISING_QUICKLY);
    ASSERT_FALSE(app::can_tx::BMS_Info_CriticalPrechargeFailure_get());
    ASSERT_EQ(poll(), State::COOLDOWN);
}

// AIR negative open - FAILED
TEST_F(BmsPrechargeTest, air_negative_open)
{
    StartOfPrecharge();
    fakes::irs::setNegativeState(ContactorState::CONTACTOR_STATE_OPEN);
    LetTimePass(10);
    ASSERT_EQ(poll(), State::COOLDOWN);
}

// ts voltage < threshold voltage, lower bound timer hasn't expired - RUNNING
TEST_F(BmsPrechargeTest, ts_under_threshold_and_running_lower_timer)
{
    StartOfPrecharge();
    LetTimePass(PRECHARGE_COMPLETION_LOWER_BOUND - 500);
    fakes::ts::setTsVoltage(500);
    LetTimePass(10);
    ASSERT_EQ(app::can_tx::BMS_PrechargeFailureReason_get(), PrechargeFailure::NONE);
    ASSERT_FALSE(app::can_tx::BMS_Info_CriticalPrechargeFailure_get());
    ASSERT_EQ(poll(), State::RUNNING);
}

// ts voltage < threshold voltage, upper bound timer hasn't expired - RUNNING
TEST_F(BmsPrechargeTest, ts_under_threshold_and_running_upper_timer)
{
    StartOfPrecharge();
    LetTimePass(PRECHARGE_COMPLETION_UPPER_BOUND - 500);
    fakes::ts::setTsVoltage(500);
    LetTimePass(10);
    ASSERT_EQ(app::can_tx::BMS_PrechargeFailureReason_get(), PrechargeFailure::NONE);
    ASSERT_FALSE(app::can_tx::BMS_Info_CriticalPrechargeFailure_get());
    ASSERT_EQ(poll(), State::RUNNING);
}

// ts voltage > threshold voltage, low bound < timer < upper bound - SUCCESS
TEST_F(BmsPrechargeTest, ts_over_threshold_and_running_upper_timer)
{
    StartOfPrecharge();
    LetTimePass(PRECHARGE_COMPLETION_LOWER_BOUND + 500);
    fakes::ts::setTsVoltage(5700);
    LetTimePass(10);
    ASSERT_EQ(app::can_tx::BMS_PrechargeFailureReason_get(), PrechargeFailure::NONE);
    ASSERT_FALSE(app::can_tx::BMS_Info_CriticalPrechargeFailure_get());
    ASSERT_EQ(poll(), State::SUCCESS);
}

// Critical Failure Test (3 times precharge failure)
// Time is 3 * Completion bound + 2 * cooldown (1000ms) + 100ms buffer 
TEST_F(BmsPrechargeTest, critical_failure)
{
    StartOfPrecharge();
    fakes::ts::setTsVoltage(0);
    LetTimePass(PRECHARGE_COMPLETION_UPPER_BOUND * 3 + 2 * app::precharge::PRECHARGE_COOLDOWN_MS + 100);
    ASSERT_EQ(app::can_tx::BMS_PrechargeFailureReason_get(), PrechargeFailure::RISING_SLOWLY);
    ASSERT_TRUE(app::can_tx::BMS_Info_CriticalPrechargeFailure_get());
    ASSERT_EQ(poll(), State::COOLDOWN);
}
