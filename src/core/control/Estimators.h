#pragma once

// State estimation for a simulated loop (REQ-CHAT-20261128-127, ADR-000244).
//
// KalmanFilter: the discrete Kalman filter for
//
//     x[k+1] = A x[k] + B u[k] + w[k]        y[k] = C x[k] + D u[k] + v[k]
//
//   predict   x <- A x + B u,  P <- A P A^T + Q
//   update    with the rows H of C that were measured at this instant and R = diag(variances):
//             S = H P H^T + R,  K = P H^T S^-1,  x <- x + K (z - H x - D u),
//             P <- (I - K H) P (I - K H)^T + K R K^T   (Joseph's form: symmetric, positive),
//             carried out one measurement at a time (the same result for a diagonal R,
//             without inverting S)
//   Sensors of different rates are fused by passing, at each instant, the measurements that
//   arrived; with none the update does nothing and the covariance keeps growing with Q (loss
//   of measurement). Assumptions, on which everything the filter reports rests: the model is
//   linear and KNOWN (A, B, C, D), w and v are white, zero-mean, Gaussian and mutually
//   independent with the covariances given (Q, the variances), and measurements are of the
//   instant they are used at (a latency is not compensated). The covariance P is the error
//   covariance only as far as those hold: with a wrong model or wrong noise levels it is a
//   number the recursion produces, not the error of the estimate. The normalized innovation
//   squared nu^T S^-1 nu is the check: it is chi-square distributed with m degrees of freedom
//   (mean m) when the assumptions hold, and larger on average when the filter is overconfident.
//
// steadyStateKalman: the limit of the Riccati recursion
//     P <- A P A^T + Q - A P C^T (C P C^T + R)^-1 C P A^T
//   (the a-priori covariance when every output is measured at every sample), with the filter
//   gain K = P C^T (C P C^T + R)^-1. Refused when the recursion does not converge (a pair
//   that is not detectable: an unstable or undamped mode no output sees). Computed by the
//   doubling algorithm (step k is the Riccati iterate 2^k from P = 0) until P satisfies the
//   equation. The limit is the filter's steady covariance when Q excites every mode that is
//   not strictly stable (otherwise the limit depends on the initial covariance and is not unique).
//
// LuenbergerObserver: xhat[k+1] = A xhat + B u + L (y - C xhat - D u) for one output; the error
//   obeys e[k+1] = (A - L C) e[k], with the poles placed by control::placeObserverPoles. No
//   noise model: the gain trades speed against the amplification of measurement noise by hand.
//
// ExtendedKalmanFilter: for a nonlinear dynamics::StateModel sampled every T with the input
//   held over the sample. The state is propagated by Runge-Kutta 4 over T; the covariance with
//   the Jacobian F of that flow, F P F^T + Q, and the update with the Jacobian H of g, both by
//   central differences about the current estimate. It applies when the model is close to
//   linear over the extent of one covariance (the Jacobian at the estimate describes the
//   spread around it) and the noise is Gaussian. When that fails - a poor initial estimate, a
//   strongly nonlinear measurement, a bimodal uncertainty - the filter can diverge while its
//   covariance stays small; the innovation check is the only warning it gives. No unscented,
//   particle or iterated filter is provided, and no smoother.

#include "control/LinearSystem.h"
#include "dynamics/Integrators.h"
#include "dynamics/SystemModel.h"
#include "foundation/Result.h"

#include <limits>
#include <vector>

