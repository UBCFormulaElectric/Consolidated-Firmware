#pragma once
#include "controls/datatypes/decimal_dual.hpp"
#include "controls/datatypes/wheel_set.hpp"
#include "util_units.hpp"
#include <algorithm>

namespace app::controls::estimation
{

class TireModel
{
  public:
    struct PrecomputedCombinedSlipTerms;

    // note that these only exist for float and dual
    template <DecimalOrDual T> [[nodiscard]] T computeCombinedFx_N(float fz_N, float alpha_rad, const T &kappa) const;
    template <DecimalOrDual T> [[nodiscard]] T computeCombinedFy_N(float fz_N, float alpha_rad, const T &kappa) const;

    // used in the optimizer to significantly reduce latency. These terms can be recalculated up to 200 times with zero
    // change between each iteration, so this precomputation function precomputes the values in the tire model that will
    // not change between each iteration.
    [[nodiscard]] PrecomputedCombinedSlipTerms
        precomputeCombinedSlip(float fz_N, float alpha_rad, bool right_side = false) const;

    // Tire forces function that specifically uses the precomputed terms to give tire force at a much lower latency.
    // Note: Must call precomputeCombinedSlip() to obtain the precomputed terms. This should only be used if you are
    // calling the tire model many times in a single tick.
    template <DecimalOrDual T>
    [[nodiscard]] static Pair<T>
        computeCombinedForcesPrecomputed_N(const PrecomputedCombinedSlipTerms &terms, const T &kappa);

    /**
     * MF 6.2 effective rolling radius Re, i.e. the radius in the slip definition kappa = (omega * Re - v_x) / |v_x|
     * that the fit (and the Simulink tire block) use. Re is noticeably smaller than the unloaded radius (~2% here),
     * which is as large as a typical part-throttle slip target, so wheel speed setpoints must use it.
     * @param fz_N normal load
     * @param vx_mps wheel longitudinal speed, used for the centrifugal radius growth term
     */
    [[nodiscard]] float effectiveRollingRadius_m(float fz_N, float vx_mps) const;

    /**
     * MF 6.2 rolling resistance moment M_y about the wheel spin axis. Opposes the rolling direction and fades to zero
     * at standstill.
     * @param fz_N normal load
     * @param vx_mps wheel longitudinal speed
     * @param fx_N combined-slip longitudinal force, i.e. the computeCombinedFx_N result at the same operating point
     *
     * MF 6.2 : M_y = -R0 * Fz0 * λMy * [ qsy1
                        + qsy2 · Fx / Fz0
                        + qsy3 · |Vx / V0|
                        + qsy4 · (Vx / V0)⁴
                        + (qsy5 + qsy6 · Fz / Fz0) · γ² ]
                      · [ (Fz / Fz0)^qsy7 · (p / p0)^qsy8 ]

        where R0        : unloaded tire radius
              Fz0       : nominal tire load
              λMy       : M_y scaling factor (LMY)
              qsy1-qsy8 : rolling resistance coefficients
              Fx        : longitudinal force
              Fz        : normal load
              Vx        : longitudinal speed
              V0        : reference speed
              γ         : camber angle (0.0 for this tire model)
              p         : tire pressure
              p0        : nominal pressure
     */
    template <DecimalOrDual T> [[nodiscard]] T computeMy_Nm(float fz_N, float vx_mps, const T &fx_N) const;

    /**
     * MF 6.2 radial tire deflection rho, found by inverting the MF 6.2 vertical load model
     * Fz = F(Omega, Fx, Fy, rho) * (q_FZ1 * rho / R0 + q_FZ2 * (rho / R0)^2) * (1 + p_FZ1 * dpi) * Fz0.
     * q_FZ1 is derived from Cz so that the stiffness at nominal load equals VERTICAL_STIFFNESS.
     * @param fz_N normal load
     * @param wheel_omega_radps wheel angular speed (not motor speed so divide motor speed (motor_omega_radps) by
     * GEAR_RATIO)
     * @param fx_N longitudinal force
     * @param fy_N lateral force
     */
    [[nodiscard]] float computeRadialDeflection_m(float fz_N, float wheel_omega_radps, float fx_N, float fy_N) const;

