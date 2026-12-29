#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <random>
#include <tuple>

#include "Eigen/Dense"
#include "state_estimation/app_kalman_filter.hpp"

using app::state_estimation::ekf;
using app::state_estimation::kf;

namespace
{
constexpr float kTimeStep = 0.01f;

/*
Test model overview used across this file
----------------------------------------
1) Linear KF model (position/velocity):
   x = [position, velocity]^T, u = [acceleration], z = [measured velocity]

   Constant-acceleration discretization:
   position(k+1) = position(k) + velocity(k)*dt + 0.5*acc*dt^2
   velocity(k+1) = velocity(k) + acc*dt

   Which gives:
   F = [1 dt; 0 1], B = [0.5*dt^2; dt], H = [0 1]

2) Nonlinear EKF velocity model:
   state x = [vx, vy]^T
   input u = [ax, ay, yaw]^T

   vx(k+1) = vx + dt*(ax + vy*yaw)
   vy(k+1) = vy + dt*(ay + vx*yaw)

   measurement model is direct state observation for this test fixture:
   z = [vx, vy]^T
*/

using KfVelocity = kf<float, 2, 1, 1>;
using KfN2       = Eigen::Matrix<float, 2, 2>;
using KfV2       = Eigen::Matrix<float, 2, 1>;
using KfU1       = Eigen::Matrix<float, 1, 1>;
using KfM1       = Eigen::Matrix<float, 1, 1>;
using KfH        = Eigen::Matrix<float, 1, 2>;

using EkfVelocity = ekf<float, 2, 3, 2>;
using EkfN2       = Eigen::Matrix<float, 2, 2>;
using EkfV2       = Eigen::Matrix<float, 2, 1>;
using EkfU3       = EkfVelocity::U_1;
using EkfStateInp = EkfVelocity::state_inp_mtx;
using EkfState    = EkfVelocity::state_mtx;
using EkfDual     = EkfVelocity::dual_t;

EkfDual velocity_state_x(const EkfStateInp &x)
{
    const EkfDual &vx  = x(0);
    const EkfDual &vy  = x(1);
    const EkfDual &ax  = x(2);
    const EkfDual &yaw = x(4);
    return vx + kTimeStep * (ax + vy * yaw);
}

EkfDual velocity_state_y(const EkfStateInp &x)
{
    const EkfDual &vx  = x(0);
    const EkfDual &vy  = x(1);
    const EkfDual &ay  = x(3);
    const EkfDual &yaw = x(4);
    return vy + kTimeStep * (ay + vx * yaw);
}

EkfDual velocity_meas_x(const EkfState &x)
{
    return x(0);
}

EkfDual velocity_meas_y(const EkfState &x)
{
    return x(1);
}

auto velocity_model_step(const EkfV2 &x, const EkfU3 &u) -> EkfV2
{
    EkfV2 next;
    next(0) = x(0) + kTimeStep * (u(0) + x(1) * u(2));
    next(1) = x(1) + kTimeStep * (u(1) + x(0) * u(2));
    return next;
}

auto velocity_model_F(const EkfU3 &u) -> EkfN2
{
    EkfN2 F;
    F << 1.0f, kTimeStep * u(2), kTimeStep * u(2), 1.0f;
    return F;
}

auto create_velocity_state_functions() -> EkfVelocity::PredictStep
{
    return { {
        velocity_state_x,
        velocity_state_y,
    } };
}

auto create_velocity_update_steps(const EkfVelocity::UpdateStep<2>::MeasNoiseFunction R) -> EkfVelocity::UpdateSteps
{
    return std::make_tuple(EkfVelocity::UpdateStep<2>{ .h = { { velocity_meas_x, velocity_meas_y } }, .R = R });
}
} // namespace

