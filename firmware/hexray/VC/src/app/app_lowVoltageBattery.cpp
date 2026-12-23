#include "app_lowVoltageBattery.hpp"
#include "io_batteryMonitoring.hpp"
#include "io_batteryCharging.hpp"
#include "io_batteryMonitoring_datatypes.hpp"
#include "app_canTx.hpp"
#include "io_canTx.hpp"
#include "app_timer.hpp"
#include "app_lowVoltageSoC.hpp"

#include <numeric>

namespace app::lowVoltageBattery
{
auto balance_state{BalancingState::DISABLED};
auto balance_phase{BalancingPhase::ODD};
auto charge_state{ChargeState::STOPPED};
uint16_t active_balance_mask{0x0000};

app::Timer settle_timer(SETTLE_TIME_MS);
app::Timer balance_timer(BALANCE_TIME_MS);
app::Timer balance_readback_timer(BALANCE_READBACK_MS);

constexpr uint8_t NUM_CELLS{4};

constexpr std::array<CellBalance_BitMask, NUM_CELLS> CELL_BALANCE_MAP{
    { CellBalance_BitMask::CELL1, CellBalance_BitMask::CELL2, CellBalance_BitMask::CELL3, CellBalance_BitMask::CELL4 }
};

/**
 * @brief Determines the minimum cell amount from the 4 cells
 * @param voltages Array of cell voltages as floats
 * @return MinCell (value and index)
 */
MinCell get_min(const std::array<result<float>, NUM_CELLS> &voltages)
{
    MinCell min{ 0, std::numeric_limits<float>::max() };

    for (size_t i{0}; i < NUM_CELLS; i++)
    {
        if (voltages[i] && voltages[i].value() < min.value)
            min = { static_cast<uint8_t>(i + 1), voltages[i].value() };
    }
    return min;
}
MaxCell get_max(const std::array<result<float>, NUM_CELLS> &voltages)
{
    MaxCell max{ 0, 0.0f };

    for (size_t i{0}; i < NUM_CELLS; i++)
    {
        if (voltages[i] && voltages[i].value() > max.value)
            max = { static_cast<uint8_t>(i + 1), voltages[i].value() };
    }
    return max;
}

/**
 * @brief Creates the mask for you to send as a subcommand to balance
 * @param voltages, min_cell, phase
 * @return uint16_t: the bit mask
 */
uint16_t get_balance_mask(
    const std::array<result<float>, NUM_CELLS> &voltages,
    const MinCell                              &min_cell,
    const BalancingPhase                        phase)
{
    uint16_t mask{0x0000};

    for (uint8_t i{0}; i < NUM_CELLS; i++)
    {
        const bool is_odd{(i % 2 == 0)};
        if (phase == BalancingPhase::ODD && !is_odd)
            continue;
        if (phase == BalancingPhase::EVEN && is_odd)
            continue;

        if (!voltages[i])
            continue;
        if ((i + 1) == min_cell.index)
            continue;
        if (voltages[i].value() <= VUV)
            continue;
        if (voltages[i].value() - min_cell.value < DISCHARGE_THRESHOLD_V)
            continue;

        mask |= static_cast<uint16_t>(CELL_BALANCE_MAP[i]);
    }

    return mask;
}

/**
 * @brief Charging logic: SOC decides when to start and stop, cell voltages and chip faults always override it
 * @param soc_percent pack SOC from app::lvSOC
 * @param max_cell, min_cell
 * @param chip_fault true if the battery monitor reports any safety fault
 * @return 1 or 0: charge or not
 */
bool should_charge(const float soc_percent, const MaxCell max_cell, const MinCell min_cell, const bool chip_fault)
{
    switch (charge_state)
    {
        case ChargeState::STOPPED:
        {
            if (!chip_fault && (min_cell.value > VUV) && (max_cell.value < CHARGE_RESTART_V) &&
                (soc_percent < CHARGE_START_SOC))
                charge_state = ChargeState::CHARGING;
            break;
        }
        case ChargeState::CHARGING:
        {
            if (chip_fault || (min_cell.value < VUV) || (max_cell.value >= VOV) || (soc_percent >= CHARGE_STOP_SOC))
                charge_state = ChargeState::STOPPED;
            break;
        }
        default:
            charge_state = ChargeState::STOPPED;
            break;
    }
    return charge_state == ChargeState::CHARGING;
}

// Works with either driver
result<void> set_balancing(const uint16_t mask)
{
#if defined(REFACTORED_CODE_BUILD) && REFACTORED_CODE_BUILD
    return io::batteryMonitoring::setBalancing(mask);
#else
    return io::batteryMonitoring::send_balancing_subcommand(static_cast<CellBalance_BitMask>(mask));
#endif
}
result<uint16_t> get_balancing()
{
#if defined(REFACTORED_CODE_BUILD) && REFACTORED_CODE_BUILD
    return io::batteryMonitoring::getBalancing();
#else
    return io::batteryMonitoring::read_balancing_subcommand();
#endif
}

/**
 * @brief Balancing state machine: settle, then bleed the high cells, alternating odd and even cells
 * @param voltages, min_cell
 * @param allowed false turns balancing off and starts over from settling
 */
result<void>
    balancing_tick(const std::array<result<float>, NUM_CELLS> &voltages, const MinCell &min_cell, const bool allowed)
{
    if (!allowed)
    {
        // If this write fails, the state is kept so the next tick tries again
        if (balance_state == BalancingState::BALANCE)
            RETURN_IF_ERR(set_balancing(0));
        active_balance_mask = 0x0000;
        balance_state       = BalancingState::DISABLED;
        return {};
    }

    switch (balance_state)
    {
        case BalancingState::DISABLED:
        {
            settle_timer.restart();
            balance_state = BalancingState::SETTLE;
            break;
        }
        case BalancingState::SETTLE:
        {
            if (settle_timer.updateAndGetState() == app::Timer::TimerState::EXPIRED)
            {
                const uint16_t mask{get_balance_mask(voltages, min_cell, balance_phase)};
                balance_phase = (balance_phase == BalancingPhase::ODD) ? BalancingPhase::EVEN : BalancingPhase::ODD;
                RETURN_IF_ERR(set_balancing(mask));
                active_balance_mask = mask;
                balance_timer.restart();
                balance_readback_timer.restart();
                balance_state = BalancingState::BALANCE;
            }
            break;
        }
        case BalancingState::BALANCE:
        {
            if (balance_timer.updateAndGetState() == app::Timer::TimerState::EXPIRED)
            {
                LOG_IF_ERR(set_balancing(0));
                active_balance_mask = 0x0000;
                settle_timer.restart();
                balance_state = BalancingState::SETTLE;
            }
            else if (balance_readback_timer.updateAndGetState() == app::Timer::TimerState::EXPIRED)
            {
                // Report what the chip is really balancing
                balance_readback_timer.restart();
                if (const auto mask{get_balancing()}; mask.has_value())
                    active_balance_mask = mask.value();
            }
            break;
        }
        default:
            break;
    }
    return {};
}
} // namespace app::lowVoltageBattery