    struct TireFitPureParamFy
    {
        float p_Cy1;
        float p_Dy1;
        float p_Dy2;
        float p_Dy3;
        float p_Ey1;
        float p_Ey2;
        float p_Ey3;
        float p_Ey4;
        float p_Ey5;
        float p_Ky1;
        float p_Ky2;
        float p_Ky3;
        float p_Ky4;
        float p_Ky5;
        float p_Ky6;
        float p_Ky7;
        float p_Hy1;
        float p_Hy2;
        float p_Vy1;
        float p_Vy2;
        float p_Vy3;
        float p_Vy4;
        float p_py1;
        float p_py2;
        float p_py3;
        float p_py4;
        float p_py5;
    };

    struct TireFitPureParamFx
    {
        float p_Cx1;
        float p_Dx1;
        float p_Dx2;
        float p_Dx3;
        float p_Ex1;
        float p_Ex2;
        float p_Ex3;
        float p_Ex4;
        float p_Kx1;
        float p_Kx2;
        float p_Kx3;
        float p_Hx1;
        float p_Hx2;
        float p_Vx1;
        float p_Vx2;
        float p_px1;
        float p_px2;
        float p_px3;
        float p_px4;
    };

    struct TireScalingFactors
    {
        float LFZ0;
        float LCX;
        float LMUX;
        float LEX;
        float LKX;
        float LHX;
        float LVX;
        float LXAL;
        float LCY;
        float LMUY;
        float LEY;
        float LKY;
        float LHY;
        float LVY;
        float LYKA;
        float LVYKA;
        float LMY;
    };

    struct TireFitCombParamFx
    {
        float rBx1;
        float rBx2;
        float rBx3;
        float rCx1;
        float rEx1;
        float rEx2;
        float rHx1;
    };

    struct TireFitCombParamFy
    {
        float rBy1;
        float rBy2;
        float rBy3;
        float rBy4;
        float rCy1;
        float rEy1;
        float rEy2;
        float rHy1;
        float rHy2;
        float rVy1;
        float rVy2;
        float rVy3;
        float rVy4;
        float rVy5;
        float rVy6;
    };

    struct TireVerticalParam
    {
        // Cz already in TireRollingRadiusParam
        float Q_V2;   // vertical stiffness
        float Q_FZ2;  // quadratic term in load vs deflection
        float Q_FCX;  // longitudinal force influence on vertical stiffness
        float Q_FCY;  // lateral force influence on vertical stiffness
        float Q_FCY2; // explicit load dependency for the lateral force influence on vertical stiffness
        float Q_FYS1; // constant camber and slip angle effect on vertical stiffness
        float Q_FYS2; // linear camber and slip angle effect on vertical stiffness
        float Q_FYS3; // quadratic camber and slip angle effect on vertical stiffness
        float PFZ1;   // pressure effect on vertical stiffness
    };

    struct TireRollingRadiusParam
    {
        float LONGVL;             // reference speed V0
        float VERTICAL_STIFFNESS; // Cz
        float Q_RE0;
        float Q_V1;
        float BREFF;
        float DREFF;
        float FREFF;
    };

    struct TireRollingResistanceParam
    {
        float QSY1; // torque resistance coefficient
        float QSY2; // torque resistance due to Fx coefficient
        float QSY3; // torque resistance due to speed
        float QSY4; // torque resistance due to speed^4
        float QSY5; // torque resistance due to square of camber
        float QSY6; // torque resistance due to square of camber and load
        float QSY7; // torque resistance due to load
        float QSY8; // torque resistance due to pressure
    };

    struct PrecomputedCombinedSlipTerms
    {
        // Pure Fx
        float s_hx;
        float c_x;
        float d_x;
        float b_x;
        float e_x_scaled;
        float e_x4;
        float s_vx;

