#include <gtest/gtest.h>

#include "ecuTestBase.hpp"
#include "app_tractiveSystem.hpp"
#include "fakes/test_fakes_tractiveSystem.hpp"
#include "app_canRx.hpp"
#include "app_canTx.hpp"
#include "jobs.hpp"

class AppTractiveSystemTest : public EcuTestBase
{
    protected:
    void board_setup() override
    {
        fakes::ts::reset();
        register_task(jobs_run100Hz_tick, 10);
        app::ts::broadcast();
    }
    void board_teardown() override {}

    // Sets both sensors to the same float value so the selected current is unambigious
    void setCurrent(float amps) 
    {
        fakes::ts::setCurrentLowResolution(amps);
        fakes::ts::setCurrentHighResolution(amps);
    }
};
// =============================================================================
// getVoltage() tests
// =============================================================================

TEST_F(AppTractiveSystemTest, getVoltage_returns_voltage_from_io) 
{
    fakes::ts::setVoltage(400.0f);
    EXPECT_FLOAT_EQ(app::ts::getVoltage(), 400.0f);
}

// =============================================================================
// getCurrent() tests
// =============================================================================

TEST_F(AppTractiveSystemTest, getCurrent_returns_high_res_current_when_low_res_within_range)
{
    fakes::ts::setCurrentLowResolution(50.0f);
    fakes::ts::setCurrentHighResolution(49.0f);
    // Should return the high res value because the low res value is within the ±70 A range
    EXPECT_FLOAT_EQ(app::ts::getCurrent(), 49.0f);
}

TEST_F(AppTractiveSystemTest, getCurrent_returns_low_res_current_when_low_res_out_of_range)
{
    fakes::ts::setCurrentLowResolution(100.0f);
    fakes::ts::setCurrentHighResolution(49.0f);
    // Should return the low res value because it is out of the ±70 A range
    EXPECT_FLOAT_EQ(app::ts::getCurrent(), 100.0f);
}

// =============================================================================
// broadcast() tests
// =============================================================================

TEST_F(AppTractiveSystemTest, broadcast_writes_voltage_current_power)
{
    fakes::ts::setVoltage(400.0f);
    setCurrent(50.0f);
    LetTimePass(10);

    EXPECT_FLOAT_EQ(app::can_tx::BMS_TractiveSystemVoltage_get(), 400.0f);
    EXPECT_FLOAT_EQ(app::can_tx::BMS_TractiveSystemCurrent_get(), 50.0f);
    EXPECT_FLOAT_EQ(app::can_tx::BMS_TractiveSystemPower_get(), 20.0f); // 400 * 50 = 20000 W = 20 kW
}

TEST_F(AppTractiveSystemTest, broadcast_writes_sensor_ok_flags)
{
    fakes::ts::setVoltageSnsDiagState(true);
    fakes::ts::setCurrentSnsDiagState(false);
    LetTimePass(10);

    EXPECT_TRUE(app::can_tx::BMS_VoltageSensorOk_get());
    EXPECT_FALSE(app::can_tx::BMS_CurrentSensorOk_get());
}

// =============================================================================
// overcurrent warning tests
// =============================================================================
TEST_F(AppTractiveSystemTest, overcurrent_warning_is_true_when_current_exceeds_threshold)
{
    setCurrent(MAX_TS_CHARGE_CURRENT_AMPS + 1.0f);

    LetTimePass(TS_OVERCURRENT_DEBOUNCE_DURATION_MS);
    EXPECT_FALSE(app::can_tx::BMS_Warning_TsOvercurrent_get());

    LetTimePass(10); 
    EXPECT_TRUE(app::can_tx::BMS_Warning_TsOvercurrent_get());

    setCurrent(0.0f);
    LetTimePass(10);
    EXPECT_FALSE(app::can_tx::BMS_Warning_TsOvercurrent_get());
}

TEST_F(AppTractiveSystemTest, overcurrent_warning_sets_on_discharge_overcurrent)
{
    setCurrent(MAX_TS_DISCHARGE_CURRENT_AMPS - 1.0f);
    LetTimePass(TS_OVERCURRENT_DEBOUNCE_DURATION_MS + 10);
    EXPECT_TRUE(app::can_tx::BMS_Warning_TsOvercurrent_get());
}