#include "app_pack.hpp"
#include "app_pack_internal.hpp"
#include "app_canTx.hpp"
#include "app_tractiveSystem.hpp"
#include "io_adbms.hpp"
#include "state_estimation/app_kalman_filter.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <util_errorCodes.hpp>
#include <algorithm>
#include <limits>

namespace
{
constexpr size_t P30B_SOC_N  = 21U;
constexpr size_t P30B_TEMP_N = 4U;

// Capacity of a one P30B cell in ampere-seconds
constexpr float P30B_CAP_AS = 10800.000000f;

constexpr std::array<float, P30B_SOC_N> P30B_SOC_BP = {
    { 0.0000f, 0.0500f, 0.1000f, 0.1500f, 0.2000f, 0.2500f, 0.3000f, 0.3500f, 0.4000f, 0.4500f, 0.5000f,
      0.5500f, 0.6000f, 0.6500f, 0.7000f, 0.7500f, 0.8000f, 0.8500f, 0.9000f, 0.9500f, 1.0000f }
};

constexpr std::array<float, P30B_TEMP_N> P30B_TEMP_BP_C = { { 10.00f, 23.00f, 35.00f, 45.00f } };

using P30BTable = std::array<std::array<float, P30B_TEMP_N>, P30B_SOC_N>;

// Open circuit voltage of one cell, in volts.
constexpr P30BTable P30B_OCV_V = { {
    { { 2.93650000f, 2.94040000f, 2.92633333f, 2.91900000f } },
    { { 3.16150000f, 3.15846667f, 3.15166667f, 3.14850000f } },
    { { 3.26100000f, 3.25753333f, 3.25166667f, 3.24900000f } },
    { { 3.33950000f, 3.33646667f, 3.33200000f, 3.33000000f } },
    { { 3.41400000f, 3.41270000f, 3.40983333f, 3.40850000f } },
    { { 3.47500000f, 3.47326667f, 3.47066667f, 3.46950000f } },
    { { 3.53300000f, 3.53126667f, 3.52966667f, 3.52900000f } },
    { { 3.57600000f, 3.57513333f, 3.57466667f, 3.57450000f } },
    { { 3.62250000f, 3.62250000f, 3.62283333f, 3.62300000f } },
    { { 3.67050000f, 3.67180000f, 3.67266667f, 3.67300000f } },
    { { 3.72250000f, 3.72336667f, 3.72550000f, 3.72650000f } },
    { { 3.76700000f, 3.76916667f, 3.77183333f, 3.77300000f } },
    { { 3.81050000f, 3.81266667f, 3.81533333f, 3.81650000f } },
    { { 3.85250000f, 3.85423333f, 3.85683333f, 3.85800000f } },
    { { 3.90600000f, 3.90643333f, 3.90850000f, 3.90950000f } },
    { { 3.95450000f, 3.95536667f, 3.95683333f, 3.95750000f } },
    { { 4.00850000f, 4.00936667f, 4.01050000f, 4.01100000f } },
    { { 4.05600000f, 4.05686667f, 4.05833333f, 4.05900000f } },
    { { 4.07800000f, 4.07930000f, 4.08083333f, 4.08150000f } },
    { { 4.09900000f, 4.10116667f, 4.10283333f, 4.10350000f } },
    { { 4.16650000f, 4.16780000f, 4.17100000f, 4.17250000f } },
} };

// Series resistance of one cell while discharging, in ohms.
constexpr P30BTable P30B_R0_DIS_OHM = { {
    { { 0.07083453f, 0.05563725f, 0.03550818f, 0.01513335f } },
    { { 0.07083453f, 0.05563725f, 0.03550818f, 0.01513335f } },
    { { 0.01045934f, 0.00315000f, 0.01853349f, 0.01795000f } },
    { { 0.02484000f, 0.01953264f, 0.01715625f, 0.01601668f } },
    { { 0.02073636f, 0.01770543f, 0.01580122f, 0.01475000f } },
    { { 0.01783676f, 0.01564444f, 0.01475714f, 0.01404375f } },
    { { 0.01484375f, 0.01445484f, 0.01369833f, 0.01290000f } },
    { { 0.01649875f, 0.01067419f, 0.00928793f, 0.00787143f } },
    { { 0.01825405f, 0.01256912f, 0.00989138f, 0.00860200f } },
    { { 0.01750000f, 0.01257857f, 0.01029844f, 0.00925000f } },
    { { 0.01713750f, 0.01201667f, 0.01036212f, 0.00890172f } },
    { { 0.01681111f, 0.01231176f, 0.01082000f, 0.00968594f } },
    { { 0.01739429f, 0.01202500f, 0.01069394f, 0.00946000f } },
    { { 0.01680000f, 0.01239375f, 0.01071935f, 0.00925536f } },
    { { 0.01782344f, 0.01292333f, 0.01108704f, 0.00985000f } },
    { { 0.01791094f, 0.01331000f, 0.01122593f, 0.01032593f } },
    { { 0.01801111f, 0.01272344f, 0.01123387f, 0.01036000f } },
    { { 0.01850000f, 0.01323714f, 0.01134394f, 0.01023333f } },
    { { 0.01861250f, 0.01294821f, 0.01101731f, 0.00976667f } },
    { { 0.01882647f, 0.01357273f, 0.01135714f, 0.00978158f } },
    { { 0.01882647f, 0.01357273f, 0.01135714f, 0.00978158f } },
} };

// RC branch resistance of one cell while discharging, in ohms.
constexpr P30BTable P30B_R1_DIS_OHM = { {
    // NOTE: 45 C (and 35 C at SOC 0.10) were bad fits (R1 up to 8.8 MOhm). Replaced with the nearest good temperature
    // so the model stays sane at low SOC. Refit these from pulse-and-rest tests.
    { { 0.25501617f, 0.15832715f, 0.15887515f, 0.15887515f } }, // 45 C was 1723712.76, copied from 35 C
    { { 0.25501617f, 0.15832715f, 0.15887515f, 0.15887515f } }, // 45 C was 1723712.76, copied from 35 C
    { { 0.12435599f, 0.10125000f, 0.10125000f, 0.10125000f } }, // 35 C was 8772007.78, 45 C was 1079585.57, copied from 23 C
    { { 0.02929333f, 0.03280582f, 0.03189375f, 0.03189375f } }, // 45 C was 226265.24, copied from 35 C
    { { 0.01586070f, 0.01644790f, 0.01693767f, 0.01715000f } },
    { { 0.01422540f, 0.01219556f, 0.01301786f, 0.01428958f } },
    { { 0.01507530f, 0.01069766f, 0.01044258f, 0.00960000f } },
    { { 0.01351077f, 0.01165544f, 0.01054033f, 0.01046190f } },
    { { 0.01257407f, 0.01153422f, 0.00994473f, 0.00883411f } },
    { { 0.01250000f, 0.01190476f, 0.01081490f, 0.00945000f } },
    { { 0.01286250f, 0.01145833f, 0.01114082f, 0.00987181f } },
    { { 0.01300317f, 0.01157824f, 0.01200500f, 0.01095252f } },
    { { 0.01211876f, 0.01098500f, 0.01134452f, 0.01029000f } },
    { { 0.01143333f, 0.01086339f, 0.01146953f, 0.01005020f } },
    { { 0.01130265f, 0.01013917f, 0.00911681f, 0.00857500f } },
    { { 0.01188536f, 0.01024000f, 0.00920220f, 0.00923771f } },
    { { 0.01300317f, 0.01130265f, 0.01049260f, 0.01029000f } },
    { { 0.01250000f, 0.01181580f, 0.01134452f, 0.01066667f } },
    { { 0.01000417f, 0.00946512f, 0.00885542f, 0.00853333f } },
    { { 0.00793035f, 0.00744394f, 0.00714286f, 0.00647467f } },
    { { 0.00793035f, 0.00744394f, 0.00714286f, 0.00647467f } },
} };

// RC branch time constant of one cell while discharging, in seconds.
constexpr P30BTable P30B_TAU1_DIS_S = { {
    // NOTE: 45 C (and 35 C at SOC 0.10) were bad fits (tau1 up to 1.1e10 s, so V1 never decays). Replaced with the
    // nearest good temperature so the model stays sane at low SOC. Refit these from pulse-and-rest tests.
    { { 30.51133733f, 30.66089373f, 65.98486785f, 65.98486785f } }, // 45 C was 894272663.74, copied from 35 C
    { { 30.51133733f, 30.66089373f, 65.98486785f, 65.98486785f } }, // 45 C was 894272663.74, copied from 35 C
    { { 28.97967789f, 24.66303462f, 24.66303462f, 24.66303462f } }, // 35 C was 11318785970.07, 45 C was 2453602231.18, copied from 23 C
    { { 38.11494687f, 60.24635791f, 84.90187016f, 84.90187016f } }, // 45 C was 914204893.77, copied from 35 C
    { { 17.46666335f, 35.43178459f, 50.39028822f, 64.87159195f } },
    { { 13.58106366f, 22.63299846f, 39.79079143f, 58.19019522f } },
    { { 11.92848837f, 20.08683828f, 32.01283740f, 34.76059497f } },
    { { 23.69699636f, 15.96281797f, 17.12481575f, 16.15406563f } },
    { { 27.82616432f, 27.36279264f, 20.71028955f, 18.43915194f } },
    { { 19.57615189f, 28.03673252f, 26.01377645f, 24.66303462f } },
    { { 17.86940293f, 19.57615189f, 24.06649415f, 21.67572580f } },
    { { 17.38029748f, 21.61584858f, 29.72013412f, 29.33182797f } },
    { { 19.79825777f, 20.59699077f, 30.10834473f, 29.72013412f } },
    { { 17.86940293f, 27.55538335f, 39.23226389f, 35.87915009f } },
    { { 18.46390358f, 23.39487665f, 25.44253550f, 29.72013412f } },
    { { 16.34516968f, 21.27643145f, 21.48858984f, 29.26121629f } },
    { { 17.38029748f, 18.46390358f, 22.87210480f, 29.72013412f } },
    { { 19.57615189f, 25.25918085f, 30.10834473f, 34.76059497f } },
    { { 17.86940293f, 23.31026209f, 28.34295403f, 34.76059497f } },
    { { 12.04313898f, 22.97170887f, 28.03673252f, 28.45776931f } },
    { { 12.04313898f, 22.97170887f, 28.03673252f, 28.45776931f } },
} };

// Series resistance of one cell while charging, in ohms.
constexpr P30BTable P30B_R0_CHG_OHM = { {
    { { 0.02044130f, 0.01613875f, 0.01446711f, 0.01295588f } },
    { { 0.02044130f, 0.01613875f, 0.01446711f, 0.01295588f } },
    { { 0.02187750f, 0.01666200f, 0.01383261f, 0.01199167f } },
    { { 0.01905000f, 0.01452692f, 0.01228800f, 0.01144792f } },
    { { 0.01712742f, 0.01240000f, 0.01044333f, 0.00983333f } },
    { { 0.01614394f, 0.01145857f, 0.00942742f, 0.00834138f } },
    { { 0.01586528f, 0.01106912f, 0.00922353f, 0.00847500f } },
    { { 0.01607381f, 0.01122368f, 0.00935000f, 0.00870000f } },
    { { 0.01501842f, 0.01135147f, 0.00994844f, 0.00883710f } },
    { { 0.01548194f, 0.01188387f, 0.01061000f, 0.00967143f } },
    { { 0.01575294f, 0.01188710f, 0.01024821f, 0.00912308f } },
    { { 0.01565000f, 0.01192333f, 0.01004286f, 0.00886731f } },
    { { 0.01587000f, 0.01152500f, 0.00984286f, 0.00890000f } },
    { { 0.01515887f, 0.01091912f, 0.00987500f, 0.00873393f } },
    { { 0.01316071f, 0.01173333f, 0.01008182f, 0.00922759f } },
    { { 0.01466983f, 0.00935000f, 0.01076668f, 0.00881094f } },
    { { 0.01468600f, 0.01038378f, 0.00853088f, 0.00787500f } },
    { { 0.01649429f, 0.01163125f, 0.01033261f, 0.00907391f } },
    { { 0.01649394f, 0.01245000f, 0.01016731f, 0.00859167f } },
    { { 0.01775517f, 0.01226522f, 0.01037900f, 0.00904896f } },
    { { 0.01775517f, 0.01226522f, 0.01037900f, 0.00904896f } },
} };

// RC branch resistance of one cell while charging, in ohms.
constexpr P30BTable P30B_R1_CHG_OHM = { {
    { { 0.01620974f, 0.01751338f, 0.01427077f, 0.01221719f } },
    { { 0.01620974f, 0.01751338f, 0.01427077f, 0.01221719f } },
    { { 0.00691096f, 0.00844185f, 0.00780201f, 0.00816548f } },
    { { 0.00857500f, 0.00944808f, 0.00873422f, 0.00886637f } },
    { { 0.01056873f, 0.01250000f, 0.01143167f, 0.01109167f } },
    { { 0.01127856f, 0.01215297f, 0.01056873f, 0.01003135f } },
    { { 0.01240211f, 0.01152299f, 0.01148897f, 0.01109167f } },
    { { 0.01418528f, 0.01283632f, 0.01215000f, 0.01280000f } },
    { { 0.01351015f, 0.01165091f, 0.01081333f, 0.01046603f } },
    { { 0.01261006f, 0.01049260f, 0.01029000f, 0.00979857f } },
    { { 0.01195539f, 0.01046624f, 0.00946717f, 0.00879359f } },
    { { 0.01143333f, 0.01014095f, 0.00952381f, 0.00885542f } },
    { { 0.01194667f, 0.01012500f, 0.00952381f, 0.00960000f } },
    { { 0.02255692f, 0.01152299f, 0.01109167f, 0.00962971f } },
    { { 0.01951560f, 0.01386667f, 0.01150568f, 0.01022741f } },
    // NOTE: 35 C was a bad fit; interpolated between 23 C and 45 C. Refit from pulse-and-rest tests.
    { { 0.01997612f, 0.01663750f, 0.01372265f, 0.01129361f } }, // 35 C was 226897.66
    { { 0.01854019f, 0.01354788f, 0.01208112f, 0.01147500f } },
    { { 0.01361177f, 0.00904018f, 0.00780201f, 0.00791498f } },
    { { 0.01361177f, 0.00945000f, 0.00885542f, 0.00818833f } },
    { { 0.02007114f, 0.01562478f, 0.02063464f, 0.02475818f } },
    { { 0.02007114f, 0.01562478f, 0.02063464f, 0.02475818f } },
} };

// RC branch time constant of one cell while charging, in seconds.
constexpr P30BTable P30B_TAU1_CHG_S = { {
    { { 8.87165295f, 12.86953810f, 15.99760120f, 17.60612858f } },
    { { 8.87165295f, 12.86953810f, 15.99760120f, 17.60612858f } },
    { { 19.96903649f, 23.88285926f, 22.32019685f, 21.76125456f } },
    { { 29.72013412f, 37.27671435f, 32.52194339f, 39.07266895f } },
    { { 28.55491327f, 44.81420118f, 42.30319257f, 49.83288655f } },
    { { 21.10664896f, 31.66030274f, 28.55491327f, 31.09611078f } },
    { { 20.24215670f, 22.52600345f, 25.92940848f, 31.40173602f } },
    { { 23.74093145f, 23.64866498f, 24.66303462f, 34.76059497f } },
    { { 18.11369152f, 20.79120253f, 23.46952883f, 24.02919660f } },
    { { 18.96256110f, 22.87210480f, 29.72013412f, 32.74590996f } },
    { { 18.72369955f, 25.33863874f, 26.22142295f, 26.35118177f } },
    { { 17.86940293f, 26.11018876f, 28.03673252f, 28.34295403f } },
    { { 21.27643145f, 24.66303462f, 28.03673252f, 34.76059497f } },
    { { 37.40908149f, 22.52600345f, 31.40173602f, 30.17891850f } },
    { { 19.30714042f, 34.76059497f, 32.24195100f, 33.75347224f } },
    // NOTE: 35 C was a bad fit; interpolated between 23 C and 45 C. Refit from pulse-and-rest tests.
    { { 20.26613977f, 22.12462197f, 28.51758076f, 33.84504642f } }, // 35 C was 916761456.08
    { { 16.39974519f, 16.84140447f, 18.14299484f, 24.66303462f } },
    { { 15.05662094f, 15.90814866f, 22.32019685f, 30.28085308f } },
    { { 13.83125590f, 24.66303462f, 28.34295403f, 28.71032962f } },
    { { 19.84500334f, 27.69980701f, 50.28894551f, 73.45802012f } },
    { { 19.84500334f, 27.69980701f, 50.28894551f, 73.45802012f } },
} };

constexpr size_t DEFAULT_TEMP     = 23.0f;

constexpr size_t NUM_STATES       = 2U; // SOC, V1
constexpr size_t NUM_INPUTS       = 3U; // I, T, dt
constexpr size_t NUM_MEASUREMENTS = 1U; // V_term
using Ekf = app::stateEstimation::ekf<float, NUM_STATES, NUM_INPUTS, NUM_MEASUREMENTS>;

Ekf::dual_t lookup(const P30BTable &table, const Ekf::dual_t &soc, const float temp)
{
    const float s = std::clamp(static_cast<float>(autodiff::val(soc)), P30B_SOC_BP.front(), P30B_SOC_BP.back());
    const float t = std::clamp(temp, P30B_TEMP_BP_C.front(), P30B_TEMP_BP_C.back());

    size_t i = 0U; // SOC [i, i+1]
    while (i < P30B_SOC_N - 2U && s > P30B_SOC_BP[i + 1U]) ++i;
    size_t j = 0U; // temperature [j, j+1]
    while (j < P30B_TEMP_N - 2U && t > P30B_TEMP_BP_C[j + 1U]) ++j;

    const float       ft = (t - P30B_TEMP_BP_C[j]) / (P30B_TEMP_BP_C[j + 1U] - P30B_TEMP_BP_C[j]);
    const Ekf::dual_t fs = (soc - P30B_SOC_BP[i]) / (P30B_SOC_BP[i + 1U] - P30B_SOC_BP[i]);

    const float lo = table[i][j] + ft * (table[i][j + 1U] - table[i][j]);                // value at SOC_BP[i]
    const float hi = table[i + 1U][j] + ft * (table[i + 1U][j + 1U] - table[i + 1U][j]); // value at SOC_BP[i+1]
    return lo + fs * (hi - lo);
}

// SOC(k+1) = SOC − I·dt / Q_cap
Ekf::dual_t socNext(const Eigen::Matrix<Ekf::dual_t, NUM_STATES, 1> &x, const Eigen::Matrix<float, NUM_INPUTS, 1> &u)
{
    return x(0) - u(0) * u(2) / P30B_CAP_AS;
}

// V1(k+1) = e^(−dt/τ1)·V1 + R1·(1 − e^(−dt/τ1))·I
Ekf::dual_t v1Next(const Eigen::Matrix<Ekf::dual_t, NUM_STATES, 1> &x, const Eigen::Matrix<float, NUM_INPUTS, 1> &u)
{
    const bool        charging = u(0) < 0.0f;
    const Ekf::dual_t R1       = lookup(charging ? P30B_R1_CHG_OHM : P30B_R1_DIS_OHM, x(0), u(1));
    const Ekf::dual_t tau1     = lookup(charging ? P30B_TAU1_CHG_S : P30B_TAU1_DIS_S, x(0), u(1));
    const Ekf::dual_t decay    = exp(-u(2) / tau1);
    return decay * x(1) + R1 * (1.0f - decay) * u(0);
}

// V_term = OCV(SOC, T) − R0·I − V1
Ekf::dual_t terminalVoltage(const Eigen::Matrix<Ekf::dual_t, NUM_STATES, 1> &x, const Eigen::Matrix<float, NUM_INPUTS, 1> &u)
{
    const Ekf::dual_t R0 = lookup(u(0) < 0.0f ? P30B_R0_CHG_OHM : P30B_R0_DIS_OHM, x(0), u(1));
    return lookup(P30B_OCV_V, x(0), u(1)) - R0 * u(0) - x(1);
}

const std::array<Ekf::StateFunction, NUM_STATES> predict_step = { { socNext, v1Next } };
const Ekf::UpdateSteps update_steps{
    Ekf::UpdateStep<1>{ .h = { { terminalVoltage } }, .R = Eigen::Matrix<float, 1, 1>::Constant(1e-4f) } // ±10 mV
};
const Eigen::Matrix<float, NUM_STATES, NUM_STATES> Q(Eigen::Vector2f(1e-8f, 1e-8f).asDiagonal());    // model error per step
const Eigen::Matrix<float, NUM_STATES, NUM_STATES> P0(Eigen::Vector2f(2.5e-3f, 1e-4f).asDiagonal()); // start: SOC ±5%, V1 ±10 mV

float socFromOcv(const float v, const float temp)
{
    float prev_soc = P30B_SOC_BP[0];
    float prev_ocv = static_cast<float>(autodiff::val(lookup(P30B_OCV_V, Ekf::dual_t(prev_soc), temp)));
    if (v <= prev_ocv)
        return 0.0f;

    for (size_t i = 1U; i < P30B_SOC_N; ++i)
    {
        const float soc = P30B_SOC_BP[i];
        const float ocv = static_cast<float>(autodiff::val(lookup(P30B_OCV_V, Ekf::dual_t(soc), temp)));
        if (v <= ocv) 
            return prev_soc + (v - prev_ocv) / (ocv - prev_ocv) * (soc - prev_soc);
        prev_soc = soc;
        prev_ocv = ocv;
    }
    return 1.0f; // above the curve: full
}

struct PackData
{
    io::adbms::VoltageBuffer            voltage_buffer{};
    io::adbms::TemperatureBuffer        temp_buffer{};
    app::pack::OpenWireCheckBuffer      cadc_owc_buffer{};
    app::pack::OpenWireCheckBuffer      sadc_owc_buffer{};
    app::pack::ThermOpenWireCheckBuffer therm_owc_buffer{};
};

app::pack::SocBuffer                     soc_buffer{};
uint32_t                                 last_voltage_ms = 0U;
float                                    charge_out_as   = 0.0f; // A*s out of one cell since last voltage reading
io::adbms::PackCells<std::optional<Ekf>> filters{};              // One SOC filter per cell, empty until seeded

constexpr float INVALID_SOC = -1.0f; // % sent on CAN for a cell with no valid SOC

// Writes each cell's SOC straight into the five CellSocs CAN messages (2 segments per message)
const app::pack::CellBroadcaster<float, 2> cell_soc_setters{ app::can_tx::BMS_CellSocs_Seg0_Seg1_getData(),
                                                             app::can_tx::BMS_CellSocs_Seg2_Seg3_getData(),
                                                             app::can_tx::BMS_CellSocs_Seg4_Seg5_getData(),
                                                             app::can_tx::BMS_CellSocs_Seg6_Seg7_getData(),
                                                             app::can_tx::BMS_CellSocs_Seg8_Seg9_getData() };


const app::pack::CellBroadcaster<float, 2> cell_soc_var_setters{ app::can_tx::BMS_CellSocVars_Seg0_Seg1_getData(),
                                                                 app::can_tx::BMS_CellSocVars_Seg2_Seg3_getData(),
                                                                 app::can_tx::BMS_CellSocVars_Seg4_Seg5_getData(),
                                                                 app::can_tx::BMS_CellSocVars_Seg6_Seg7_getData(),
                                                                 app::can_tx::BMS_CellSocVars_Seg8_Seg9_getData() };

} // namespace

