#pragma once

#include "app_pack.hpp"
#include "io_adbms.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <span>

inline constexpr float V_FAULT_UV = 2.5f;
inline constexpr float V_FAULT_OV = 4.2f;

inline constexpr uint32_t TEMP_PERIOD_MS    = 1000;
inline constexpr uint32_t COWC_PERIOD_MS    = 5 * 1000;
inline constexpr uint32_t SOWC_PERIOD_MS    = 5 * 1000;
inline constexpr uint32_t BALANCE_PERIOD_MS = 120 * 1000;
inline constexpr uint32_t SETTLE_MS         = 10 * 1000;

namespace app::pack
{

namespace config
{
    [[nodiscard]] result<void> setSegmentConfig(io::adbms::ThermistorMux mux);
    [[nodiscard]] result<void> setPWMConfig(const io::adbms::PackCells<uint8_t> &duty);
    [[nodiscard]] result<void> checkSegmentConfig();
    [[nodiscard]] result<void> checkPWMConfig();
} // namespace config

namespace owc
{
    [[nodiscard]] OpenWireCheckBuffer check(
        const io::adbms::PackCells<result<float>> &odd_voltages,
        const io::adbms::PackCells<result<float>> &even_voltages);
    [[nodiscard]] ThermOpenWireCheckBuffer checkTherms(const io::adbms::PackTherms<result<float>> &therm_voltages);
} // namespace owc

// The backing CAN objects must contain a contiguous sequence of actual T objects, sizeof alone cannot prove this.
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

namespace broadcast
{
    void cellVoltages(const io::adbms::VoltageBuffer &stats);
    void cellTemps(const io::adbms::TemperatureBuffer &stats);
    void thermVoltages(const io::adbms::PackTherms<result<float>> &voltages);
    void cadcOpenWire(const OpenWireCheckBuffer &owc);
    void sadcOpenWire(const OpenWireCheckBuffer &owc);
    void thermOpenWire(const ThermOpenWireCheckBuffer &owc);
    void adbmsFlags(const io::adbms::DiagnosticBuffer &diag);
    void adbmsSupply(const io::adbms::SupplyBuffer &supply);
    void balancing(const io::adbms::PackCells<uint8_t> &duty);
} // namespace broadcast

} // namespace app::pack
