#include "app_lowVoltageSoC.hpp"

#include "app_canTx.hpp"
#include "app_math.hpp"
#include "io_time.hpp"

#include <algorithm>
#include <cstddef>

namespace app::lvSOC
{
struct OcvChargeAnchor
{
    float voltage_V;
    float charge_C;
};
constexpr float MAX_CHARGE_C{10252.8F};

// Used a prev. lookup table Liam had, not sure how accurate this is, maybe use Kevin's measurements he used last year?
std::array <OcvChargeAnchor, 17> ocvChargeAnchors
{{
    {2.518F, 0.0F}, {2.842F, 244.8F}, {3.019F, 532.8F}, {3.166F, 892.8F},
    {3.276F, 1252.8F}, {3.358F, 1612.8F}, {3.431F, 2152.8F}, {3.485F, 2692.8F},
    {3.555F, 3412.8F}, {3.625F, 4492.8F}, {3.710F, 5572.8F}, {3.808F, 6652.8F},
    {3.906F, 7732.8F}, {4.005F, 8812.8F}, {4.085F, 9532.8F}, {4.117F, 9892.8F},
    {4.177F, MAX_CHARGE_C},
}};

struct SocStats
{
    std::array<double, LV_PACK> charge_C;
    float previousCurrent_A;
    uint32_t previousTime_ms;
};
SocStats stats;

float cellPercent(const std::size_t cell)
{
    return static_cast<float>(stats.charge_C[cell] / static_cast<double>(MAX_CHARGE_C) * 100.0);
}

result<void> init(const std::span<const float> cellOCV_V)
{
    if (cellOCV_V.size() != LV_PACK)
    {
        return std::unexpected(ErrorCode::INSUFFICENT_DATA);
    }

    for (std::size_t cell{0}; cell < LV_PACK; cell++)
    {
        app::lvSOC::stats.charge_C[cell] = getChargeFromOCV(cellOCV_V[cell]);
    }

    stats.previousCurrent_A = 0.0F;
    stats.previousTime_ms = io::time::getCurrentMs();
    return {};
}

void update(const float current_A)
{
    const uint32_t now_ms{io::time::getCurrentMs()};
    const double elapsedTime_s{static_cast<double>(now_ms - stats.previousTime_ms) / 1000.0};
    stats.previousTime_ms = now_ms;

    double deltaCharge_C{0.0};
    float previousCurrent_A{stats.previousCurrent_A};
    app::math::trapezoidalRule(deltaCharge_C, previousCurrent_A, current_A, elapsedTime_s);
    stats.previousCurrent_A = current_A;

    for (double& charge_C : stats.charge_C)
    {
        charge_C += deltaCharge_C;
    }
}

float getPercent()
{
    const auto weakestCell{std::min_element(stats.charge_C.begin(), stats.charge_C.end())};
    return static_cast<float>(*weakestCell / static_cast<double>(MAX_CHARGE_C) * 100.0);
}

void broadcast()
{
    app::can_tx::VC_LvSoc_set(std::clamp(getPercent(), 0.0F, 100.0F));
}

float getChargeFromOCV(const float cellOCV_V)
{
    const auto upper{std::lower_bound(
        ocvChargeAnchors.begin(), ocvChargeAnchors.end(), cellOCV_V,
        [](const OcvChargeAnchor& anchor, const float voltage_V) { return anchor.voltage_V < voltage_V; })};

    const auto right{std::clamp(upper, ocvChargeAnchors.begin() + 1, ocvChargeAnchors.end() - 1)};
    const auto left{right - 1};

    const float chargePerVoltage{(right->charge_C - left->charge_C) / (right->voltage_V - left->voltage_V)};
    return left->charge_C + (cellOCV_V - left->voltage_V) * chargePerVoltage;
}
} // namespace app::lvSOC