/**
 * SCENARIO: One linear KF step with analytically known reference solution.
 *
 * What this test is checking:
 * - The class implementation matches textbook KF math for one step.
 *
 * Reference equations used in this test:
 * - x_pred = F*x0 + B*u
 * - P_pred = F*P0*F^T + Q
 * - K = P_pred*H^T*(H*P_pred*H^T + R)^-1
 * - x_post = x_pred + K*(z - H*x_pred)
 * - P_post = (I - K*H)*P_pred
 *
 * We run those equations manually and compare them to the class output.
 */
TEST(KalmanFilterTest, OneStepMatchesAnalyticalReference)
{
    // State transition matrix for constant-acceleration kinematics.
    KfN2 F;
    F << 1.0f, kTimeStep, 0.0f, 1.0f;

    // Input matrix mapping acceleration input into [position, velocity].
    KfV2 B;
    B << 0.5f * kTimeStep * kTimeStep, kTimeStep;

    KfN2 Q;
    Q << 1e-4f, 0.0f, 0.0f, 1e-3f;

    // Measurement matrix: only velocity is directly observed.
    KfH H;
    H << 0.0f, 1.0f;

    KfM1 R;
    R << 0.04f;

    KfV2 x0;
    x0 << 0.3f, 1.5f;

    KfN2 P0;
    P0 << 0.8f, 0.1f, 0.1f, 0.6f;

    KfVelocity filter(F, B, Q, H, R, x0, P0);

    KfU1 u;
    u << 2.0f;

    KfM1 z;
    z << 1.8f;

    // Manual reference predict/update equations.
    const KfV2                       x_pred     = F * x0 + B * u(0);
    const KfN2                       P_pred     = F * P0 * F.transpose() + Q;
    const KfM1                       S          = H * P_pred * H.transpose() + R;
    const Eigen::Matrix<float, 2, 1> K          = P_pred * H.transpose() * S.llt().solve(KfM1::Identity());
    const KfM1                       y          = z - H * x_pred;
    const KfV2                       x_expected = x_pred + K * y(0);
    const KfN2                       P_expected = (KfN2::Identity() - K * H) * P_pred;

    const KfV2 x_actual = filter.estimated_states(u, z);
    const KfN2 P_actual = filter.covariance();

    for (int i = 0; i < 2; ++i)
    {
        EXPECT_NEAR(x_expected(i), x_actual(i), 1e-6f);
    }

    for (int r = 0; r < 2; ++r)
    {
        for (int c = 0; c < 2; ++c)
        {
            EXPECT_NEAR(P_expected(r, c), P_actual(r, c), 1e-6f);
        }
    }
}

/**
 * SCENARIO: Makeshift SIL loop for linear KF stability.
 *
 * What this test is checking:
 * - The filter stays numerically stable over many steps.
 * - The covariance remains finite and close to symmetric.
 * - The velocity estimate tracks the simulated plant with bounded RMSE.
 *
 * Setup notes:
 * - 1200 time steps at dt = 0.01 s
 * - sinusoidally varying acceleration input
 * - Gaussian measurement noise on velocity channel
 */
