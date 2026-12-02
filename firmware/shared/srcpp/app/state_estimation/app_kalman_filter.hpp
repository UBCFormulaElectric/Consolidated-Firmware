#pragma once
#include <cassert>
#include <bitset>
#include <Eigen/Dense>
#include <concepts>
#include <dual.hpp>
#include <gradient.hpp>

#include "util_decimal_dual.hpp"
#include "util_utils.hpp"

namespace app::stateEstimation
{
namespace detail
{
    /*
     * PSD : Positive Semi-Definite; covariance is valid with eigenvalues >= 0.
     * SPD : Symmetric Positive Definite; stricter than PSD and required by LLT solve.
     * LDLT : Matrix factorization A = L D L^T for symmetric matrices; useful for PSD checks.
     * LLT : Cholesky factorization A = L L^T for SPD matrices; used for fast/stable solves.
     * Cholesky decomposition : Rewriting an SPD matrix into triangular factors to solve Ax=b efficiently without explicit inverse.
     */

    /**
     * @brief Return the symmetric projection of a square matrix.
     *
     * This is used before PSD/SPD checks to damp out tiny floating-point
     * asymmetries (A != A^T by epsilon) that should not fail covariance checks.
     */
    template <typename Mat> auto symmetrize(const Mat &matrix) -> Mat
    {
        return (matrix + matrix.transpose()) * static_cast<Mat::Scalar>(0.5);
    }

    /**
     * @brief Check whether a matrix is symmetric within tolerance.
     *
     * Covariance matrices (P, Q, R) must be symmetric. This check is applied
     * in constructors before the filter is used.
     */
    template <typename Mat>
    auto is_symmetric(const Mat &matrix, typename Mat::Scalar tol = static_cast<Mat::Scalar>(1e-6)) -> bool
    {
        return matrix.isApprox(matrix.transpose(), tol);
    }

    /**
     * @brief Check whether a matrix is positive semidefinite (PSD).
     *
     * PSD is required for state covariance and process covariance matrices.
     * The LDLT factorization is used and the D diagonal is checked against
     * a small negative tolerance to handle numerical round-off.
     */
    template <typename Mat>
    auto is_positive_semidefinite(const Mat &matrix, typename Mat::Scalar tol = static_cast<Mat::Scalar>(1e-8)) -> bool
    {
        const Mat        symmetric = symmetrize(matrix);
        Eigen::LDLT<Mat> ldlt(symmetric);

        if (ldlt.info() != Eigen::Success)
            return false;

        return (ldlt.vectorD().array() >= -tol).all();
    }

    /**
     * @brief Check whether a matrix is positive definite (PD).
     *
     * The EKF/KF update step solves with LLT, which assumes the innovation
     * covariance is SPD. Requiring R to be PD keeps this assumption valid.
     */
    template <typename Mat> auto is_positive_definite(const Mat &matrix) -> bool
    {
        const Mat       symmetric = symmetrize(matrix);
        Eigen::LLT<Mat> llt(symmetric);
        return llt.info() == Eigen::Success;
    }