namespace app::batteryMonitoring
{
using namespace app::lowVoltageBattery;

result<void> init()
{
    static bool init_done{false};

    if (!init_done)
    {
        for (int tries{0}; tries < 10 && !init_done; tries++)
        {
#if defined(REFACTORED_CODE_BUILD) && REFACTORED_CODE_BUILD
            init_done = io::batteryMonitoring::init().has_value();
#else
            init_done = io::batteryMonitoring::Init().has_value();
#endif
        }

        if (!init_done)
            return std::unexpected(ErrorCode::ERROR);
    }
    return {};
}
result<void> update()
{
    // 1. Check for fault
#if defined(REFACTORED_CODE_BUILD) && REFACTORED_CODE_BUILD
    const auto safetyA_status{io::batteryMonitoring::getStatus<SafetyStatusA>()};
    const auto safetyB_status{io::batteryMonitoring::getStatus<SafetyStatusB>()};
#else
    const auto safetyA_status{io::batteryMonitoring::get_safety_alert_a()};
    const auto safetyB_status{io::batteryMonitoring::get_safety_alert_b()};
#endif

    can_tx::VC_CELL_VOV_set(safetyA_status.has_value() && safetyA_status->bits.COV);
    can_tx::VC_CELL_VUV_set(safetyA_status.has_value() && safetyA_status->bits.CUV);
    can_tx::VC_ICOverTemperature_set(safetyB_status.has_value() && safetyB_status->bits.OTINT);

    // 2) event path only
#if defined(REFACTORED_CODE_BUILD) && REFACTORED_CODE_BUILD
    const bool alert_pending{io::batteryMonitoring::consumeAlertPending()};
#else
    const bool alert_pending{io::batteryMonitoring::consume_alert_pending()};
#endif
    if (alert_pending)
    {
#if defined(REFACTORED_CODE_BUILD) && REFACTORED_CODE_BUILD
        const auto alarm_status{io::batteryMonitoring::getStatus<AlertStatus>()};
#else
        const auto alarm_status{io::batteryMonitoring::read_alarm_status()};
#endif
        if (alarm_status.has_value() && alarm_status->bits.SSA)
        {
            bool snapshot_valid{false};
            if (safetyA_status.has_value() && safetyA_status->bits.COV)
            {
#if defined(REFACTORED_CODE_BUILD) && REFACTORED_CODE_BUILD
                const auto vov_snapshot{io::batteryMonitoring::getCellSnapshot(OV_SNAPSHOT)};
#else
                const auto vov_snapshot{io::batteryMonitoring::get_voltage_OV(COV_SNAPSHOT)};
#endif
                if (vov_snapshot.has_value())
                {
                    can_tx::VC_CELL1_VOVSnapshot_set(static_cast<float>(vov_snapshot.value()[0]) / 1000.0f);
                    can_tx::VC_CELL2_VOVSnapshot_set(static_cast<float>(vov_snapshot.value()[1]) / 1000.0f);
                    can_tx::VC_CELL3_VOVSnapshot_set(static_cast<float>(vov_snapshot.value()[3]) / 1000.0f);
                    can_tx::VC_CELL4_VOVSnapshot_set(static_cast<float>(vov_snapshot.value()[4]) / 1000.0f);
                    snapshot_valid = true;
                }
            }

            if (safetyA_status.has_value() && safetyA_status->bits.CUV)
            {
#if defined(REFACTORED_CODE_BUILD) && REFACTORED_CODE_BUILD
                const auto vuv_snapshot{io::batteryMonitoring::getCellSnapshot(UV_SNAPSHOT)};
#else
                const auto vuv_snapshot{io::batteryMonitoring::get_voltage_UV(CUV_SNAPSHOT)};
#endif
                if (vuv_snapshot.has_value())
                {
                    can_tx::VC_CELL1_VUVSnapshot_set(static_cast<float>(vuv_snapshot.value()[0]) / 1000.0f);
                    can_tx::VC_CELL2_VUVSnapshot_set(static_cast<float>(vuv_snapshot.value()[1]) / 1000.0f);
                    can_tx::VC_CELL3_VUVSnapshot_set(static_cast<float>(vuv_snapshot.value()[3]) / 1000.0f);
                    can_tx::VC_CELL4_VUVSnapshot_set(static_cast<float>(vuv_snapshot.value()[4]) / 1000.0f);
                    snapshot_valid = true;
                }
            }
            if (snapshot_valid)
                io::can_tx::VC_BatteryMonitoring_Faults_sendAperiodic();
        }
    }

    // 2. Read voltages and currents
#if defined(REFACTORED_CODE_BUILD) && REFACTORED_CODE_BUILD
    const auto cell1_voltage{io::batteryMonitoring::getVoltage(CELL1_V)};
    const auto cell2_voltage{io::batteryMonitoring::getVoltage(CELL2_V)};
    const auto cell3_voltage{io::batteryMonitoring::getVoltage(CELL3_V)};
    const auto cell4_voltage{io::batteryMonitoring::getVoltage(CELL4_V)};
    const auto pack_voltage{io::batteryMonitoring::getVoltage(PACK_V)};
    const auto load_voltage{io::batteryMonitoring::getVoltage(LOAD_V)};
    const auto current{io::batteryMonitoring::getCurrent()};
#else
    const auto cell1_voltage{io::batteryMonitoring::get_voltage_cell(CellReading::CELL1)};
    const auto cell2_voltage{io::batteryMonitoring::get_voltage_cell(CellReading::CELL2)};
    const auto cell3_voltage{io::batteryMonitoring::get_voltage_cell(CellReading::CELL3)};
    const auto cell4_voltage{io::batteryMonitoring::get_voltage_cell(CellReading::CELL4)};
    const auto pack_voltage{io::batteryMonitoring::get_voltage_system(SystemReading::PACK_V)};
    const auto load_voltage{io::batteryMonitoring::get_voltage_system(SystemReading::LOAD_V)};
    const auto current{io::batteryMonitoring::get_current()};
#endif
    const std::array<result<float>, NUM_CELLS> cell_voltages{ {
        cell1_voltage,
        cell2_voltage,
        cell3_voltage,
        cell4_voltage,
    } };

    // 2.1 LV SOC: seed each series cell from its resting voltage on the first good read, then coulomb count
    static bool soc_initialized{false};
    if (not soc_initialized)
    {
        if (cell1_voltage && cell2_voltage && cell3_voltage && cell4_voltage)
        {
            const std::array<float, LV_PACK> cell_ocv_V{ {
            cell1_voltage.value(), cell2_voltage.value(), cell3_voltage.value(), cell4_voltage.value()
            } };
            if (app::lvSOC::init(cell_ocv_V))
            {
                soc_initialized = true;
            }
        }
    }
    else if (current.has_value())
    {
        app::lvSOC::update(current.value());
    }

    // 2.2 Only charge or balance if every input was read this tick and the chip reports no fault
    const bool inputs_valid{soc_initialized && cell1_voltage && cell2_voltage && cell3_voltage && cell4_voltage &&
                              current && safetyA_status && safetyB_status};
    const bool chip_fault{inputs_valid && ((safetyA_status->raw_status & SAFETY_A_FAULTS) != 0 ||
                                             (safetyB_status->raw_status & SAFETY_B_FAULTS) != 0)};

    // 3. Balancing
    const MinCell min_cell{get_min(cell_voltages)};
    const MaxCell max_cell{get_max(cell_voltages)};
    const float   imbalance_magnitude{(min_cell.index != 0 && max_cell.index != 0) ? (max_cell.value - min_cell.value) : 0.0f};
    const bool balance_allowed{inputs_valid && !chip_fault && (min_cell.value > BALANCE_MIN_CELL_V) &&
                                 (current.value() > BALANCE_MIN_CURRENT_A)};
    LOG_IF_ERR(balancing_tick(cell_voltages, min_cell, balance_allowed));
    const uint16_t c1_mV{static_cast<uint16_t>(cell1_voltage.value_or(0.0f) * 1000.0f)};
    const uint16_t c2_mV{static_cast<uint16_t>(cell2_voltage.value_or(0.0f) * 1000.0f)};
    const uint16_t c3_mV{static_cast<uint16_t>(cell3_voltage.value_or(0.0f) * 1000.0f)};
    const uint16_t c4_mV{static_cast<uint16_t>(cell4_voltage.value_or(0.0f) * 1000.0f)};
    const uint16_t diff_mV{static_cast<uint16_t>(imbalance_magnitude * 1000.0f)};

    // 4. Charging
    // A failed read pauses the charger but keeps the charge state, so a single I2C glitch doesn't end the charge early
    const bool charge_enable{inputs_valid && should_charge(app::lvSOC::getPercent(), max_cell, min_cell, chip_fault)};
    can_tx::VC_Charging_set(charge_enable);
    charge_enable ? io::batteryCharging::charger_enable() : io::batteryCharging::charger_disable();

    // 5. Broadcasting Data
    can_tx::VC_CELL1_Voltage_set(cell1_voltage.value_or(0.0f));
    can_tx::VC_CELL2_Voltage_set(cell2_voltage.value_or(0.0f));
    can_tx::VC_CELL3_Voltage_set(cell3_voltage.value_or(0.0f));
    can_tx::VC_CELL4_Voltage_set(cell4_voltage.value_or(0.0f));

    can_tx::VC_PACK_Voltage_set(pack_voltage.value_or(0.0f));
    can_tx::VC_LOAD_Voltage_set(load_voltage.value_or(0.0f));
    can_tx::VC_SenseCurrent_set(current.value_or(0.0f));

    can_tx::VC_BalancingState_set(static_cast<uint8_t>(balance_state));
    can_tx::VC_ImbalanceMagnitude_set(imbalance_magnitude);
    can_tx::VC_BalancingLeader_set(min_cell.index);
    can_tx::VC_BalancingCell_set(static_cast<uint8_t>(active_balance_mask));

    if (soc_initialized)
        app::lvSOC::broadcast();

    io::can_tx::VC_BatteryMonitoring_Data_sendAperiodic();

    return {};
}
} // namespace app::batteryMonitoring