namespace resonant::control {

class KalmanFilter {
public:
    // discrete: sampleTime > 0. Q: n x n, symmetric, positive semi-definite, the covariance of w
    // per sample. x0, P0: the initial estimate and its covariance.
    static Result<KalmanFilter> create(const LinearSystem& discrete, const Eigen::MatrixXd& processNoise, const Eigen::VectorXd& x0, const Eigen::MatrixXd& P0);
    // One sample forward with the input held over it (size: the system's inputs).
    Status predict(const Eigen::VectorXd& u);
    struct Measurement {
        int output = 0;         // the row of C
        double value = 0.0;
        double variance = 0.0;  // > 0
    };
    // Any subset of the outputs, an output more than once included (two sensors on one
    // quantity). Empty: no update. `u` is the input at this instant: needed only when a
    // measured output has a direct feedthrough (a row of D that is not zero).
    Status update(const std::vector<Measurement>& measurements, const Eigen::VectorXd& u = Eigen::VectorXd());
    const Eigen::VectorXd& state() const { return x_; }
    const Eigen::MatrixXd& covariance() const { return p_; }
    // The normalized innovation squared of the last update that used measurements, and their
    // number m (NaN and 0 before the first).
    double lastInnovationNorm() const { return nis_; }
    int lastInnovationCount() const { return nisCount_; }
    const LinearSystem& model() const { return s_; }

private:
    KalmanFilter() = default;
    LinearSystem s_;
    Eigen::MatrixXd q_, p_;
    Eigen::VectorXd x_;
    double nis_ = std::numeric_limits<double>::quiet_NaN();
    int nisCount_ = 0;
};

struct SteadyKalman {
    Eigen::MatrixXd gain;        // n x p, the filter gain K (update x <- x + K (y - C x))
    Eigen::MatrixXd covariance;  // a priori (before the update)
    Eigen::MatrixXd posterior;   // after the update: (I - K C) P
    int iterations = 0;          // doubling steps (step k corresponds to 2^k Riccati iterations)
};
// Q: n x n, R: p x p (all outputs), both symmetric; R positive definite.
Result<SteadyKalman> steadyStateKalman(const LinearSystem& discrete, const Eigen::MatrixXd& Q, const Eigen::MatrixXd& R);

class LuenbergerObserver {
public:
    static Result<LuenbergerObserver> create(const LinearSystem& discrete, const Eigen::VectorXd& L, int output, const Eigen::VectorXd& x0);
    // One sample forward from the measurement of this instant and the input held over the sample.
    Status step(const Eigen::VectorXd& u, double measurement);
    Status predictOnly(const Eigen::VectorXd& u);  // without a measurement: the model alone
    const Eigen::VectorXd& state() const { return x_; }

private:
    LuenbergerObserver() = default;
    LinearSystem s_;
    Eigen::VectorXd l_, x_;
    int output_ = 0;
};

class ExtendedKalmanFilter {
public:
    // substeps: Runge-Kutta steps per sample. The filter's clock starts at 0 and advances by
    // sampleTime per predict (it matters only for a model that depends on time explicitly).
    static Result<ExtendedKalmanFilter> create(const dynamics::StateModel& model, double sampleTime, const Eigen::MatrixXd& Q, const Eigen::VectorXd& x0,
                                               const Eigen::MatrixXd& P0, int substeps = 2);
    Status predict(const dynamics::Vector& u);
    Status update(const std::vector<KalmanFilter::Measurement>& measurements, const dynamics::Vector& u);
    const Eigen::VectorXd& state() const { return x_; }
    const Eigen::MatrixXd& covariance() const { return p_; }
    double lastInnovationNorm() const { return nis_; }
    int lastInnovationCount() const { return nisCount_; }
    double time() const { return t_; }

private:
    ExtendedKalmanFilter(const dynamics::StateModel& model, const dynamics::IntegrationOptions& solver) : model_(model), integrator_(solver) {}
    Status flow(dynamics::Vector& x, const dynamics::Vector& u);
    dynamics::StateModel model_;
    dynamics::Integrator integrator_;
    double sampleTime_ = 0.0, t_ = 0.0;
    Eigen::MatrixXd q_, p_;
    Eigen::VectorXd x_;
    double nis_ = std::numeric_limits<double>::quiet_NaN();
    int nisCount_ = 0;
};

}  // namespace resonant::control
