#include "controls/allocation/optimizer.hpp"

#include <cmath>
#include <limits>
#include <utility>

#include <Eigen/Dense>
#include <dual.hpp>
#include <gradient.hpp>

#include "controls/params.hpp"
#include "controls/estimation/tire_model.hpp"
#include "controls/controls_debug.h"

using namespace app::controls;
using namespace app::controls::params;

namespace app::controls::allocation
{
namespace
{
    struct OptimizerWeights
    {
        const float sqrt_w_fx;
        const float sqrt_w_mz;
        const float sqrt_w_r;

        OptimizerWeights(const float w_fx, const float w_mz, const float w_r)
          : sqrt_w_fx(std::sqrt(w_fx)), sqrt_w_mz(std::sqrt(w_mz)), sqrt_w_r(std::sqrt(w_r))
        {
        }
    };

    // W_R 480 (was 240): robustness to tire model fit errors and to a wet track. With friction lower than the model,
    // the slip targets go past the real tire's peak slip; the slip penalty keeps them lower. driver_sim autocross, road
    // friction 0.60, noise and random tire errors, 12 laps, 240 -> 480: drive slip past the peak 7.2 -> 4.7 % of the
    // lap, torque chatter -15 %, lap time +0.01 s (dry +0.14 s). 960 gives little more and asks for less torque in
    // corners.
    const OptimizerWeights TRACK_WEIGHTS{ 2.5f, 40.0f, 480.0f };
    const OptimizerWeights VANILLA_WEIGHTS{ 2.5f, 0.0f, 100.0f };
    const OptimizerWeights ACCELERATION_WEIGHTS{ 2.5f, 0.5f, 10.0f };

    const OptimizerWeights &getOptimizerWeights(const can_utils::DriveMode drive_mode)
    {
        switch (drive_mode)
        {
            case can_utils::DriveMode::TRACK:
                return TRACK_WEIGHTS;
            case can_utils::DriveMode::ACCELERATION:
                return ACCELERATION_WEIGHTS;
            case can_utils::DriveMode::VANILLA:
            case can_utils::DriveMode::COUNT:
            default:
                return VANILLA_WEIGHTS;
        }
    }

    // Penalizes the change of each slip target from the previous cycle (same in every drive mode). When the request is
    // saturated, the cost has more than one minimum, and without this term the solution can jump between them from one
    // cycle to the next.
    constexpr float W_DK = 1000.0f;

    constexpr int MAX_ITER = 20;
    // Static bound on each wheel's slip target. The tire's Fx peak moves with slip angle (~0.09 at alpha = 0,
    // ~0.24 at alpha = 0.1), so this is a compromise: too low caps cornering force, too high lets straight-line
    // targets go past the peak (unstable wheel-speed loop, second cost basin, cycle-to-cycle jumps).
    constexpr float KAPPA_LIMIT       = 0.3f;
    constexpr float NORMAL_MATRIX_EPS = 1e-6f; // Levenberg-Marquardt damping floor
    constexpr float STEP_TOLERANCE    = 1e-5f;
    constexpr float COST_TOLERANCE    = 1e-6f;

    constexpr float LM_LAMBDA_INIT = 1e-3f;
    // When the force request is infeasible (e.g. full throttle), the Gauss-Newton step overshoots the flat tire peak.
    // Damping must be able to grow far past ||J^float J|| (up to ~1e7 here) to reach a short gradient step; otherwise
    // every try in an iteration is rejected and the solve stops short of the peak.
    constexpr float LM_LAMBDA_UP   = 10.0f;
    constexpr float LM_LAMBDA_DOWN = 0.3f;
    constexpr int   LM_MAX_TRIES   = 10;

    using Vec10                        = Eigen::Matrix<float, 10, 1>;
    template <typename T> using Vec10T = Eigen::Matrix<T, 10, 1>;
    using Vec4                         = Eigen::Matrix<float, 4, 1>;
    template <typename T> using Vec4T  = Eigen::Matrix<T, 4, 1>;
    using Mat104                       = Eigen::Matrix<float, 10, 4>;
    using Mat44                        = Eigen::Matrix<float, 4, 4>;
    using DualVec10                    = Eigen::Matrix<DecimalDual<float>, 10, 1>;
    using DualVec4                     = Eigen::Matrix<DecimalDual<float>, 4, 1>;