        // Combined Fx
        float s_hxa;
        float alpha_s;
        float c_xa;
        float e_xa;
        float rBx1_lxal;
        float rBx2;

        // Combined Fy (right-side sign already applied to pure_fy_over_gyko and d_vyk_scaled)
        float pure_fy_over_gyko;
        float s_hyk;
        float b_yk;
        float c_yk;
        float e_yk;
        float d_vyk_scaled;
        float rVy5;
        float rVy6;
    };

    TireModel() = delete;

  protected:
    constexpr TireModel(
        const TireFitPureParamFx         &fit_pure_fx,
        const TireFitPureParamFy         &fit_pure_fy,
        const TireFitCombParamFx         &fit_comb_fx,
        const TireFitCombParamFy         &fit_comb_fy,
        const TireScalingFactors         &scaling_factors,
        const TireVerticalParam          &vertical_params,
        const TireRollingRadiusParam     &rolling_radius,
        const TireRollingResistanceParam &rolling_resistance)
      : fit_pure_fx_(fit_pure_fx),
        fit_pure_fy_(fit_pure_fy),
        fit_comb_fx_(fit_comb_fx),
        fit_comb_fy_(fit_comb_fy),
        scaling_factors_(scaling_factors),
        vertical_(vertical_params),
        rolling_radius_(rolling_radius),
        rolling_resistance_(rolling_resistance)
    {
    }

  private:
    template <DecimalOrDual T> struct PureFxMagicFormulaCoefficients
    {
        T s_hx    = T(0.0f);
        T kappa_x = T(0.0f);
        T b_x     = T(0.0f);
        T c_x     = T(0.0f);
        T d_x     = T(0.0f);
        T e_x     = T(0.0f);
        T s_vx    = T(0.0f);
    };

    template <DecimalOrDual T> struct CombinedFxMagicFormulaCoefficients
    {
        T s_hxa   = T(0.0f);
        T alpha_s = T(0.0f);
        T b_xa    = T(0.0f);
        T c_xa    = T(0.0f);
        T e_xa    = T(0.0f);
        T g_xao   = T(0.0f); // letter o, not zero
        T g_xa    = T(0.0f);
    };

    struct PureFyMagicFormulaCoefficients
    {
        float s_hy    = 0.0f;
        float alpha_y = 0.0f;
        float b_y     = 0.0f;
        float c_y     = 0.0f;
        float d_y     = 0.0f;
        float e_y     = 0.0f;
        float s_vy    = 0.0f;
    };

    template <DecimalOrDual T> struct CombinedFyMagicFormulaCoefficients
    {
        T s_hyk   = T(0.0f);
        T kappa_s = T(0.0f);
        T b_yk    = T(0.0f);
        T c_yk    = T(0.0f);
        T e_yk    = T(0.0f);
        T d_vyk   = T(0.0f);
        T s_vyk   = T(0.0f);
        T g_yko   = T(0.0f);
        T g_yk    = T(0.0f);
    };