TEST(KalmanFilterTest, SilLoopRemainsStableAndTracksVelocity)
{
    KfN2 F;
    F << 1.0f, kTimeStep, 0.0f, 1.0f;

    KfV2 B;
    B << 0.5f * kTimeStep * kTimeStep, kTimeStep;

    KfN2 Q;
    Q << 5e-4f, 0.0f, 0.0f, 2e-3f;

    KfH H;
    H << 0.0f, 1.0f;

    KfM1 R;
    R << 0.06f;

    KfV2 x0;
    x0 << 0.0f, 0.0f;

    KfN2 P0;
    P0 << 1.0f, 0.0f, 0.0f, 1.0f;

    KfVelocity filter(F, B, Q, H, R, x0, P0);

    std::mt19937                    rng(7);
    std::normal_distribution<float> meas_noise(0.0f, 0.08f);

    KfV2  x_true     = x0;
    float rmse_acc   = 0.0f;
    int   rmse_count = 0;

    constexpr int kSteps = 1200;
    for (int step = 0; step < kSteps; ++step)
    {
        const float t = static_cast<float>(step) * kTimeStep;

        KfU1 u;
        u << 1.5f + 0.2f * std::sin(0.15f * t);

        x_true = F * x_true + B * u(0);

        KfM1 z;
        z << x_true(1) + meas_noise(rng);

        const KfV2 x_est = filter.estimated_states(u, z);
        const KfN2 P     = filter.covariance();

        EXPECT_TRUE(x_est.allFinite());
        EXPECT_TRUE(P.allFinite());
        EXPECT_NEAR(P(0, 1), P(1, 0), 1e-4f);
        EXPECT_GT(P(0, 0), -1e-6f);
        EXPECT_GT(P(1, 1), -1e-6f);

        if (step > 200)
        {
            const float err = x_est(1) - x_true(1);
            rmse_acc += err * err;
            ++rmse_count;
        }
    }

    const float velocity_rmse = std::sqrt(rmse_acc / static_cast<float>(rmse_count));
    EXPECT_LT(velocity_rmse, 0.2f);
}

#if !defined(NDEBUG)
/**
 * EDGE CASE: constructor should reject invalid covariance at startup.
 *
 * Here P0 = [[1,2],[2,1]] has one negative eigenvalue, so it is not PSD.
 * The constructor assertion is expected to fail fast with a clear message.
 */
TEST(KalmanFilterTest, ConstructorRejectsNonPsdP0)
{
    KfN2 F;
    F << 1.0f, kTimeStep, 0.0f, 1.0f;

    KfV2 B;
    B << 0.5f * kTimeStep * kTimeStep, kTimeStep;

    KfN2 Q;
    Q << 1e-4f, 0.0f, 0.0f, 1e-3f;

    KfH H;
    H << 0.0f, 1.0f;

    KfM1 R;
    R << 0.05f;

    KfV2 x0;
    x0 << 0.0f, 0.0f;

    KfN2 bad_P0;
    bad_P0 << 1.0f, 2.0f, 2.0f, 1.0f;

    EXPECT_DEATH(
        {
            KfVelocity invalid_filter(F, B, Q, H, R, x0, bad_P0);
            (void)invalid_filter;
        },
        "P0 must be positive semidefinite");
}
#endif

/**
 * SCENARIO: One EKF step vs hand-derived linearized reference.
 *
 * Nonlinear system model used in this test:
 * - state: x = [vx, vy]^T
 * - input: u = [ax, ay, yaw]^T
 *
 * The EKF state-transition vector function f(x, u) is:
 * - f0(x, u) = vx + dt * (ax + vy * yaw)
 * - f1(x, u) = vy + dt * (ay + vx * yaw)
 *
 * So, in vector form:
 * f(x, u) = [f0(x, u), f1(x, u)]^T
 *         = [vx + dt*(ax + vy*yaw), vy + dt*(ay + vx*yaw)]^T
 *
 * Measurement model in this fixture:
 * - h(x) = [vx, vy]^T
 *
 * What this test is checking:
 * - Jacobian/evaluation flow inside EKF produces the same posterior as a
 *   manually computed reference for the same nonlinear model.
 *
 * Reference flow:
 * - Compute x_pred via nonlinear f(x,u)
 * - Compute F = df/dx at current operating point
 * - Use KF-style linearized covariance/update equations with H = I
 * - Compare resulting x_post and P_post against class output
 */