    /**
     * @brief Validate covariance constraints and fail fast with clear assertions.
     *
     * Enforces:
     * - P0 symmetric and PSD
     * - Q symmetric and PSD
     * - R symmetric and PD (required by LLT solve in update step)
     */
    template <typename StateCov, typename MeasurementCov>
    void assert_covariance_constraints(const StateCov &P, const StateCov &Q, const MeasurementCov &R)
    {
#ifndef NDEBUG
        assert(is_symmetric(P) && "Kalman filter constructor: P0 must be symmetric.");
        assert(
            is_positive_semidefinite(P) &&
            "Kalman filter constructor: P0 must be positive semidefinite (all eigenvalues must be >= 0).");
        assert(is_symmetric(Q) && "Kalman filter constructor: Q must be symmetric.");
        assert(
            is_positive_semidefinite(Q) &&
            "Kalman filter constructor: Q must be positive semidefinite (all eigenvalues must be >= 0).");
        assert(is_symmetric(R) && "Kalman filter constructor: R must be symmetric.");
        assert(
            is_positive_definite(R) && "Kalman filter constructor: R must be positive definite because update() uses "
                                       "LLT for solving innovation covariance.");
#else
        UNUSED(P);
        UNUSED(Q);
        UNUSED(R);
#endif
    }
} // namespace detail


template <typename T, std::size_t STATES, std::size_t MEASUREMENTS, std::size_t INPUTS> class kf
{
  public:
    /**
     * @brief Constructor for KF
     *
     * @param F Square matrix (STATES x STATES) representing state evolution with respect to previous state
     * @param B STATES x INPUTS matrix representing the evolution of the state with respect to the previous inputs
     * @param H MEASUREMENTS x STATES matrix measurement matrix transforming state to measurements
     * @param Q Process noise covariance (STATES x STATES) - how much we trust the model
     * @param R Measurement noise covariance (MEASUREMENTS x MEASUREMENTS) - how much we trust measurements
     * @param x0 Initial state estimate (STATES x 1)
     * @param P0 Initial state covariance estimate (STATES x STATES)
     */
    explicit kf(
        const Eigen::Matrix<T, STATES, STATES>             &F,
        const Eigen::Matrix<T, STATES, INPUTS>             &B,
        const Eigen::Matrix<T, STATES, STATES>             &Q,
        const Eigen::Matrix<T, MEASUREMENTS, STATES>       &H,
        const Eigen::Matrix<T, MEASUREMENTS, MEASUREMENTS> &R,
        const Eigen::Matrix<T, STATES, 1>                  &x0,
        const Eigen::Matrix<T, STATES, STATES>             &P0)
      : F_(F), Q_(Q), B_(B), H_(H), R_(R), x_(x0), P_(P0)
    {
        detail::assert_covariance_constraints(P0, Q, R);
    }

    const Eigen::Matrix<T, STATES, 1>      &getState() const { return x_; }
    const Eigen::Matrix<T, STATES, STATES> &getCovariance() const { return P_; }

    Eigen::Matrix<T, STATES, 1> estimateState(
        const Eigen::Matrix<T, INPUTS, 1>       &inputs,
        const Eigen::Matrix<T, MEASUREMENTS, 1> &measurements)
    {
        predict(inputs);
        update(measurements);
        return x_;
    }

  private:
    Eigen::Matrix<T, STATES, STATES>             F_; // State transition
    Eigen::Matrix<T, STATES, STATES>             Q_; // Process noise covariance
    Eigen::Matrix<T, STATES, INPUTS>             B_; // Input matrix
    Eigen::Matrix<T, MEASUREMENTS, STATES>       H_; // Measurement matrix
    Eigen::Matrix<T, MEASUREMENTS, MEASUREMENTS> R_; // Measurement noise covariance

    Eigen::Matrix<T, STATES, 1>      x_; // State estimate
    Eigen::Matrix<T, STATES, STATES> P_; // State covariance

    /**
     * @brief Predict step
     *
     *   x(k|k-1) = F x(k-1|k-1) + B u
     *   P(k|k-1) = F P(k-1|k-1) F^T + Q
     */
    void predict(const Eigen::Matrix<T, INPUTS, 1> &u)
    {
        x_ = F_ * x_ + (B_ * u);
        P_ = F_ * P_ * F_.transpose() + Q_;
    }

    /**
     * @brief Update step
     *
     *   y        = z - H x(k|k-1)                                          innovation
     *   S        = H P(k|k-1) H^T + R                                      innovation covariance
     *   K        = P(k|k-1) H^T S^-1 = (S^-1 H P(k|k-1))^T                 Kalman gain
     *   x(k|k)   = x(k|k-1) + K y
     *   P(k|k)   = (I - K H) P(k|k-1) (I - K H)^T + K R K^T                Joseph form
     */
    void update(const Eigen::Matrix<T, MEASUREMENTS, 1> &z)
    {
        const Eigen::Matrix<T, MEASUREMENTS, 1> y = z - H_ * x_; 
        const Eigen::Matrix<T, MEASUREMENTS, MEASUREMENTS> S = H_ * P_ * H_.transpose() + R_; 
        const Eigen::Matrix<T, STATES, MEASUREMENTS> K = S.llt().solve(H_ * P_).transpose(); 
        x_ = x_ + K * y;
        const Eigen::Matrix<T, STATES, STATES> I_KH = Eigen::Matrix<T, STATES, STATES>::Identity() - K * H_;
        P_ = I_KH * P_ * I_KH.transpose() + K * R_ * K.transpose(); 
    }
};

template <Decimal T, std::size_t STATES, std::size_t INPUTS, std::size_t... MEASUREMENTS> class ekf
{
  public:
    using dual_t = DecimalDual<T>; // value and derivative

    using StateFunction = dual_t (*)(
        const Eigen::Matrix<dual_t, STATES, 1> &x,
        const Eigen::Matrix<T, INPUTS, 1>              &u); // Used for determining the next state given (x, u)
    using MeasurementFunction = dual_t (*)(
        const Eigen::Matrix<dual_t, STATES, 1> &x,
        const Eigen::Matrix<T, INPUTS, 1>              &u); // Used for determining the measurement given (x, u)

    template <std::size_t M> struct UpdateStep
    {
        static constexpr std::size_t       dim = M;
        std::array<MeasurementFunction, M> h;
        Eigen::Matrix<T, M, M>             R;
        T                                  innovation_gate_threshold = 0;
    };

    template <std::size_t M> struct Measurement
    {
        Eigen::Matrix<T, M, 1> z     = Eigen::Matrix<T, M, 1>::Zero();
        std::bitset<M>         valid = std::bitset<M>{}.set();

        Measurement() = default;

        template <std::convertible_to<T>...Vals> 
            requires(sizeof...(Vals) == M)
        Measurement(const Vals... vals) {
            Eigen::Index i =0;
            ((z(i++) = static_cast<T>(vals)),...);
        }

        static Measurement none() {
            Measurement m;
            m.valid.reset();
            return m;
        }
    };

    using UpdateSteps  = std::tuple<UpdateStep<MEASUREMENTS>...>;
    using Measurements = std::tuple<Measurement<MEASUREMENTS>...>;

    /**
     * @brief Constructor for EKF
     *
     * @param f Array of STATES functions. For every state we have one function
     * @param Q Process noise covariance (NxN)
     * @param update_steps All update steps the EKF must run. Consists of:
     *      @param h Measurement model
     *      @param R Measurement noise covariance
     *      @param innovation_gate_thres chi-square gate per row, 0 disables
     * @param x0 Initial state estimate (Nx1)
     * @param P0 Initial state covariance estimate (NxN)
     */
    explicit ekf(
        const std::array<StateFunction, STATES> &f,
        const Eigen::Matrix<T, STATES, STATES>  &Q,
        const UpdateSteps                       &update_steps,
        const Eigen::Matrix<T, STATES, 1>       &x0,
        const Eigen::Matrix<T, STATES, STATES>  &P0)
      : f_(f), Q_(Q), P_(P0), F_(Eigen::Matrix<T, STATES, STATES>::Identity()), x_(x0), update_steps_(update_steps)
    {
        std::apply([&](const auto &...step) { (detail::assert_covariance_constraints(P_, Q, step.R),...); }, update_steps_);
    }

    const Eigen::Matrix<T, STATES, 1> &getState() { return x_; }

    const Eigen::Matrix<T, STATES, STATES> &getCovariance() { return P_; }

    const Eigen::Matrix<T, STATES, 1> &estimateState(const Eigen::Matrix<T, INPUTS, 1> &u, const Measurements &z)
    {
        predict(u);
        update(z, u);
        return x_;
    }

  private:
    std::array<StateFunction, STATES> f_;
    Eigen::Matrix<T, STATES, STATES>  Q_; // Process noise
    Eigen::Matrix<T, STATES, STATES>  P_; // Covariance
    Eigen::Matrix<T, STATES, STATES>  F_; // Jacobian of f
    Eigen::Matrix<T, STATES, 1>       x_; // State vector
    UpdateSteps                       update_steps_;

    /**
     * @brief Predict step
     *
     *   x(k|k-1) = f(x(k-1|k-1), u)
     *   F        = df/dx  at (x(k-1|k-1), u)
     *   P(k|k-1) = F P(k-1|k-1) F^T + Q
     */
    void predict(const Eigen::Matrix<T, INPUTS, 1> &u)
    {
        Eigen::Matrix<dual_t, STATES, 1> x =
            x_.template cast<dual_t>(); // Contains input vector with autodiff dual type

        // Creates f_vec(x, u) = [ f_[0](x, u), f_[1](x, u), ...]
        auto f_vec = [this](const Eigen::Matrix<dual_t, STATES, 1> &xd, const Eigen::Matrix<T, INPUTS, 1> &ud)
        {
            Eigen::Matrix<dual_t, STATES, 1> out;
            for (std::size_t i = 0; i < STATES; ++i)
                out(static_cast<Eigen::Index>(i)) = f_[i](xd, ud);
            return out;
        };

        Eigen::Matrix<dual_t, STATES, 1> x_pred;
        autodiff::jacobian(
            f_vec, autodiff::wrt(x), autodiff::at(x, u), x_pred, F_); // Computes x_pred = f(x,u) and sets F_ = df/dx

        x_ = x_pred.unaryExpr(
            [](const dual_t &v)
            { return static_cast<T>(autodiff::val(v)); }); // Set new state values from f(x,u), derivatives dropped

        P_ = F_ * P_ * F_.transpose() + Q_; // Computes new covariance
    }

    /**
     * @brief Update step: runs every update step in order (update_<0>, update_<1>, ...), each starting from the
     * x and P the previous one corrected
     */
    void update(const Measurements &z, const Eigen::Matrix<T, INPUTS, 1> &u)
    {
        [&]<std::size_t... I>(std::index_sequence<I...>)
        { (update_<I>(z, u), ...); }(std::make_index_sequence<sizeof...(MEASUREMENTS)>());
    }

    /**
     * @brief Update step
     *
     *   z_pred   = h(x(k|k-1), u)                                          predicted measurement
     *   H        = dh/dx  at (x(k|k-1), u)
     *   y        = z - z_pred                                              innovation
     *   S        = H P(k|k-1) H^T + R                                      innovation covariance
     *   K        = P(k|k-1) H^T S^-1                                       Kalman gain
     *   x(k|k)   = x(k|k-1) + K y
     *   P(k|k)   = (I - K H) P(k|k-1) (I - K H)^T + K R K^T                Joseph form
     */
    template <std::size_t I> void update_(const Measurements &z, const Eigen::Matrix<T, INPUTS, 1> &u)
    {
        const auto           &step        = std::get<I>(update_steps_); // model for this step (h, R, gate)
        const auto           &measurement = std::get<I>(z);             // reading for this step (z, valid)
        constexpr std::size_t M           = std::tuple_element_t<I, UpdateSteps>::dim;

        if (measurement.valid.none()) return; // no readings this tick

        Eigen::Matrix<dual_t, STATES, 1> x = x_.template cast<dual_t>(); // Contains state vector with autodiff dual type

        // Creates h_vec(x, u) = [ h[0](x, u), h[1](x, u), ...]
        auto h_vec = [&step](const Eigen::Matrix<dual_t, STATES, 1> &xd, const Eigen::Matrix<T, INPUTS, 1> &ud)
        {
            Eigen::Matrix<dual_t, M, 1> out;
            for (std::size_t i = 0; i < M; ++i)
                out(static_cast<Eigen::Index>(i)) = step.h[i](xd, ud);
            return out;
        };

        Eigen::Matrix<dual_t, M, 1> z_pred;
        Eigen::Matrix<T, M, STATES> H;
        autodiff::jacobian(h_vec, autodiff::wrt(x), autodiff::at(x, u), z_pred, H);  // Computes z_pred = h(x,u) and sets H_ = dh/dx

        Eigen::Matrix<T, M, 1> y = measurement.z - z_pred.unaryExpr([](const dual_t &v) { return static_cast<T>(autodiff::val(v)); });

        // If a row is inavlid, we zero their H row and innovation so they have no effect
        for (std::size_t r = 0; r < M; ++r)
        {
            if (!measurement.valid[r]) {
                H.row(static_cast<Eigen::Index>(r)).setZero();
                y(static_cast<Eigen::Index>(r)) = T(0);
            }

        }

        Eigen::Matrix<T, M, M> S = H * P_ * H.transpose() + step.R;

        // Chi-square gate. We drop rows whose innovation is too big (outliers)
        if (step.innovation_gate_threshold > T(0))
        {
            bool gated = false;
            for (std::size_t r = 0; r < M; ++r)
            {
                const auto i = static_cast<Eigen::Index>(r);
                if (!measurement.valid[r] || y(i) * y(i) / S(i, i) < step.innovation_gate_threshold)
                    continue;
                H.row(i).setZero();
                y(i)  = T(0);
                gated = true;
            }
            if (gated) S.noalias() = H * P_ * H.transpose() + step.R;
        }

        // Cholesky solve 
        const Eigen::Matrix<T, STATES, M> K = P_ * H.transpose() * S.llt().solve(Eigen::Matrix<T, M, M>::Identity());

        x_ = x_ + K * y;

        const Eigen::Matrix<T, STATES, STATES> I_KH = Eigen::Matrix<T, STATES, STATES>::Identity() - K * H;
        P_ = I_KH * P_ * I_KH.transpose() + K * step.R * K.transpose();
    }
};
} // namespace app::stateEstimation