namespace app::pack::soc
{

void init()
{
    for (auto &segment: filters) {
        for (auto &filter: segment) {
            filter.reset();
        }
    }
}

void update()
{
    PackData d{};
    {
        const io::semaphore::unique_semaphore lock{ buffer_lock };
        d.voltage_buffer   = voltage_buffer;
        d.temp_buffer      = temp_buffer;
        d.cadc_owc_buffer  = cadc_owc_buffer;
        d.sadc_owc_buffer  = sadc_owc_buffer;
        d.therm_owc_buffer = therm_owc_buffer;
    }

    // Coulomb count every 100 Hz tick: current (4P) × 0.01 s so the filter step uses the average current over the interval
    charge_out_as += ts::getCurrent() / CELLS_IN_PARALLEL * 0.01f;
    if (d.voltage_buffer.updated_ms == last_voltage_ms) return;

    const float dt  = static_cast<float>(d.voltage_buffer.updated_ms - last_voltage_ms) * 1e-3f;
    const float I   = charge_out_as / dt;

    last_voltage_ms = d.voltage_buffer.updated_ms;
    charge_out_as   = 0.0f;

    io::adbms::Reading max{ .value = std::numeric_limits<float>::lowest() };
    io::adbms::Reading min{ .value = std::numeric_limits<float>::max() };

    for (size_t seg = 0U; seg < io::adbms::NUM_SEGMENTS; ++seg)
    {
        for (size_t cell = 0U; cell < io::adbms::CELLS_PER_SEGMENT; ++cell)
        {
            const result<float> &v = d.voltage_buffer.voltages[seg][cell];
            const result<float> &t = d.temp_buffer.temperatures[seg][cell];
            const bool cell_owc_ok = d.cadc_owc_buffer.cells_owc_ok[seg][cell] && d.sadc_owc_buffer.cells_owc_ok[seg][cell];
            const bool therm_owc_ok  = d.therm_owc_buffer.therms_owc_ok[seg][cell];

            const bool voltage_valid = v.has_value() && cell_owc_ok;
            const bool temp_valid    = t.has_value() && therm_owc_ok;

            const float temp = temp_valid ? t.value() : DEFAULT_TEMP; // Use 23degC if temp reading invalid

            std::optional<Ekf> &filter = filters[seg][cell];
            if (!filter.has_value()) {
                if (!voltage_valid) {
                    soc_buffer.soc[seg][cell] = std::unexpected(ErrorCode::INVALID_READING);
                    continue;
                }
                filter.emplace(predict_step, Q, update_steps, Eigen::Matrix<float, NUM_STATES, 1>(socFromOcv(v.value(), temp), 0.0f), P0);
            }
            
            const Eigen::Matrix<float, NUM_INPUTS, 1> u (I, temp, dt); // Input matrix
            const Ekf::Measurements z { voltage_valid ? Ekf::Measurement<1>(v.value()) : Ekf::Measurement<1>::none()}; // If voltage reading invalid only predict
            
            const float SOC = filter->estimateState(u,z)(0);
            soc_buffer.soc[seg][cell] = SOC;

            if (SOC > max.value)
            {
                max = { SOC, static_cast<uint8_t>(seg), static_cast<uint8_t>(cell) };
            }
            if (SOC < min.value)
            {
                min = { SOC, static_cast<uint8_t>(seg), static_cast<uint8_t>(cell) };
            }
        }
    }

    if (max.value >= min.value)
    {
        soc_buffer.max = max;
        soc_buffer.min = min;
    }
    soc_buffer.updated_ms = d.voltage_buffer.updated_ms;
}

void broadcast()
{
    // SOC is a fraction (0-1) in the filter and % on CAN
    for (size_t seg = 0U; seg < io::adbms::NUM_SEGMENTS; ++seg)
    {
        for (size_t cell = 0U; cell < io::adbms::CELLS_PER_SEGMENT; ++cell)
        {
            const auto &cell_soc = soc_buffer.soc[seg][cell];
            cell_soc_setters[seg][cell] = cell_soc ? std::clamp(*cell_soc * 100.0f, 0.0f, 100.0f) : INVALID_SOC;

            // Variance is in SOC fraction^2 in the filter and %^2 on CAN
            std::optional<Ekf> &filter = filters[seg][cell];
            cell_soc_var_setters[seg][cell] =
                filter ? std::clamp(filter->getCovariance()(0, 0) * 1e4f, 0.0f, 25.0f) : INVALID_SOC;
        }
    }

    can_tx::BMS_MinCellSoc_set(std::clamp(soc_buffer.min.value * 100.0f, 0.0f, 100.0f));
    can_tx::BMS_MinCellSocSegment_set(soc_buffer.min.segment);
    can_tx::BMS_MinCellSocCell_set(soc_buffer.min.index);
    can_tx::BMS_MaxCellSoc_set(std::clamp(soc_buffer.max.value * 100.0f, 0.0f, 100.0f));
    can_tx::BMS_MaxCellSocSegment_set(soc_buffer.max.segment);
    can_tx::BMS_MaxCellSocCell_set(soc_buffer.max.index);
    can_tx::BMS_CellSocDelta_set(std::clamp((soc_buffer.max.value - soc_buffer.min.value) * 100.0f, 0.0f, 100.0f));

    // Pack SOC = lowest cell group: the pack is empty when its weakest group is
    can_tx::BMS_HvBatterySoc_set(static_cast<uint8_t>(std::clamp(soc_buffer.min.value * 100.0f, 0.0f, 100.0f)));
}

} // namespace app::pack::soc