TEST(ExtendedKalmanFilterTest, OneStepMatchesLinearizedReference)
{
    EkfV2 x0;
    x0 << 1.0f, 2.0f;

    EkfN2 P0;
    P0 << 1.0f, 0.2f, 0.2f, 1.5f;

    EkfN2 Q;
    Q << 2e-4f, 0.0f, 0.0f, 2e-4f;

    const auto  R_fn = []() -> EkfN2 { return (EkfN2() << 0.04f, 0.0f, 0.0f, 0.09f).finished(); };
    const EkfN2 R    = R_fn();

    EkfU3 u;
    u << 1.0f, 2.0f, 3.0f;

    EkfV2 z;
    z << 1.5f, 1.5f;

    const auto f            = create_velocity_state_functions();
    const auto update_steps = create_velocity_update_steps(R_fn);

    EkfVelocity filter(f, Q, update_steps, x0, P0);

    EkfVelocity::Measurements meas{ EkfVelocity::Measurement<2>{ z(0), z(1) } };

    // Manual nonlinear predict and analytic Jacobian linearization.
    const EkfV2 x_pred     = velocity_model_step(x0, u);
    const EkfN2 F          = velocity_model_F(u);
    const EkfN2 P_pred     = F * P0 * F.transpose() + Q;
    const EkfN2 S          = P_pred + R;
    const EkfN2 K          = P_pred * S.llt().solve(EkfN2::Identity());
    const EkfV2 y          = z - x_pred;
    const EkfV2 x_expected = x_pred + K * y;
    const EkfN2 P_expected = (EkfN2::Identity() - K) * P_pred;

    const EkfV2 x_actual = filter.estimated_states(u, meas);
    const EkfN2 P_actual = filter.covariance();

    for (int i = 0; i < 2; ++i)
    {
        EXPECT_NEAR(x_expected(i), x_actual(i), 1e-5f);
    }

    for (int r = 0; r < 2; ++r)
    {
        for (int c = 0; c < 2; ++c)
        {
            EXPECT_NEAR(P_expected(r, c), P_actual(r, c), 1e-5f);
        }
    }
}

/**
 * EDGE CASE: extremely low measurement noise (but still PD) in EKF.
 *
 * Why this matters:
 * - With very low R, the filter should strongly trust measurement updates.
 * - We still keep R > 0 so LLT assumptions remain valid.
 *
 * Expected behavior:
 * - posterior state moves very close to measurement
 * - posterior covariance shrinks significantly
 */
TEST(ExtendedKalmanFilterTest, VeryLowMeasurementNoiseSnapsTowardMeasurement)
{
    EkfV2 x0;
    x0 << 1.0f, 2.0f;

    EkfN2 P0;
    P0 << 0.9f, 0.0f, 0.0f, 0.7f;

    const EkfN2 Q = EkfN2::Zero();

    const auto R_fn = []() -> EkfN2 { return 1e-8f * EkfN2::Identity(); };

    EkfU3 u;
    u << 1.0f, 2.0f, 3.0f;

    EkfV2 z;
    z << 1.5f, 2.5f;

    const auto f            = create_velocity_state_functions();
    const auto update_steps = create_velocity_update_steps(R_fn);

    EkfVelocity filter(f, Q, update_steps, x0, P0);

    EkfVelocity::Measurements meas{ EkfVelocity::Measurement<2>{ z(0), z(1) } };

    const EkfV2 x_actual = filter.estimated_states(u, meas);
    const EkfN2 P_actual = filter.covariance();

    for (int i = 0; i < 2; ++i)
    {
        EXPECT_NEAR(z(i), x_actual(i), 2e-3f);
    }

    EXPECT_LT(P_actual(0, 0), 2e-4f);
    EXPECT_LT(P_actual(1, 1), 2e-4f);
}

/**
 * SCENARIO: Makeshift SIL loop for EKF stability on nonlinear dynamics.
 *
 * What this test is checking:
 * - EKF remains finite and stable during long-run nonlinear operation.
 * - covariance stays near symmetric and non-negative on the diagonal.
 * - state estimate tracks the simulated truth with bounded RMSE.
 *
 * Setup notes:
 * - 1500 steps at dt = 0.01 s
 * - time-varying ax/ay/yaw inputs
 * - Gaussian noise on both velocity measurements
 */