    static constexpr float FZ0 = 890.0f;
    static constexpr float R0  = 0.230885999f;
    static constexpr float P0  = 82737.12f;
    // Operating point assumed by M_y and the vertical model (no camber or pressure sensing). Changing these turns on
    // the camber (QSY5/6, Q_FYS2/3) and pressure (QSY8, PFZ1) terms. Fx/Fy use the reduced gamma = 0, dpi = 0 fit
    // regardless.
    static constexpr float CAMBER_rad            = 0.0f;
    static constexpr float INFLATION_PRESSURE_PA = 82737.12f; // INFLPRES
    // M_y fades in quadratically and reaches its full value at this speed, so it does not step between
    // +-QSY1 * Fz0 * R0 as v_x crosses zero
    // this value was landed upon by checking the simulink data plot of M_y vs v_x and seeing where the curve flattened
    // out
    static constexpr float ROLLING_RESISTANCE_FADE_SPEED_mps = 0.11f;
    //-------------------------------------------------------------------- Class Helpers
    //----------------------------------------------------------------------//
    [[nodiscard]] float           normalizedLoadDelta(float normal_load_N) const;
    [[nodiscard]] constexpr float referenceNormalLoad_N() const;
    // Reduced MF 6.2 assumptions in this implementation:
    // gamma = 0, dpi = 0, zeta_0..zeta_4 = 1, and the scaling factors below come from the fixed Hoosier fit row.
    //-------------------------------------------------------------------- Pure Pacejka MF 6.2 Helpers
    //----------------------------------------------------------------------//
    [[nodiscard]] static constexpr float       pacejkaSlipAngle(float slip_angle_rad);
    [[nodiscard]] constexpr float              pureFx_Sh(float normalized_load_delta) const;
    template <DecimalOrDual T> [[nodiscard]] T pureFx_Kappa(float normalized_load_delta, const T &slip_ratio) const;
    [[nodiscard]] constexpr float              pureFx_C() const;
    [[nodiscard]] constexpr float              pureFx_mu(float normalized_load_delta) const;
    [[nodiscard]] constexpr float              pureFx_D(float normal_load_N, float normalized_load_delta) const;
    template <DecimalOrDual T> [[nodiscard]] T pureFx_E(float normalized_load_delta, const T &kappa_x) const;
    [[nodiscard]] float                        pureFx_K(float normal_load_N, float normalized_load_delta) const;
    [[nodiscard]] static float                 pureFx_B(float slip_stiffness, float shape_factor, float peak_factor);
    [[nodiscard]] constexpr float              pureFx_Sv(float normal_load_N, float normalized_load_delta) const;
    [[nodiscard]] constexpr float              pureFy_Sh(float normalized_load_delta) const;
    [[nodiscard]] constexpr float              pureFy_Alpha(float normalized_load_delta, float slip_angle_rad) const;
    [[nodiscard]] constexpr float              pureFy_C() const;
    [[nodiscard]] constexpr float              pureFy_mu(float normalized_load_delta) const;
    [[nodiscard]] constexpr float              pureFy_D(float normal_load_N, float normalized_load_delta) const;
    [[nodiscard]] float                        pureFy_E(float normalized_load_delta, float alpha_y) const;
    [[nodiscard]] float                        pureFy_K(float normal_load_N) const;
    [[nodiscard]] static float    pureFy_B(float cornering_stiffness, float shape_factor, float peak_factor);
    [[nodiscard]] constexpr float pureFy_Sv(float normal_load_N, float normalized_load_delta) const;
    template <DecimalOrDual T>
    [[nodiscard]] PureFxMagicFormulaCoefficients<T>
        pureFxMagicFormulaCoefficients(float normal_load_N, const T &slip_ratio) const;
    [[nodiscard]] PureFyMagicFormulaCoefficients pureFyMagicFormulaCoefficients(float fz, float alpha) const;
    //-------------------------------------------------------------------- Combined Pacejka MF 6.2 Helpers
    //----------------------------------------------------------------------//
    [[nodiscard]] constexpr float              combinedFx_SHxa() const;
    [[nodiscard]] constexpr float              combinedFx_Alpha_s(float alpha) const;
    [[nodiscard]] constexpr float              combinedFx_Cxa() const;
    [[nodiscard]] float                        combinedFx_Exa(float normalized_load_delta) const;
    template <DecimalOrDual T> [[nodiscard]] T combinedFx_Bxa(const T &kappa) const;
    template <DecimalOrDual T>
    [[nodiscard]] T combinedFx_Gxao(const CombinedFxMagicFormulaCoefficients<T> &coefficients) const;
    template <DecimalOrDual T>
    [[nodiscard]] T combinedFx_Gxa(const CombinedFxMagicFormulaCoefficients<T> &coefficients) const;
    template <DecimalOrDual T>
    [[nodiscard]] CombinedFxMagicFormulaCoefficients<T>
        combinedFxMagicFormulaCoefficients(float normal_load_N, float slip_angle_rad, const T &slip_ratio) const;
    [[nodiscard]] float combinedFy_SHyk(float normalized_load_delta) const;
    template <DecimalOrDual T>
    [[nodiscard]] T               combinedFy_Kappa_s(float normalized_load_delta, const T &slip_ratio) const;
    [[nodiscard]] constexpr float combinedFy_Cyk() const;
    [[nodiscard]] float           combinedFy_Eyk(float normalized_load_delta) const;
    [[nodiscard]] float           combinedFy_Byk(float slip_angle_rad) const;
    [[nodiscard]] float combinedFy_Dvyk(float normal_load_N, float normalized_load_delta, float slip_angle_rad) const;
    template <DecimalOrDual T> [[nodiscard]] T combinedFy_Svyk(const T &d_vyk, const T &slip_ratio) const;
    template <DecimalOrDual T>
    [[nodiscard]] T combinedFy_Gyko(const CombinedFyMagicFormulaCoefficients<T> &coefficients) const;
    template <DecimalOrDual T>
    [[nodiscard]] T combinedFy_Gyk(const CombinedFyMagicFormulaCoefficients<T> &coefficients) const;
    template <DecimalOrDual T>
    [[nodiscard]] CombinedFyMagicFormulaCoefficients<T>
        combinedFyMagicFormulaCoefficients(float normal_load_N, float slip_angle_rad, const T &slip_ratio) const;