    Vec4 previous_kappa = Vec4::Zero(); // slip-change reference for the next cycle
} // namespace

[[nodiscard]] wheel_set<float> optimize(
    const VehicleState   &state,
    const float           ax_setpoint_mps2,
    const float           mz_setpoint_Nm,
    const ControlsConfig &config)
{
    // Low-speed safeguard:
    // torque_vectoring.cpp computes a single force-availability blend from vehicle speed and passes it
    // into the allocator. Keeping that policy decision outside the optimizer makes the heuristic explicit
    // at the orchestration layer while the optimizer itself only consumes the already-decided scaling.

    // Below a very small blend threshold, there is no meaningful traction allocation problem to solve,
    // so return zero requested slip immediately.
    // if (low_speed_blend < 0.05f)
    // {
    //     return { .fl = 0.0f, .fr = 0.0f, .rl = 0.0f, .rr = 0.0f };
    // }

    const OptimizerWeights &weights   = getOptimizerWeights(config.drive_mode);
    const float             SQRT_W_FX = weights.sqrt_w_fx;
    const float             SQRT_W_MZ = weights.sqrt_w_mz;
    const float             SQRT_W_R  = weights.sqrt_w_r;
    static const float      SQRT_W_DK = std::sqrt(W_DK);

    // const wheel_set<float> blended_des_f_x{
    //     .fl = low_speed_blend * des_f_x.fl,
    //     .fr = low_speed_blend * des_f_x.fr,
    //     .rl = low_speed_blend * des_f_x.rl,
    //     .rr = low_speed_blend * des_f_x.rr,
    // };
    // const float blended_des_m_z = low_speed_blend * des_M_z;

    // Reference material used to shape this implementation:
    // - Video walkthrough: https://www.youtube.com/watch?v=C6DCtQjKkdY
    // - Wikipedia summary: https://en.wikipedia.org/wiki/Gauss%E2%80%93Newton_algorithm
    //
    // Residual vector for Gauss-Newton:
    //   r = [sqrt(W_FX) * (sum_i Fx_i - m * ax_setpoint) * 1e-3f,   (total Fx error, kN)
    //        sqrt(W_MZ) * (Mz - mz_setpoint) * 1e-3f,               (yaw moment error, kNm)
    //        sqrt(W_R) * kappa_fl, sqrt(W_R) * kappa_fr,           (slip regularization)
    //        sqrt(W_R) * kappa_rl, sqrt(W_R) * kappa_rr,
    //        sqrt(W_DK) * (kappa_i - previous_kappa_i) for each wheel]^T   (slip change from the previous cycle)
    //
    // Why this form:
    // - The allocator is naturally a least-squares problem: track desired wheel forces while also
    //   matching a desired yaw moment.
    // - Gauss-Newton is a good fit because it works directly on residuals and only needs the
    //   residual Jacobian J = dr/dkappa, which autodiff can compute for us cleanly.
    //
    // The solve uses the textbook normal equations:
    //   (J^T J) delta = -J^T r
    // where:
    //   r = residual vector evaluated at the current trial slip
    //   J = dr/dkappa evaluated at the current trial slip
    //
    // We keep all vectors/matrices fixed-size (4 decision variables, 10 residuals) so the optimizer
    // stays allocation-free and predictable on embedded targets.
    const wheel_set<float> fz_N      = state.estFz_N();
    const wheel_set<float> alpha_rad = state.alphas();
    alpha_rad.copyTo(tv_debug_data.veh_state.alpha_rad);
    fz_N.copyTo(tv_debug_data.veh_state.fz_N);

    const auto precompute_terms = estimation::precomputeCombinedSlipTerms(fz_N, alpha_rad);

    const auto residualVector = [&]<typename T>(const Vec4T<T> &kappa) -> Vec10T<T>
    {
        // Mirrored for the right-side tires inside tireForces_N. Unmirrored, the optimizer would "cancel" the fit's
        // offsets with a real left/right Fx split and the car would yaw in a straight line.
        const wheel_set<Pair<T>> predicted_forces_N = estimation::precomputedTireForces_N(
            precompute_terms, wheel_set<T>{ kappa(0), kappa(1), kappa(2), kappa(3) });

        const T sum_fx_kN = predicted_forces_N.fl.x * 1e-3f + predicted_forces_N.fr.x * 1e-3f +
                            predicted_forces_N.rl.x * 1e-3f + predicted_forces_N.rr.x * 1e-3f;
        const T predicted_mz_Nm = state.estMz_Nm(predicted_forces_N);

        return Vec10T<T>{
            SQRT_W_FX * (sum_fx_kN - CAR_MASS_AT_CG_kg * ax_setpoint_mps2 * 1e-3f),
            // Express both tracked quantities in kilo-units so W_FX and W_MZ have comparable meaning.
            SQRT_W_MZ * (predicted_mz_Nm * 1e-3f - mz_setpoint_Nm * 1e-3f),
            SQRT_W_R * kappa[0],
            SQRT_W_R * kappa[1],
            SQRT_W_R * kappa[2],
            SQRT_W_R * kappa[3],
            SQRT_W_DK * (kappa[0] - previous_kappa(0)),
            SQRT_W_DK * (kappa[1] - previous_kappa(1)),
            SQRT_W_DK * (kappa[2] - previous_kappa(2)),
            SQRT_W_DK * (kappa[3] - previous_kappa(3)),
        };
    };

    const auto costAt = [&](const Vec4 &kappa) -> float { return residualVector(kappa).squaredNorm(); };

    // Solved from zero slip in every cycle (cold start). The slip-change term (previous_kappa) keeps the solution close
    // to the previous one, so it does not jump to another basin.
    const auto solveFrom = [&](const Vec4 &start, uint32_t &iterations, uint32_t &attempts) -> std::pair<Vec4, float>
    {
        Vec4 current_kappa = start;
        for (int i = 0; i < 4; ++i)
            current_kappa(i) = std::clamp(current_kappa(i), -KAPPA_LIMIT, KAPPA_LIMIT);
        float    current_cost = costAt(current_kappa);
        Vec4     best_kappa   = current_kappa;
        float    best_cost    = current_cost;
        float    lambda       = LM_LAMBDA_INIT;
        uint32_t iter;
        for (iter = 0; iter < MAX_ITER; ++iter)
        {
            DualVec4 kappa_dual{
                DecimalDual<float>(current_kappa(0)),
                DecimalDual<float>(current_kappa(1)),
                DecimalDual<float>(current_kappa(2)),
                DecimalDual<float>(current_kappa(3)),
            };
            // evaluate and calculate jacobian at kappa_dual
            DualVec10 residual_at_kappa;
            Mat104    jacobian_residual_at_kappa;
            autodiff::jacobian(
                residualVector, autodiff::wrt(kappa_dual), autodiff::at(kappa_dual), residual_at_kappa,
                jacobian_residual_at_kappa);
            Vec10 residuals_at_kappa_primal;
            for (int i = 0; i < residuals_at_kappa_primal.size(); ++i)
                residuals_at_kappa_primal(i) = autodiff::val(residual_at_kappa(i));
            const Mat44 normal_matrix = jacobian_residual_at_kappa.transpose() * jacobian_residual_at_kappa;
            const Vec4  rhs           = -jacobian_residual_at_kappa.transpose() * residuals_at_kappa_primal;

            const float cost_before    = current_cost;
            bool        accepted_step  = false;
            Vec4        accepted_delta = Vec4::Zero();

            // Increase damping until the nonlinear cost decreases. Larger lambda moves the update away from the
            // poorly conditioned Gauss-Newton direction and toward a shorter gradient-descent step.
            for (int attempt = 0; attempt < LM_MAX_TRIES; ++attempt)
            {
                ++attempts;
                Mat44 augmented_normal_matrix = normal_matrix;
                augmented_normal_matrix.diagonal().array() += lambda;
                const Eigen::LDLT<Mat44> ldlt(augmented_normal_matrix);
                if (ldlt.info() != Eigen::Success)
                {
                    lambda *= LM_LAMBDA_UP;
                    continue;
                }

                const Vec4 delta = ldlt.solve(rhs);
                if (!delta.allFinite())
                {
                    lambda *= LM_LAMBDA_UP;
                    continue;
                }

                Vec4 trial_kappa = current_kappa + delta;
                for (int i = 0; i < 4; ++i)
                    trial_kappa(i) = std::clamp(trial_kappa(i), -KAPPA_LIMIT, KAPPA_LIMIT);

                const float trial_cost = costAt(trial_kappa);
                if (trial_cost < current_cost)
                {
                    accepted_delta = trial_kappa - current_kappa;
                    current_kappa  = trial_kappa;
                    current_cost   = trial_cost;
                    lambda         = std::max(lambda * LM_LAMBDA_DOWN, NORMAL_MATRIX_EPS);
                    accepted_step  = true;
                    break;
                }

                lambda *= LM_LAMBDA_UP;
            }

            if (current_cost < best_cost)
            {
                best_cost  = current_cost;
                best_kappa = current_kappa;
            }

            if (!accepted_step || accepted_delta.norm() < STEP_TOLERANCE ||
                (cost_before - current_cost) < COST_TOLERANCE)
                break;
        }
        iterations = iter;
        return { best_kappa, best_cost };
    };

    uint32_t   iterations = 0;
    uint32_t   attempts   = 0;
    const Vec4 best_kappa = solveFrom(Vec4::Zero(), iterations, attempts).first;

    // Residuals at the chosen slips, reported in the debug struct. Evaluated before previous_kappa is updated.
    const Vec10 residual_at_solution = residualVector(best_kappa);
    const float r_fx                 = residual_at_solution(0);
    const float r_mz                 = residual_at_solution(1);
    previous_kappa                   = best_kappa;
    tv_debug_data.optimizer          = {
                 .kappas         = { best_kappa(0), best_kappa(1), best_kappa(2), best_kappa(3) },
                 .r_fx           = r_fx,
                 .r_mz           = r_mz,
                 .fx_setpoint_N  = CAR_MASS_AT_CG_kg * ax_setpoint_mps2,
                 .mz_setpoint_Nm = mz_setpoint_Nm,
                 .fx_pred_N      = (r_fx / SQRT_W_FX + CAR_MASS_AT_CG_kg * ax_setpoint_mps2 * 1e-3f) * 1000,
                 .mz_pred_Nm     = (r_mz / SQRT_W_MZ + mz_setpoint_Nm * 1e-3f) * 1000,
                 .attempts       = static_cast<debug_type>(attempts),
    };

    return {
        .fl = best_kappa(0),
        .fr = best_kappa(1),
        .rl = best_kappa(2),
        .rr = best_kappa(3),
    };
}

void reset()
{
    previous_kappa.setZero();
}

} // namespace app::controls::allocation