TEST(ExtendedKalmanFilterTest, SilLoopRemainsStableAndTracksState)
{
    EkfV2 x0;
    x0 << 0.0f, 0.0f;

    EkfN2 P0;
    P0 << 1.0f, 0.0f, 0.0f, 1.0f;

    EkfN2 Q;
    Q << 8e-4f, 0.0f, 0.0f, 8e-4f;

    const auto R_fn = []() -> EkfN2 { return 0.04f * EkfN2::Identity(); };

    const auto f            = create_velocity_state_functions();
    const auto update_steps = create_velocity_update_steps(R_fn);

    EkfVelocity filter(f, Q, update_steps, x0, P0);

    std::mt19937                    rng(21);
    std::normal_distribution<float> meas_noise(0.0f, 0.12f);

    EkfV2 x_true     = x0;
    float rmse_acc   = 0.0f;
    int   rmse_count = 0;

    constexpr int kSteps = 1500;
    for (int step = 0; step < kSteps; ++step)
    {
        const float t = static_cast<float>(step) * kTimeStep;

        EkfU3 u;
        u << 1.2f + 0.25f * std::sin(0.7f * t), 0.9f + 0.20f * std::cos(0.4f * t), 0.3f + 0.05f * std::sin(0.15f * t);

        x_true = velocity_model_step(x_true, u);

        EkfV2 z;
        z << x_true(0) + meas_noise(rng), x_true(1) + meas_noise(rng);

        EkfVelocity::Measurements meas{ EkfVelocity::Measurement<2>{ z(0), z(1) } };

        const EkfV2 x_est = filter.estimated_states(u, meas);
        const EkfN2 P     = filter.covariance();

        EXPECT_TRUE(x_est.allFinite());
        EXPECT_TRUE(P.allFinite());
        EXPECT_NEAR(P(0, 1), P(1, 0), 2e-3f);
        EXPECT_GT(P(0, 0), -1e-6f);
        EXPECT_GT(P(1, 1), -1e-6f);

        if (step > 300)
        {
            rmse_acc += (x_est - x_true).squaredNorm();
            ++rmse_count;
        }
    }

    const float rmse = std::sqrt(rmse_acc / static_cast<float>(2 * rmse_count));
    EXPECT_LT(rmse, 0.25f);
}

#if !defined(NDEBUG)
/**
 * EDGE CASE: EKF constructor should reject non-PD measurement covariance.
 *
 * For LLT-based update, R must be positive definite.
 * Passing R = 0 should fail fast in constructor assertions.
 */
TEST(ExtendedKalmanFilterTest, ConstructorRejectsNonPdR)
{
    EkfV2 x0;
    x0 << 0.0f, 0.0f;

    EkfN2 P0;
    P0 << 1.0f, 0.0f, 0.0f, 1.0f;

    const EkfN2 Q        = EkfN2::Zero();
    const auto  bad_R_fn = []() -> EkfN2 { return EkfN2::Zero(); };

    const auto f            = create_velocity_state_functions();
    const auto update_steps = create_velocity_update_steps(bad_R_fn);

    EXPECT_DEATH(
        {
            EkfVelocity invalid_filter(f, Q, update_steps, x0, P0);
            (void)invalid_filter;
        },
        "R must be positive definite");
}

TEST(ExtendedKalmanFilterTest, ConstructorRejectsNullR)
{
    EkfV2 x0;
    x0 << 0.0f, 0.0f;

    EkfN2 P0;
    P0 << 1.0f, 0.0f, 0.0f, 1.0f;

    const EkfN2 Q            = EkfN2::Zero();
    const auto  f            = create_velocity_state_functions();
    const auto  update_steps = create_velocity_update_steps(nullptr);

    EXPECT_DEATH(
        {
            EkfVelocity invalid_filter(f, Q, update_steps, x0, P0);
            (void)invalid_filter;
        },
        "step\\.R != nullptr");
}
#endif