    template <DecimalOrDual T> [[nodiscard]] T computePureFx_N(float fz, const T &kappa) const;
    [[nodiscard]] float                        computePureFy_N(float fz_N, float alpha) const;

    const TireFitPureParamFx         &fit_pure_fx_;
    const TireFitPureParamFy         &fit_pure_fy_;
    const TireFitCombParamFx         &fit_comb_fx_;
    const TireFitCombParamFy         &fit_comb_fy_;
    const TireScalingFactors         &scaling_factors_;
    const TireVerticalParam          &vertical_;
    const TireRollingRadiusParam     &rolling_radius_;
    const TireRollingResistanceParam &rolling_resistance_;
};

class HoosierTireModel : public TireModel
{
    /*
    Current model uses the 12_PSI fitted workbook row as a fixed-pressure operating assumption.
    If pressure becomes a runtime input later, add pressure interpolation or a refit against the raw tire data.
    */
    static constexpr TireFitPureParamFx HOOSIER_FIT_PURE_FX_12_PSI = {
        .p_Cx1 = 1.4779238369371919f,
        .p_Dx1 = 2.181045396988853f,
        .p_Dx2 = 0.07001659216024461f,
        .p_Dx3 = 4.097157624686553f,
        .p_Ex1 = 0.24999999999999986f,
        .p_Ex2 = -0.4935998299083556f,
        .p_Ex3 = 0.062308987383295614f,
        .p_Ex4 = 0.49999999999999994f,
        .p_Kx1 = 44.40869215364958f,
        .p_Kx2 = -0.11467697610242364f,
        .p_Kx3 = 0.005123300455879327f,
        .p_Hx1 = 0.00028611316090635194f,
        .p_Hx2 = -0.001728319335508632f,
        .p_Vx1 = 0.004999999999999999f,
        .p_Vx2 = 0.00477148979863604f,
        .p_px1 = 5.985592437722123e-20f,
        .p_px2 = -1.4999999999999998f,
        .p_px3 = -0.45857497477578263f,
        .p_px4 = -0.43069292241848617f,
    };

