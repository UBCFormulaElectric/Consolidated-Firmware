#pragma once

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <span>

#include "io_semaphore.hpp"
#include "util_errorCodes.hpp"
#include "io_adbms.hpp"

namespace app::pack
{

struct OpenWireCheckBuffer
{
    uint32_t                 updated_ms = 0U;
    io::adbms::PackCellFlags cells_owc_ok{};
};

struct ThermOpenWireCheckBuffer
{
    uint32_t                  updated_ms = 0U;
    io::adbms::PackThermFlags therms_owc_ok{};
};

struct BalancingBuffer
{
    bool                          balancing_enabled = false;
    io::adbms::PackCells<uint8_t> pwm{};

    uint32_t                            updated_ms = 0U;
    io::adbms::PackCells<result<float>> voltages{};
};

inline io::adbms::VoltageBuffer       voltage_buffer{};    // Cell voltages
inline io::adbms::TemperatureBuffer   temp_buffer{};       // Cell temperatures
inline OpenWireCheckBuffer            cadc_owc_buffer{};   // C-ADC cell open wire results
inline OpenWireCheckBuffer            sadc_owc_buffer{};   // S-ADC cell open wire results
inline ThermOpenWireCheckBuffer       therm_owc_buffer{};  // Thermistor open wire results
inline io::adbms::SupplyBuffer        supply_buffer{};     // ADBMS supply voltages and die temp
inline io::adbms::DiagnosticBuffer    diag_buffer{};       // ADBMS OV/UV, thermal shdn, self test and supply flags
inline BalancingBuffer                balance_buffer{};    // Balancing enable, PWM duty and settled voltages
inline const io::semaphore::Semaphore buffer_lock{ true }; // Guards all buffers above across tasks

namespace alerts
{
    void init(); // Stop all alert debounce timers
    bool tick(); // Checks alerts, returns true if any fault is active
} // namespace alerts

namespace balancing
{
    void init(); // Clear balancing state
    void tick(); // Enable balancing, recompute PWM duty when voltages are new
    void stop(); // Disable balancing and clear duty
} // namespace balancing

namespace sequence
{
    void init(); // Reset readings and start in MEASURE state
    void tick(); // Run ADBMS state machine, updates buffers above
} // namespace sequence

template <typename T, size_t SEGS_PER_MSG, size_t VALUES_PER_SEG> class ArrayBroadcaster
{
    static constexpr size_t    MSG_COUNT = (io::adbms::NUM_SEGMENTS + SEGS_PER_MSG - 1) / SEGS_PER_MSG;
    std::array<T *, MSG_COUNT> messages_;

  public:
    template <typename... Messages>
    explicit ArrayBroadcaster(Messages &...messages) : messages_{ { reinterpret_cast<T *>(&messages)... } }
    {
        static_assert(sizeof...(Messages) == MSG_COUNT);
        static_assert(((sizeof(Messages) == SEGS_PER_MSG * VALUES_PER_SEG * sizeof(T)) && ...));
    }

    std::span<T, VALUES_PER_SEG> operator[](size_t segment) const
    {
        assert(segment < io::adbms::NUM_SEGMENTS);

        const size_t msg   = segment / SEGS_PER_MSG;
        const size_t first = (segment % SEGS_PER_MSG) * VALUES_PER_SEG;

        return std::span<T, VALUES_PER_SEG>{ messages_[msg] + first, VALUES_PER_SEG };
    }
};

template <typename T, size_t SEGS_PER_MSG>
using CellBroadcaster = ArrayBroadcaster<T, SEGS_PER_MSG, io::adbms::CELLS_PER_SEGMENT>;

template <typename T, size_t SEGS_PER_MSG>
using ThermBroadcaster = ArrayBroadcaster<T, SEGS_PER_MSG, io::adbms::THERMISTORS_PER_SEGMENT>;

} // namespace app::pack
