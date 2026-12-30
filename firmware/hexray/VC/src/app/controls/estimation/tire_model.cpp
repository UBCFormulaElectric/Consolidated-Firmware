#include "controls/estimation/tire_model.hpp"

#include "controls/params.hpp"
#include "dual.hpp"
#include "io_mathDual.hpp"
#include <cmath>

using namespace app::controls::params;
using namespace io::math;

namespace app::controls::estimation
{
// static namespace :)
namespace
{
    [[nodiscard, maybe_unused]] float safeTemplateDenominator(const float value)
    {
        if (std::fabs(value) >= SMALL_EPSILON)
        {
            return value;
        }

        return value < 0.0f ? -SMALL_EPSILON : SMALL_EPSILON;
    }
    [[nodiscard, maybe_unused]] DecimalDual<float> safeTemplateDenominator(const DecimalDual<float> &value)
    {
        const float primal = autodiff::val(value);
        if (std::fabs(primal) >= SMALL_EPSILON)
            return value;
        return primal < 0.0f ? -SMALL_EPSILON : SMALL_EPSILON;
    }
    [[nodiscard, maybe_unused]] constexpr float safeSignedDenominator(const float value)
    {
        if (std::fabs(value) >= SMALL_EPSILON)
            return value;
        return value < 0.0f ? -SMALL_EPSILON : SMALL_EPSILON;
    }
    [[nodiscard, maybe_unused]] constexpr float sign(const float value)
    {
        if (value > 0.0f)
            return 1.0f;
        if (value < 0.0f)
            return -1.0f;
        return 0.0f;
    }
    [[nodiscard, maybe_unused]] DecimalDual<float> sign(const DecimalDual<float> &value)
    {
        if (value > 0.0f)
            return 1.0f;
        if (value < 0.0f)
            return -1.0f;
        return 0.0f;
    }
    template <DecimalOrDual T> [[nodiscard]] T clampLessEqualOne(const T &value)
    {
        using std::abs;

        return T(0.5f) * (value + T(1.0f) - abs(value - T(1.0f)));
    }
} // namespace

template <DecimalOrDual T>
[[nodiscard]] T TireModel::computeCombinedFx_N(const float fz_N, const float alpha_rad, const T &kappa) const
{
    const T    pure_fx_0    = computePureFx_N<T>(fz_N, kappa);
    const auto coefficients = combinedFxMagicFormulaCoefficients<T>(fz_N, alpha_rad, kappa);

    // Combined-slip longitudinal force: F_x = G_xa * F_x0.
    return coefficients.g_xa * pure_fx_0;
}
template float TireModel::computeCombinedFx_N(float normal_load_N, float slip_angle_rad, const float &slip_ratio) const;
template DecimalDual<float> TireModel::computeCombinedFx_N<DecimalDual<float>>(
    float                     normal_load_N,
    float                     slip_angle_rad,
    const DecimalDual<float> &slip_ratio) const;

template <DecimalOrDual T>
[[nodiscard]] T TireModel::computeCombinedFy_N(const float fz_N, const float alpha_rad, const T &kappa) const
{
    const float pure_fy_0    = computePureFy_N(fz_N, alpha_rad);
    const auto  coefficients = combinedFyMagicFormulaCoefficients(fz_N, alpha_rad, kappa);

    // Combined-slip lateral force: F_y = G_yk * F_y0 + S_vyk.
    return coefficients.g_yk * T(pure_fy_0) + coefficients.s_vyk;
}
template float
    TireModel::computeCombinedFy_N<float>(float normal_load_N, float slip_angle_rad, const float &slip_ratio) const;
template DecimalDual<float> TireModel::computeCombinedFy_N<DecimalDual<float>>(
    float                     normal_load_N,
    float                     slip_angle_rad,
    const DecimalDual<float> &slip_ratio) const;

float TireModel::effectiveRollingRadius_m(const float fz_N, const float vx_mps) const
{
    // MF 6.2 with dpi = 0 and linear vertical stiffness, so the normalized deflection rho_d = Fz / Fz0.
    // Free-rolling Omega * R0 ~= v_x is used in the centrifugal growth term.
    const float speed_ratio        = vx_mps / rolling_radius_.LONGVL;
    const float r_omega            = R0 * (rolling_radius_.Q_RE0 + rolling_radius_.Q_V1 * speed_ratio * speed_ratio);
    const float nominal_deflection = FZ0 / rolling_radius_.VERTICAL_STIFFNESS;
    const float rho_d              = std::fmax(fz_N, 0.0f) / FZ0;
    const float load_term =
        rolling_radius_.DREFF * fast::atan(rolling_radius_.BREFF * rho_d) + rolling_radius_.FREFF * rho_d;
    return r_omega - nominal_deflection * load_term;
}

template <DecimalOrDual T> T TireModel::computeMy_Nm(const float fz_N, const float vx_mps, const T &fx_N) const
{
    const float     lambda_My      = scaling_factors_.LMY;
    const float     qsy1           = rolling_resistance_.QSY1;
    const float     qsy2           = rolling_resistance_.QSY2;
    const float     qsy3           = rolling_resistance_.QSY3;
    const float     qsy4           = rolling_resistance_.QSY4;
    const float     qsy5           = rolling_resistance_.QSY5;
    const float     qsy6           = rolling_resistance_.QSY6;
    const float     qsy7           = rolling_resistance_.QSY7;
    const float     qsy8           = rolling_resistance_.QSY8;
    const float     v_x            = vx_mps;
    const float     v_0            = rolling_radius_.LONGVL;
    constexpr float gamma_rad      = CAMBER_rad;
    constexpr float pressure_ratio = INFLATION_PRESSURE_PA / P0; // p / p0

    const float clamped_Fz_N        = std::fmax(fz_N, 0.0f);
    const float load_ratio          = (clamped_Fz_N / FZ0);
    const float speed_ratio         = (v_x / v_0);
    const float speed_ratio_squared = speed_ratio * speed_ratio;

    // every bracket term except the Fx because they have no κ dependence
    const float fx_independent_terms = qsy1 + qsy3 * std::fabs(speed_ratio) +
                                       qsy4 * (speed_ratio_squared * speed_ratio_squared) +
                                       (qsy5 + qsy6 * load_ratio) * (gamma_rad * gamma_rad);

    // Fx term as a T so its derivative is carried through w.r.t κ.
    // the bracket term is [ qsy1 + qsy2·Fx/Fz0 + qsy3·|Vx/V0| + qsy4·(Vx/V0)^4 + (qsy5 + qsy6·Fz/Fz0)·γ^2 ]
    const T bracket_term = T(fx_independent_terms) + T(qsy2 / FZ0) * fx_N;

    const float load_pressure_factor = std::pow(load_ratio, qsy7) * std::pow(pressure_ratio, qsy8);

    // quadratic func smoothing of My with function: direction = x(2 - |x|), which is very close to the simulink applied
    // smoothing smoothing is applied to get rid of the M_y jumping suddenly currently due to it being a constant 2.05
    // MF 6.2 has no direction term, and the QSY1 term keeps M_y nonzero as v_x → 0, so the sign is smoothed here
    // hence this quadratic smoothing between -1 and 1 just eases into the final value at low speeds
    const float fade_ratio = std::fmin(std::fmax(v_x / ROLLING_RESISTANCE_FADE_SPEED_mps, -1.0f), 1.0f);
    const float direction  = fade_ratio * (2.0f - std::fabs(fade_ratio));

    return T(-R0 * FZ0 * lambda_My * load_pressure_factor * direction) * bracket_term;
}
template float TireModel::computeMy_Nm<float>(float fz_N, float vx_mps, const float &fx_N) const;
template DecimalDual<float>
    TireModel::computeMy_Nm<DecimalDual<float>>(float fz_N, float vx_mps, const DecimalDual<float> &fx_N) const;

float TireModel::computeRadialDeflection_m(
    const float fz_N,
    const float wheel_omega_radps,
    const float fx_N,
    const float fy_N) const
{
    constexpr float gamma_rad             = CAMBER_rad;
    constexpr float dpi                   = (INFLATION_PRESSURE_PA - P0) / P0;
    const float     clamped_normal_load_N = std::fmax(fz_N, 0.0f);
    const float     cz_Npm                = rolling_radius_.VERTICAL_STIFFNESS;
    const float     cz_term               = cz_Npm * R0 / FZ0;
    // Guarded so a future fit with 4 * Q_FZ2 > (Cz * R0 / Fz0)^2 gives a finite deflection instead of NaN.
    const float q_fz1 = std::sqrt(std::fmax(cz_term * cz_term - 4.0f * vertical_.Q_FZ2, 0.0f));

    // linear first guess
    float rho_m = clamped_normal_load_N / cz_Npm;

    for (int i = 0; i < 2; i++)
    {
        const float fy_offset_N =
            fy_N - vertical_.Q_FYS1 - vertical_.Q_FYS2 * gamma_rad - vertical_.Q_FYS3 * (gamma_rad * gamma_rad);
        const float fy_term          = std::pow(rho_m / R0, vertical_.Q_FCY2) * vertical_.Q_FCY * fy_offset_N / FZ0;
        const float fx_term          = vertical_.Q_FCX * fx_N / FZ0;
        const float stiffness_factor = std::fmax(
            1 + vertical_.Q_V2 * std::fabs(wheel_omega_radps) * R0 / rolling_radius_.LONGVL - (fx_term * fx_term) -
                (fy_term * fy_term),
            0.1f);
        const float load_term = clamped_normal_load_N / (FZ0 * stiffness_factor * (1 + vertical_.PFZ1 * dpi));
        rho_m =
            R0 * 2 * load_term / (q_fz1 + std::sqrt(std::fmax(q_fz1 * q_fz1 + 4 * vertical_.Q_FZ2 * load_term, 0.0f)));
    }

    return rho_m;
}
// [[nodiscard]] float TireModel::slipRatioToWheelAngularVelocity(const float slip_ratio, const float
// wheel_vel_x_mps)
// {
//     const float wheel_surface_speed_mps = wheel_vel_x_mps * (1.0f + slip_ratio);
//     return wheel_surface_speed_mps / safeMagnitude(WHEEL_RADIUS_m);
// }
//
// [[nodiscard]] float TireModel::slipRatioToWheelAngularVelocity(
//     const float                           slip_ratio,
//     const VehicleState &vehicle_state) const
// {
//     const auto [x_mps, y_mps] =
//         wheelVelocities(vehicle_state.vx_mps, vehicle_state.vy_mps, vehicle_state.r_radps);
//     return slipRatioToWheelAngularVelocity(slip_ratio, x_mps);
// }
// [[nodiscard]] float TireModel::estimateSlipRatio(
//     const float wheel_vel_x_mps,
//     const float wheel_vel_y_mps,
//     const float slip_angle_rad,
//     const float wheel_angular_velocity_radps)
// {
//     const float wheel_surface_speed_mps   = wheel_angular_velocity_radps * WHEEL_RADIUS_m;
//     const float wheel_speed_magnitude_mps = std::hypot(wheel_vel_x_mps, wheel_vel_y_mps);
//     const float effective_wheel_speed_mps = wheel_speed_magnitude_mps * std::cos(slip_angle_rad);
//
//     return (wheel_surface_speed_mps - effective_wheel_speed_mps) / safeMagnitude(effective_wheel_speed_mps);
// }

//------------------------------------------ Pacejka MF 6.2 ----------------------------------//

template <DecimalOrDual T>
TireModel::PureFxMagicFormulaCoefficients<T>
    TireModel::pureFxMagicFormulaCoefficients(const float normal_load_N, const T &slip_ratio) const
{
    // Reduced MF 6.2 assumptions: gamma = 0, dpi = 0, and zeta_0..zeta_4 = 1.
    const float clamped_normal_load_N = std::fmax(normal_load_N, 0.0f);
    const float normalized_load_delta = normalizedLoadDelta(clamped_normal_load_N);
    const float s_hx                  = pureFx_Sh(normalized_load_delta);
    const T     kappa_x               = pureFx_Kappa(normalized_load_delta, slip_ratio);
    const float c_x                   = pureFx_C();
    const float d_x                   = pureFx_D(clamped_normal_load_N, normalized_load_delta);
    const T     e_x                   = pureFx_E(normalized_load_delta, kappa_x);
    const float k_x                   = pureFx_K(clamped_normal_load_N, normalized_load_delta);
    const float b_x                   = pureFx_B(k_x, c_x, d_x);
    const float s_vx                  = pureFx_Sv(clamped_normal_load_N, normalized_load_delta);

    return {
        .s_hx    = T(s_hx),
        .kappa_x = kappa_x,
        .b_x     = T(b_x),
        .c_x     = T(c_x),
        .d_x     = T(d_x),
        .e_x     = e_x,
        .s_vx    = T(s_vx),
    };
}

TireModel::PureFyMagicFormulaCoefficients
    TireModel::pureFyMagicFormulaCoefficients(const float fz, const float alpha) const
{
    // Reduced MF 6.2 assumptions: gamma = 0, dpi = 0, and the K_ygamma / S_Hyy / S_Vyy branch collapses to zero.
    const float clamped_normal_load_N = std::fmax(fz, 0.0f);
    const float normalized_load_delta = normalizedLoadDelta(clamped_normal_load_N);
    const float s_hy                  = pureFy_Sh(normalized_load_delta);
    const float alpha_y               = pureFy_Alpha(normalized_load_delta, alpha);
    const float c_y                   = pureFy_C();
    const float d_y                   = pureFy_D(clamped_normal_load_N, normalized_load_delta);
    const float e_y                   = pureFy_E(normalized_load_delta, alpha_y);
    const float k_y                   = pureFy_K(clamped_normal_load_N);
    const float b_y                   = pureFy_B(k_y, c_y, d_y);
    const float s_vy                  = pureFy_Sv(clamped_normal_load_N, normalized_load_delta);

    return {
        .s_hy    = s_hy,
        .alpha_y = alpha_y,
        .b_y     = b_y,
        .c_y     = c_y,
        .d_y     = d_y,
        .e_y     = e_y,
        .s_vy    = s_vy,
    };
}

template <DecimalOrDual T> T TireModel::computePureFx_N(const float fz, const T &kappa) const
{
    const auto coefficients = pureFxMagicFormulaCoefficients<T>(fz, kappa);
    const T    u            = coefficients.b_x * coefficients.kappa_x;
    const T    phi          = u - coefficients.e_x * (u - fast::atan(u));
    return coefficients.d_x * fast::sin(coefficients.c_x * fast::atan(phi)) + coefficients.s_vx;
}

float TireModel::computePureFy_N(const float fz_N, const float alpha) const
{
    const auto coefficients = pureFyMagicFormulaCoefficients(fz_N, alpha);

    // Pure-slip lateral force: F_y0.
    const float b_y_alpha_y = coefficients.b_y * coefficients.alpha_y;

    return coefficients.d_y *
               fast::sin(
                   coefficients.c_y *
                   fast::atan(b_y_alpha_y - coefficients.e_y * (b_y_alpha_y - fast::atan(b_y_alpha_y)))) +
           coefficients.s_vy;
}

constexpr float TireModel::combinedFx_SHxa() const
{
    // MF 6.2 combined-slip horizontal shift S_Hxalpha.
    return fit_comb_fx_.rHx1;
}

constexpr float TireModel::combinedFx_Alpha_s(const float alpha) const
{
    // The torque-vectoring stack provides slip angle with the opposite sign to the ISO-W/Pacejka convention.
    // Convert once at the tire-model boundary so the public API stays unchanged and Fy is not mirrored.
    return pacejkaSlipAngle(alpha) + combinedFx_SHxa();
}

constexpr float TireModel::combinedFx_Cxa() const
{
    // MF 6.2 combined-slip shape factor C_xalpha.
    return fit_comb_fx_.rCx1;
}

float TireModel::combinedFx_Exa(const float normalized_load_delta) const
{
    // MF 6.2 combined-slip curvature E_xalpha with the reduced gamma = 0 form and E <= 1 clamp.
    return std::fmin(fit_comb_fx_.rEx1 + fit_comb_fx_.rEx2 * normalized_load_delta, 1.0f);
}

template <DecimalOrDual T> T TireModel::combinedFx_Bxa(const T &kappa) const
{
    // MF 6.2 combined-slip stiffness B_xalpha with gamma = 0.
    return T(fit_comb_fx_.rBx1) * fast::cosatan(T(fit_comb_fx_.rBx2) * kappa) * T(scaling_factors_.LXAL);
}

template <DecimalOrDual T> T TireModel::combinedFx_Gxao(const CombinedFxMagicFormulaCoefficients<T> &coefficients) const
{
    // MF 6.2 reference combined-slip reduction G_xalpha0.
    const T u   = coefficients.b_xa * coefficients.s_hxa;
    const T phi = u - coefficients.e_xa * (u - fast::atan(u));
    return fast::cos(coefficients.c_xa * fast::atan(phi));
}

template <DecimalOrDual T> T TireModel::combinedFx_Gxa(const CombinedFxMagicFormulaCoefficients<T> &coefficients) const
{
    // MF 6.2 combined-slip reduction G_xalpha with G_xalpha0 protected by a signed epsilon denominator.
    const T u         = coefficients.b_xa * coefficients.alpha_s;
    const T phi       = u - coefficients.e_xa * (u - fast::atan(u));
    const T numerator = fast::cos(coefficients.c_xa * fast::atan(phi));

    return numerator / safeTemplateDenominator(coefficients.g_xao);
}

template <DecimalOrDual T>
TireModel::CombinedFxMagicFormulaCoefficients<T> TireModel::combinedFxMagicFormulaCoefficients(
    const float normal_load_N,
    const float slip_angle_rad,
    const T    &slip_ratio) const
{
    const float clamped_normal_load_N = std::fmax(normal_load_N, 0.0f);
    const float normalized_load_delta = normalizedLoadDelta(clamped_normal_load_N);

    CombinedFxMagicFormulaCoefficients<T> coefficients{
        .s_hxa   = T(combinedFx_SHxa()),
        .alpha_s = T(combinedFx_Alpha_s(slip_angle_rad)),
        .b_xa    = combinedFx_Bxa(slip_ratio),
        .c_xa    = T(combinedFx_Cxa()),
        .e_xa    = T(combinedFx_Exa(normalized_load_delta)),
        .g_xao   = T(0.0f),
        .g_xa    = T(0.0f),
    };

    coefficients.g_xao = combinedFx_Gxao(coefficients);
    coefficients.g_xa  = combinedFx_Gxa(coefficients);
    return coefficients;
}

float TireModel::combinedFy_SHyk(const float normalized_load_delta) const
{
    // MF 6.2 combined-slip horizontal shift S_Hykappa.
    return fit_comb_fy_.rHy1 + fit_comb_fy_.rHy2 * normalized_load_delta;
}

template <DecimalOrDual T> T TireModel::combinedFy_Kappa_s(const float normalized_load_delta, const T &slip_ratio) const
{
    // MF 6.2 shifted slip ratio kappa_s = kappa + S_Hykappa.
    return slip_ratio + T(combinedFy_SHyk(normalized_load_delta));
}

constexpr float TireModel::combinedFy_Cyk() const
{
    // MF 6.2 combined-slip shape factor C_ykappa.
    return fit_comb_fy_.rCy1;
}

float TireModel::combinedFy_Eyk(const float normalized_load_delta) const
{
    // MF 6.2 combined-slip curvature E_ykappa with the reduced gamma = 0 form and E <= 1 clamp.
    return std::fmin(fit_comb_fy_.rEy1 + fit_comb_fy_.rEy2 * normalized_load_delta, 1.0f);
}

float TireModel::combinedFy_Byk(const float slip_angle_rad) const
{
    // MF 6.2 combined-slip stiffness B_ykappa with gamma = 0.
    const float pacejka_alpha_rad = pacejkaSlipAngle(slip_angle_rad);

    return fit_comb_fy_.rBy1 * fast::cosatan(fit_comb_fy_.rBy2 * (pacejka_alpha_rad - fit_comb_fy_.rBy3)) *
           scaling_factors_.LYKA;
}

float TireModel::combinedFy_Dvyk(
    const float normal_load_N,
    const float normalized_load_delta,
    const float slip_angle_rad) const
{
    // MF 6.2 combined-slip lateral offset amplitude D_vyk with gamma = 0 and zeta_2 = 1.
    const float pacejka_alpha_rad = pacejkaSlipAngle(slip_angle_rad);

    return pureFy_mu(normalized_load_delta) * normal_load_N *
           (fit_comb_fy_.rVy1 + fit_comb_fy_.rVy2 * normalized_load_delta) *
           fast::cosatan(fit_comb_fy_.rVy4 * pacejka_alpha_rad);
}

template <DecimalOrDual T> T TireModel::combinedFy_Svyk(const T &d_vyk, const T &slip_ratio) const
{
    // MF 6.2 combined-slip lateral offset S_vykappa.
    return d_vyk * fast::sin(T(fit_comb_fy_.rVy5) * fast::atan(T(fit_comb_fy_.rVy6) * slip_ratio)) *
           T(scaling_factors_.LVYKA);
}

template <DecimalOrDual T> T TireModel::combinedFy_Gyko(const CombinedFyMagicFormulaCoefficients<T> &coefficients) const
{
    // MF 6.2 reference combined-slip reduction G_ykappa0.
    const T u   = coefficients.b_yk * coefficients.s_hyk;
    const T phi = u - coefficients.e_yk * (u - fast::atan(u));
    return fast::cos(coefficients.c_yk * fast::atan(phi));
}

template <DecimalOrDual T> T TireModel::combinedFy_Gyk(const CombinedFyMagicFormulaCoefficients<T> &coefficients) const
{
    // MF 6.2 combined-slip reduction G_ykappa with G_ykappa0 protected by a signed epsilon denominator.
    const T u         = coefficients.b_yk * coefficients.kappa_s;
    const T phi       = u - coefficients.e_yk * (u - fast::atan(u));
    const T numerator = fast::cos(coefficients.c_yk * fast::atan(phi));

    return numerator / safeTemplateDenominator(coefficients.g_yko);
}

template <DecimalOrDual T>
TireModel::CombinedFyMagicFormulaCoefficients<T> TireModel::combinedFyMagicFormulaCoefficients(
    const float normal_load_N,
    const float slip_angle_rad,
    const T    &slip_ratio) const
{
    const float clamped_normal_load_N = std::fmax(normal_load_N, 0.0f);
    const float normalized_load_delta = normalizedLoadDelta(clamped_normal_load_N);

    CombinedFyMagicFormulaCoefficients<T> coefficients{
        .s_hyk   = T(combinedFy_SHyk(normalized_load_delta)),
        .kappa_s = combinedFy_Kappa_s(normalized_load_delta, slip_ratio),
        .b_yk    = T(combinedFy_Byk(slip_angle_rad)),
        .c_yk    = T(combinedFy_Cyk()),
        .e_yk    = T(combinedFy_Eyk(normalized_load_delta)),
        .d_vyk   = T(combinedFy_Dvyk(clamped_normal_load_N, normalized_load_delta, slip_angle_rad)),
        .s_vyk   = T(0.0f),
        .g_yko   = T(0.0f),
        .g_yk    = T(0.0f),
    };

    coefficients.s_vyk = combinedFy_Svyk(coefficients.d_vyk, slip_ratio);
    coefficients.g_yko = combinedFy_Gyko(coefficients);
    coefficients.g_yk  = combinedFy_Gyk(coefficients);
    return coefficients;
}

//-------------------------------------------------------------------- MF 6.2 Pure Coefficients
//----------------------------------------------------------------------//

constexpr float TireModel::referenceNormalLoad_N() const
{
    return FZ0 * scaling_factors_.LFZ0;
}

constexpr float TireModel::pacejkaSlipAngle(const float slip_angle_rad)
{
    return -slip_angle_rad;
}

float TireModel::normalizedLoadDelta(const float normal_load_N) const
{
    const float reference_normal_load_N = referenceNormalLoad_N();
    return (normal_load_N - reference_normal_load_N) / safeSignedDenominator(reference_normal_load_N);
}

constexpr float TireModel::pureFx_Sh(const float normalized_load_delta) const
{
    // MF 6.2 pure-slip horizontal shift S_Hx.
    return (fit_pure_fx_.p_Hx1 + fit_pure_fx_.p_Hx2 * normalized_load_delta) * scaling_factors_.LHX;
}

template <DecimalOrDual T> T TireModel::pureFx_Kappa(const float normalized_load_delta, const T &slip_ratio) const
{
    // MF 6.2 shifted slip ratio kappa_x = kappa + S_Hx.
    return slip_ratio + T(pureFx_Sh(normalized_load_delta));
}

constexpr float TireModel::pureFx_C() const
{
    // MF 6.2 pure-slip shape factor C_x.
    return fit_pure_fx_.p_Cx1 * scaling_factors_.LCX;
}

constexpr float TireModel::pureFx_mu(const float normalized_load_delta) const
{
    // MF 6.2 pure-slip friction mu_x with gamma = 0 and dpi = 0, so p_Dx3 is inactive here.
    return (fit_pure_fx_.p_Dx1 + fit_pure_fx_.p_Dx2 * normalized_load_delta) * scaling_factors_.LMUX;
}

constexpr float TireModel::pureFx_D(const float normal_load_N, const float normalized_load_delta) const
{
    // MF 6.2 pure-slip peak factor D_x = mu_x * F_z.
    return pureFx_mu(normalized_load_delta) * normal_load_N;
}

template <DecimalOrDual T> T TireModel::pureFx_E(const float normalized_load_delta, const T &kappa_x) const
{
    // MF 6.2 pure-slip curvature E_x with the reduced gamma = 0, dpi = 0 form and E <= 1 clamp.
    const float normalized_load_delta_squared = normalized_load_delta * normalized_load_delta;
    const T     e_x                           = (T(fit_pure_fx_.p_Ex1 + fit_pure_fx_.p_Ex2 * normalized_load_delta +
                                                   fit_pure_fx_.p_Ex3 * normalized_load_delta_squared) *
                   (T(1.0f) - T(fit_pure_fx_.p_Ex4) * sign(kappa_x))) *
                  T(scaling_factors_.LEX);

    return clampLessEqualOne(e_x);
}

float TireModel::pureFx_K(const float normal_load_N, const float normalized_load_delta) const
{
    // MF 6.2 pure-slip longitudinal stiffness K_xkappa with dpi = 0.
    return normal_load_N * (fit_pure_fx_.p_Kx1 + fit_pure_fx_.p_Kx2 * normalized_load_delta) *
           std::exp(fit_pure_fx_.p_Kx3 * normalized_load_delta) * scaling_factors_.LKX;
}

float TireModel::pureFx_B(const float slip_stiffness, const float shape_factor, const float peak_factor)
{
    // MF 6.2 pure-slip stiffness factor B_x = K_xkappa / (C_x * D_x + epsilon_x).
    return slip_stiffness / safeSignedDenominator(shape_factor * peak_factor);
}

constexpr float TireModel::pureFx_Sv(const float normal_load_N, const float normalized_load_delta) const
{
    // MF 6.2 pure-slip vertical shift S_Vx. With dpi = 0, p_Vx pressure terms remain inactive.
    return normal_load_N * (fit_pure_fx_.p_Vx1 + fit_pure_fx_.p_Vx2 * normalized_load_delta) * scaling_factors_.LVX *
           scaling_factors_.LMUX;
}

constexpr float TireModel::pureFy_Sh(const float normalized_load_delta) const
{
    // MF 6.2 pure-slip horizontal shift S_Hy. With gamma = 0, S_Hyy collapses to zero so only S_Hy0 remains.
    return (fit_pure_fy_.p_Hy1 + fit_pure_fy_.p_Hy2 * normalized_load_delta) * scaling_factors_.LHY;
}

constexpr float TireModel::pureFy_Alpha(const float normalized_load_delta, const float slip_angle_rad) const
{
    // Convert the external slip-angle convention into Pacejka's ISO-W sign before evaluating Fy.
    return pacejkaSlipAngle(slip_angle_rad) + pureFy_Sh(normalized_load_delta);
}

constexpr float TireModel::pureFy_C() const
{
    // MF 6.2 pure-slip shape factor C_y.
    return fit_pure_fy_.p_Cy1 * scaling_factors_.LCY;
}

constexpr float TireModel::pureFy_mu(const float normalized_load_delta) const
{
    // MF 6.2 pure-slip friction mu_y with gamma = 0 and dpi = 0, so p_Dy3 is inactive here.
    return (fit_pure_fy_.p_Dy1 + fit_pure_fy_.p_Dy2 * normalized_load_delta) * scaling_factors_.LMUY;
}

constexpr float TireModel::pureFy_D(const float normal_load_N, const float normalized_load_delta) const
{
    // MF 6.2 pure-slip peak factor D_y = mu_y * F_z.
    return pureFy_mu(normalized_load_delta) * normal_load_N;
}

float TireModel::pureFy_E(const float normalized_load_delta, const float alpha_y) const
{
    // MF 6.2 pure-slip curvature E_y with gamma = 0 and E <= 1 clamp.
    const float e_y = (fit_pure_fy_.p_Ey1 + fit_pure_fy_.p_Ey2 * normalized_load_delta) *
                      (1.0f - fit_pure_fy_.p_Ey3 * sign(alpha_y)) * scaling_factors_.LEY;

    return std::fmin(e_y, 1.0f);
}

float TireModel::pureFy_K(const float normal_load_N) const
{
    // MF 6.2 pure-slip cornering stiffness K_yalpha. gamma- and pressure-only terms are inactive at gamma = 0, dpi = 0.
    const float reference_normal_load_N = referenceNormalLoad_N();
    const float denominator             = safeSignedDenominator(fit_pure_fy_.p_Ky2 * reference_normal_load_N);

    return fit_pure_fy_.p_Ky1 * reference_normal_load_N *
           fast::sin(fit_pure_fy_.p_Ky4 * fast::atan(normal_load_N / denominator)) * scaling_factors_.LKY;
}

float TireModel::pureFy_B(const float cornering_stiffness, const float shape_factor, const float peak_factor)
{
    // MF 6.2 pure-slip stiffness factor B_y = K_yalpha / (C_y * D_y + epsilon_y).
    return cornering_stiffness / safeSignedDenominator(shape_factor * peak_factor);
}

constexpr float TireModel::pureFy_Sv(const float normal_load_N, const float normalized_load_delta) const
{
    // MF 6.2 pure-slip vertical shift S_Vy. With gamma = 0, S_Vyy collapses to zero so only S_Vy0 remains.
    return normal_load_N * (fit_pure_fy_.p_Vy1 + fit_pure_fy_.p_Vy2 * normalized_load_delta) * scaling_factors_.LVY *
           scaling_factors_.LMUY;
}

[[nodiscard]] TireModel::PrecomputedCombinedSlipTerms
    TireModel::precomputeCombinedSlip(const float fz_N, const float alpha_rad, const bool right_side) const
{
    const float fit_alpha = std::clamp(right_side ? -alpha_rad : alpha_rad, -FIT_MAX_ALPHA_rad, FIT_MAX_ALPHA_rad);
    const float clamped_normal_load_N = std::fmax(fz_N, 0.0f);
    const float normalized_load_delta = normalizedLoadDelta(clamped_normal_load_N);

    const float c_x = pureFx_C();
    const float d_x = pureFx_D(clamped_normal_load_N, normalized_load_delta);
    const float k_x = pureFx_K(clamped_normal_load_N, normalized_load_delta);
    const float b_x = pureFx_B(k_x, c_x, d_x);

    const float e_x_scaled = (fit_pure_fx_.p_Ex1 + fit_pure_fx_.p_Ex2 * normalized_load_delta +
                              fit_pure_fx_.p_Ex3 * normalized_load_delta * normalized_load_delta) *
                             scaling_factors_.LEX;

    const float pure_fy_0 = computePureFy_N(fz_N, fit_alpha);
    const float s_hyk     = combinedFy_SHyk(normalized_load_delta);
    const float b_yk      = combinedFy_Byk(fit_alpha);
    const float c_yk      = combinedFy_Cyk();
    const float e_yk      = combinedFy_Eyk(normalized_load_delta);
    const float u_y0      = b_yk * s_hyk;
    const float phi_y0    = u_y0 - e_yk * (u_y0 - fast::atan(u_y0));
    const float g_yko     = fast::cos(c_yk * fast::atan(phi_y0));
    const float fy_scale  = pure_fy_0 / safeSignedDenominator(g_yko);

    const float d_vyk_scaled =
        combinedFy_Dvyk(clamped_normal_load_N, normalized_load_delta, fit_alpha) * scaling_factors_.LVYKA;

    return {
        // Pure Fx
        .s_hx       = pureFx_Sh(normalized_load_delta),
        .c_x        = c_x,
        .d_x        = d_x,
        .b_x        = b_x,
        .e_x_scaled = e_x_scaled,
        .e_x4       = fit_pure_fx_.p_Ex4,
        .s_vx       = pureFx_Sv(clamped_normal_load_N, normalized_load_delta),
        // Combined Fx
        .s_hxa     = combinedFx_SHxa(),
        .alpha_s   = combinedFx_Alpha_s(fit_alpha),
        .c_xa      = combinedFx_Cxa(),
        .e_xa      = combinedFx_Exa(normalized_load_delta),
        .rBx1_lxal = fit_comb_fx_.rBx1 * scaling_factors_.LXAL,
        .rBx2      = fit_comb_fx_.rBx2,
        // Combined Fy (right-side sign already applied to pure_fy_over_gyko and d_vyk_scaled)
        .pure_fy_over_gyko = right_side ? -fy_scale : fy_scale,
        .s_hyk             = s_hyk,
        .b_yk              = b_yk,
        .c_yk              = c_yk,
        .e_yk              = e_yk,
        .d_vyk_scaled      = right_side ? -d_vyk_scaled : d_vyk_scaled,
        .rVy5              = fit_comb_fy_.rVy5,
        .rVy6              = fit_comb_fy_.rVy6,
    };
}

template <DecimalOrDual T>
[[nodiscard]] Pair<T>
    TireModel::computeCombinedForcesPrecomputed_N(const PrecomputedCombinedSlipTerms &terms, const T &kappa)
{
    // Pure Fx
    const T kappa_x = kappa + T(terms.s_hx);
    const T e_x_raw = T(terms.e_x_scaled) * (T(1.0f) - T(terms.e_x4) * sign(kappa_x));
    const T e_x     = clampLessEqualOne(e_x_raw);
    const T u_x     = T(terms.b_x) * kappa_x;
    const T phi_x   = u_x - e_x * (u_x - fast::atan(u_x));
    const T pure_fx = T(terms.d_x) * fast::sin(T(terms.c_x) * fast::atan(phi_x)) + T(terms.s_vx);

    // Combined Fx
    const T b_xa   = T(terms.rBx1_lxal) * fast::cosatan(T(terms.rBx2) * kappa);
    const T u_x0   = b_xa * T(terms.s_hxa);
    const T phi_x0 = u_x0 - T(terms.e_xa) * (u_x0 - fast::atan(u_x0));
    const T g_xao  = fast::cos(T(terms.c_xa) * fast::atan(phi_x0));
    const T u_xa   = b_xa * T(terms.alpha_s);
    const T phi_xa = u_xa - T(terms.e_xa) * (u_xa - fast::atan(u_xa));
    const T g_xa   = fast::cos(T(terms.c_xa) * fast::atan(phi_xa)) / safeTemplateDenominator(g_xao);
    const T fx     = g_xa * pure_fx;

    // Combined Fy (right-side sign is already baked into terms)
    const T u_yk   = T(terms.b_yk) * (kappa + T(terms.s_hyk));
    const T phi_yk = u_yk - T(terms.e_yk) * (u_yk - fast::atan(u_yk));
    const T g_yk_n = fast::cos(T(terms.c_yk) * fast::atan(phi_yk));
    const T s_vyk  = T(terms.d_vyk_scaled) * fast::sin(T(terms.rVy5) * fast::atan(T(terms.rVy6) * kappa));
    const T fy     = T(terms.pure_fy_over_gyko) * g_yk_n + s_vyk;

    return { fx, fy };
}

template Pair<float>
    TireModel::computeCombinedForcesPrecomputed_N<float>(const PrecomputedCombinedSlipTerms &terms, const float &kappa);
template Pair<DecimalDual<float>> TireModel::computeCombinedForcesPrecomputed_N<DecimalDual<float>>(
    const PrecomputedCombinedSlipTerms &terms,
    const DecimalDual<float>           &kappa);

} // namespace app::controls::estimation