    static constexpr TireFitPureParamFy HOOSIER_FIT_PURE_FY_12_PSI = {
        .p_Cy1 = 1.1204027009158741f,
        .p_Dy1 = 2.5264849720779265f,
        .p_Dy2 = -0.32531957059268557f,
        .p_Dy3 = 8.961207772979192f,
        .p_Ey1 = -0.3535685826026044f,
        .p_Ey2 = 0.49999999999999994f,
        .p_Ey3 = 0.49999999999999994f,
        .p_Ey4 = -4.3346742910317335e-12f,
        .p_Ey5 = -9.999999999996396f,
        .p_Ky1 = -58.87561425961986f,
        .p_Ky2 = 2.6000000000000005f,
        .p_Ky3 = 0.8244703642222122f,
        .p_Ky4 = 1.7352802106825729f,
        .p_Ky5 = 0.24677855458172623f,
        .p_Ky6 = -4.063776528205966f,
        .p_Ky7 = -1.9999999999999838f,
        .p_Hy1 = 0.0018254580526529563f,
        .p_Hy2 = 0.000636192957410061f,
        .p_Vy1 = 0.049999999999999996f,
        .p_Vy2 = -0.0036551964003752914f,
        .p_Vy3 = 0.09833213814504116f,
        .p_Vy4 = 0.046585547800409376f,
        .p_py1 = 0.5693120879649871f,
        .p_py2 = 0.9999999999962573f,
        .p_py3 = -0.15182658503935315f,
        .p_py4 = -1.6963735361954737e-22f,
        .p_py5 = -0.9999999999931753f,
    };

    static constexpr TireFitCombParamFx HOOSIER_FIT_COMB_FX_12_PSI = {
        .rBx1 = 7.480599472060266f,
        .rBx2 = 10.358691627632123f,
        .rBx3 = 29.999999999999996f,
        .rCx1 = 1.399999999995603f,
        .rEx1 = -1.1134570691694545f,
        .rEx2 = -0.5558333477828554f,
        .rHx1 = -9.999999999999997e-07f,
    };

    static constexpr TireFitCombParamFy HOOSIER_FIT_COMB_FY_12_PSI = {
        .rBy1 = 20.05591682759158f,
        .rBy2 = 19.99972340129322f,
        .rBy3 = 9.403590493232056e-07f,
        .rBy4 = -10.995639456729068f,
        .rCy1 = 0.9048173729141128f,
        .rEy1 = -0.7096982445643287f,
        .rEy2 = 0.55848931432607f,
        .rHy1 = 9.999999999999997e-07f,
        .rHy2 = 9.999999999999784e-07f,
        .rVy1 = 0.0009999999999999998f,
        .rVy2 = 0.001999999999999954f,
        .rVy3 = 0.049999999999999996f,
        .rVy4 = -1.9999999999999998f,
        .rVy5 = 2.4544048158091005f,
        .rVy6 = 5.900331527230952f,
    };

    static constexpr TireScalingFactors HOOSIER_SCALING_FACTORS = {
        .LFZ0  = 1.0f,
        .LCX   = 1.0f,
        .LMUX  = 0.52f, // 80 % of 0.65, for cold or wet asphalt. Dry and warm: 0.65
        .LEX   = 1.0f,
        .LKX   = 1.0f,
        .LHX   = 1.0f,
        .LVX   = 1.0f,
        .LXAL  = 1.0f,
        .LCY   = 1.0f,
        .LMUY  = 0.52f, // same as LMUX
        .LEY   = 1.0f,
        .LKY   = 1.0f,
        .LHY   = 1.0f,
        .LVY   = 1.0f,
        .LYKA  = 1.0f,
        .LVYKA = 1.0f,
        .LMY   = 1.0f,
    };

    // from sim tire model
    static constexpr TireVerticalParam HOOSIER_VERTICAL_12_PSI = {
        .Q_V2   = 0.0f,
        .Q_FZ2  = 69.83969166212475f,
        .Q_FCX  = 0.0f,
        .Q_FCY  = 0.0f,
        .Q_FCY2 = 0.0f,
        .Q_FYS1 = 0.0f,
        .Q_FYS2 = 0.0f,
        .Q_FYS3 = 0.0f,
        .PFZ1   = 1.1022483001837622f,
    };