/**
 * SCENARIO: One row of an update step is marked invalid, with the innovation gate disabled.
 *
 * What this test is checking:
 * - A row with valid = false has no effect on the state or covariance, even when the step has no innovation gate.
 *   (Regression: the mask used to be applied only inside the gate, so invalid rows were still fused.)
 *
 * Setup: zero inputs, so F = I and v_x / v_y stay uncorrelated. Row 0 (v_x) is valid, row 1 (v_y) is not, and the
 * v_y measurement is far from the state. v_y must then match a predict-only filter exactly.
 */
TEST(ExtendedKalmanFilterTest, InvalidRowIsIgnoredWithoutInnovationGate)
{
    EkfV2 x0;
    x0 << 1.0f, 2.0f;

    const EkfN2 P0   = EkfN2::Identity();
    const EkfN2 Q    = 0.01f * EkfN2::Identity();
    const auto  R_fn = []() -> EkfN2 { return 0.04f * EkfN2::Identity(); };
    const EkfU3 u    = EkfU3::Zero();

    const auto f            = create_velocity_state_functions();
    const auto update_steps = create_velocity_update_steps(R_fn); // innovation_gate_thres defaults to 0 (gate off)

    EkfVelocity masked(f, Q, update_steps, x0, P0);
    EkfVelocity predict_only(f, Q, update_steps, x0, P0);

    EkfVelocity::Measurement<2> z{ 0.0f, 50.0f }; // v_y row far from the state on purpose
    z.valid[1] = false;

    const EkfV2 x_masked = masked.estimated_states(u, EkfVelocity::Measurements{ z });
    const EkfV2 x_pred =
        predict_only.estimated_states(u, EkfVelocity::Measurements{ EkfVelocity::Measurement<2>::none() });

    EXPECT_FLOAT_EQ(x_masked(1), x_pred(1));                                     // v_y untouched
    EXPECT_FLOAT_EQ(masked.covariance()(1, 1), predict_only.covariance()(1, 1)); // and its variance too
    EXPECT_LT(x_masked(0), x_pred(0));                                           // v_x still pulled toward 0
}

/**
 * SCENARIO: The measurement noise function returns a different covariance after construction (gain-scheduled R).
 *
 * What this test is checking:
 * - The filter evaluates R() on every update step, giving the same state and covariance as a filter constructed with
 *   the new R directly.
 */
TEST(ExtendedKalmanFilterTest, GainScheduledMeasurementNoiseUsesUpdatedValue)
{
    EkfV2 x0;
    x0 << 1.0f, 2.0f;

    const EkfN2 P0 = EkfN2::Identity();
    const EkfN2 Q  = 0.01f * EkfN2::Identity();
    const EkfU3 u  = EkfU3::Zero();
    const auto  f  = create_velocity_state_functions();

    static EkfN2 scheduled_R    = 0.04f * EkfN2::Identity();
    const auto   scheduled_R_fn = []() -> EkfN2 { return scheduled_R; };
    const auto   fixed_new_R_fn = []() -> EkfN2 { return 5.0f * EkfN2::Identity(); };

    EkfVelocity scheduled(f, Q, create_velocity_update_steps(scheduled_R_fn), x0, P0);
    EkfVelocity constructed(f, Q, create_velocity_update_steps(fixed_new_R_fn), x0, P0);

    // Change the scheduled covariance after construction, before running the update step.
    scheduled_R = 5.0f * EkfN2::Identity();

    const EkfVelocity::Measurements z{ EkfVelocity::Measurement<2>{ 0.0f, 0.0f } };
    const EkfV2                     x_scheduled   = scheduled.estimated_states(u, z);
    const EkfV2                     x_constructed = constructed.estimated_states(u, z);

    EXPECT_TRUE(x_scheduled.isApprox(x_constructed));
    EXPECT_TRUE(scheduled.covariance().isApprox(constructed.covariance()));
}