    // From the same fit as the rows above (sim/tires/full_norm.tir).
    static constexpr TireRollingRadiusParam HOOSIER_ROLLING_RADIUS_12_PSI = {
        .LONGVL             = 11.1f,
        .VERTICAL_STIFFNESS = 105669.01997824281f,
        .Q_RE0              = 0.98f,
        .Q_V1               = 0.0017791477520795367f,
        .BREFF              = 8.003051539111455f,
        .DREFF              = 0.1473049985743718f,
        .FREFF              = 0.1752313270320525f,
    };

    // controls_testing.slx tire block
    static constexpr TireRollingResistanceParam HOOSIER_ROLLING_RESISTANCE_12_PSI = {
        .QSY1 = 0.01f,
        .QSY2 = 0.0f,
        .QSY3 = 0.0f,
        .QSY4 = 0.0f,
        .QSY5 = 0.0f,
        .QSY6 = 0.0f,
        .QSY7 = 0.0f,
        .QSY8 = 0.0f,
    };

  public:
    constexpr HoosierTireModel()
      : TireModel(
            HOOSIER_FIT_PURE_FX_12_PSI,
            HOOSIER_FIT_PURE_FY_12_PSI,
            HOOSIER_FIT_COMB_FX_12_PSI,
            HOOSIER_FIT_COMB_FY_12_PSI,
            HOOSIER_SCALING_FACTORS,
            HOOSIER_VERTICAL_12_PSI,
            HOOSIER_ROLLING_RADIUS_12_PSI,
            HOOSIER_ROLLING_RESISTANCE_12_PSI)
    {
    }
};

inline constexpr HoosierTireModel tire_model{};

[[nodiscard]] inline wheel_set<TireModel::PrecomputedCombinedSlipTerms>
    precomputeCombinedSlipTerms(const wheel_set<float> &fz_N, const wheel_set<float> &alpha_rad)
{
    return {
        .fl = tire_model.precomputeCombinedSlip(fz_N.fl, alpha_rad.fl, false),
        .fr = tire_model.precomputeCombinedSlip(fz_N.fr, alpha_rad.fr, true),
        .rl = tire_model.precomputeCombinedSlip(fz_N.rl, alpha_rad.rl, false),
        .rr = tire_model.precomputeCombinedSlip(fz_N.rr, alpha_rad.rr, true),
    };
}

// The combined-slip Fx fit (rCx1 sits on its fit bound at 1.4) flips sign beyond |alpha| ~ 0.22 rad, which is
// outside the measured data. Saturate the slip angle fed to the fit at the edge of its valid region.
inline constexpr float FIT_MAX_ALPHA_rad = 0.2f;

template <DecimalOrDual T>
[[nodiscard]] wheel_set<Pair<T>> precomputedTireForces_N(
    const wheel_set<TireModel::PrecomputedCombinedSlipTerms> &combined_slip_terms,
    const wheel_set<T>                                       &kappa)
{
    return {
        .fl = tire_model.computeCombinedForcesPrecomputed_N(combined_slip_terms.fl, kappa.fl),
        .fr = tire_model.computeCombinedForcesPrecomputed_N(combined_slip_terms.fr, kappa.fr),
        .rl = tire_model.computeCombinedForcesPrecomputed_N(combined_slip_terms.rl, kappa.rl),
        .rr = tire_model.computeCombinedForcesPrecomputed_N(combined_slip_terms.rr, kappa.rr),
    };
}

/**
 * Combined-slip tire forces at all four wheels, from the tire fit. The fit describes one physical tire, and the
 * right-side tires are its mirror image. Using the fit unmirrored on both sides puts its ply-steer/conicity offsets
 * (Fy ~ -20 N at alpha = 0) in the same direction on all four tires, which predicts a yaw moment the car does not have.
 * So for the fr and rr tires the slip angle is mirrored into the fit and Fy is mirrored back. The slip angle fed to
 * the fit is saturated to FIT_MAX_ALPHA_rad.
 * @param fz_N per-wheel normal loads in N
 * @param alpha_rad per-wheel slip angles in the body's ISO frame
 * @param kappa per-wheel slip ratios (plain or dual numbers)
 * @return per-wheel {Fx, Fy} in N, Fy in the body's ISO frame (y left)
 */
template <DecimalOrDual T>
[[nodiscard]] wheel_set<Pair<T>>
    tireForces_N(const wheel_set<float> &fz_N, const wheel_set<float> &alpha_rad, const wheel_set<T> &kappa)
{
    const auto forces = [](const float fz, const float alpha, const T &k, const bool right_side) -> Pair<T>
    {
        const float fit_alpha = std::clamp(right_side ? -alpha : alpha, -FIT_MAX_ALPHA_rad, FIT_MAX_ALPHA_rad);
        const T     fy        = tire_model.computeCombinedFy_N<T>(fz, fit_alpha, k);
        return { tire_model.computeCombinedFx_N<T>(fz, fit_alpha, k), right_side ? T(-fy) : fy };
    };
    return {
        .fl = forces(fz_N.fl, alpha_rad.fl, kappa.fl, false),
        .fr = forces(fz_N.fr, alpha_rad.fr, kappa.fr, true),
        .rl = forces(fz_N.rl, alpha_rad.rl, kappa.rl, false),
        .rr = forces(fz_N.rr, alpha_rad.rr, kappa.rr, true),
    };
}

[[nodiscard]] inline wheel_set<float>
    tireMy_Nm(const wheel_set<float> &fx_N, const wheel_set<float> &fz_N, const wheel_set<float> &vx_wheel_mps)
{
    const auto M_y = [](const float fx, const float fz, const float vx_mps)
    { return app::controls::estimation::tire_model.computeMy_Nm<float>(fz, vx_mps, fx); };

    return {
        .fl = M_y(fx_N.fl, fz_N.fl, vx_wheel_mps.fl),
        .fr = M_y(fx_N.fr, fz_N.fr, vx_wheel_mps.fr),
        .rl = M_y(fx_N.rl, fz_N.rl, vx_wheel_mps.rl),
        .rr = M_y(fx_N.rr, fz_N.rr, vx_wheel_mps.rr),
    };
}

/**
 * Estimates each tire's radial deflection for the tire force feedback's loaded radius
 * @param fz_N per-wheel normal loads
 * @param motor_omega_radps measured motor speeds in rad/s
 * @param tire_forces_N per-wheel {Fx, Fy} from tireForces_N (Fy in the body's ISO frame)
 * @return per-wheel radial deflection in m
 */
inline wheel_set<float> radialDeflectionEstimate(
    const wheel_set<float>       &fz_N,
    const wheel_set<float>       &motor_omega_radps,
    const wheel_set<Pair<float>> &tire_forces_N)
{
    // motor_omega_radps is motor speed; the vertical model's speed term needs wheel speed. The vertical model's Fy
    // offset (Q_FYS1) is in the tire's own frame, so Fy is mirrored back for the right-side tires.
    const auto deflection_m = [](const float fz, const float motor_omega, const Pair<float> &f, const bool right_side)
    {
        return app::controls::estimation::tire_model.computeRadialDeflection_m(
            fz, motor_omega / static_cast<float>(GEAR_RATIO), f.x, right_side ? -f.y : f.y);
    };
    return {
        .fl = deflection_m(fz_N.fl, motor_omega_radps.fl, tire_forces_N.fl, false),
        .fr = deflection_m(fz_N.fr, motor_omega_radps.fr, tire_forces_N.fr, true),
        .rl = deflection_m(fz_N.rl, motor_omega_radps.rl, tire_forces_N.rl, false),
        .rr = deflection_m(fz_N.rr, motor_omega_radps.rr, tire_forces_N.rr, true),
    };
}

} // namespace app::controls::estimation
