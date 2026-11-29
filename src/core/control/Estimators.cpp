#include "control/Estimators.h"

#include <Eigen/Eigenvalues>

#include <algorithm>
#include <cmath>
#include <limits>

namespace resonant::control {

namespace {

// A covariance: n x n, finite, symmetric and without a negative eigenvalue (to rounding).
Status covarianceOk(const Eigen::MatrixXd& m, Eigen::Index n, const char* name, bool definite = false)
{
    const std::string who = std::string("the ") + name;
    if (m.rows() != n || m.cols() != n)
        return Status::failure(who + " must be " + std::to_string(n) + " x " + std::to_string(n));
    if (!m.allFinite())
        return Status::failure(who + " must be finite");
    const double scale = m.cwiseAbs().maxCoeff();
    if ((m - m.transpose()).cwiseAbs().maxCoeff() > 1e-9 * scale)
        return Status::failure(who + " must be symmetric");
    const Eigen::SelfAdjointEigenSolver<Eigen::MatrixXd> eig(0.5 * (m + m.transpose()), Eigen::EigenvaluesOnly);
    const double smallest = eig.eigenvalues().minCoeff();
    if (smallest < -1e-9 * scale)
        return Status::failure(who + " must be positive semi-definite");
    if (definite && !(smallest > 0.0))
        return Status::failure(who + " must be positive definite");
    return Status::success();
}

Status discreteOk(const LinearSystem& s)
{
    if (Status v = s.validate(); !v)
        return v;
    if (!s.discrete())
        return Status::failure("the estimator needs a discrete system (sampleTime > 0): discretize the model first");
    return Status::success();
}

// The measurement update shared by the linear and the extended filter: `h` holds the measured
// rows, `innovation` z - (predicted measurement) at the estimate before the update,
// `variances` the diagonal of R. The measurements are independent (R is diagonal), so they
// are processed one at a time: the result is that of the joint update, without the inverse of
// S = H P H^T + R, which is nearly singular when two sensors read one quantity under a
// diffuse prior. The sum of the scalar nu_i^2 / s_i is the joint nu^T S^-1 nu.
Status measurementUpdate(const Eigen::MatrixXd& h, const Eigen::VectorXd& innovation, const Eigen::VectorXd& variances, Eigen::VectorXd& x, Eigen::MatrixXd& p,
                         double& nis)
{
    const Eigen::Index n = x.size();
    const Eigen::VectorXd before = x;
    Eigen::VectorXd estimate = x;
    Eigen::MatrixXd cov = p;
    double sum = 0.0;
    for (Eigen::Index i = 0; i < h.rows(); ++i) {
        const Eigen::RowVectorXd row = h.row(i);
        const Eigen::VectorXd ph = cov * row.transpose();
        const double s = row.dot(ph) + variances(i);
        if (!(s > 0.0) || !std::isfinite(s))
            return Status::failure("the innovation variance is not positive");
        const double nu = innovation(i) - row.dot(estimate - before);
        const Eigen::VectorXd k = ph / s;
        estimate += k * nu;
        // Joseph's form: symmetric and positive for any gain.
        const Eigen::MatrixXd a = Eigen::MatrixXd::Identity(n, n) - k * row;
        cov = a * cov * a.transpose() + variances(i) * k * k.transpose();
        cov = 0.5 * (cov + cov.transpose()).eval();
        sum += nu * nu / s;
    }
    if (!estimate.allFinite() || !cov.allFinite())
        return Status::failure("the measurement update is not finite");
    x = estimate;
    p = cov;
    nis = sum;
    return Status::success();
}

Status checkMeasurements(const std::vector<KalmanFilter::Measurement>& measurements, int outputs)
{
    for (const KalmanFilter::Measurement& m : measurements) {
        if (m.output < 0 || m.output >= outputs)
            return Status::failure("a measurement names the output " + std::to_string(m.output) + ", the model has " + std::to_string(outputs));
        if (!std::isfinite(m.value))
            return Status::failure("a measurement is not finite (a lost reading is left out, not passed)");
        if (!std::isfinite(m.variance) || m.variance <= 0.0)
            return Status::failure("a measurement's variance must be > 0");
    }
    return Status::success();
}

}  // namespace

// --- the linear filter -------------------------------------------------------------------------

Result<KalmanFilter> KalmanFilter::create(const LinearSystem& discrete, const Eigen::MatrixXd& processNoise, const Eigen::VectorXd& x0,
                                          const Eigen::MatrixXd& P0)
{
    using R = Result<KalmanFilter>;
    if (Status s = discreteOk(discrete); !s)
        return R::failure(s.message());
    const Eigen::Index n = discrete.order();
    if (Status s = covarianceOk(processNoise, n, "process noise covariance Q"); !s)
        return R::failure(s.message());
    if (Status s = covarianceOk(P0, n, "initial covariance P0"); !s)
        return R::failure(s.message());
    if (x0.size() != n || !x0.allFinite())
        return R::failure("the initial estimate must have " + std::to_string(n) + " finite entries");
    KalmanFilter f;
    f.s_ = discrete;
    f.q_ = processNoise;
    f.p_ = 0.5 * (P0 + P0.transpose());
    f.x_ = x0;
    return f;
}

Status KalmanFilter::predict(const Eigen::VectorXd& u)
{
    if (u.size() != s_.inputs() || !u.allFinite())
        return Status::failure("the filter's input must have " + std::to_string(s_.inputs()) + " finite entries");
    x_ = s_.A * x_;
    if (s_.inputs() > 0)
        x_ += s_.B * u;
    p_ = s_.A * p_ * s_.A.transpose() + q_;
    p_ = 0.5 * (p_ + p_.transpose()).eval();
    return Status::success();
}

Status KalmanFilter::update(const std::vector<Measurement>& measurements, const Eigen::VectorXd& u)
{
    if (measurements.empty())
        return Status::success();
    if (Status s = checkMeasurements(measurements, s_.outputs()); !s)
        return s;
    if (u.size() != 0 && (u.size() != s_.inputs() || !u.allFinite()))
        return Status::failure("the input given to the update must have " + std::to_string(s_.inputs()) + " finite entries");
    const Eigen::Index m = static_cast<Eigen::Index>(measurements.size());
    Eigen::MatrixXd h(m, s_.order());
    Eigen::VectorXd innovation(m), variances(m);
    for (Eigen::Index i = 0; i < m; ++i) {
        const Measurement& z = measurements[static_cast<size_t>(i)];
        h.row(i) = s_.C.row(z.output);
        double predicted = h.row(i).dot(x_);
        if (s_.D.size() != 0 && !s_.D.row(z.output).isZero(0.0)) {
            if (u.size() == 0)
                return Status::failure("output " + std::to_string(z.output) + " depends on the input directly: the update needs the input of this instant");
            predicted += s_.D.row(z.output).dot(u);
        }
        innovation(i) = z.value - predicted;
        variances(i) = z.variance;
    }
    double nis = 0.0;
    if (Status s = measurementUpdate(h, innovation, variances, x_, p_, nis); !s)
        return s;
    nis_ = nis;
    nisCount_ = static_cast<int>(m);
    return Status::success();
}

Result<SteadyKalman> steadyStateKalman(const LinearSystem& discrete, const Eigen::MatrixXd& Q, const Eigen::MatrixXd& R)
{
    using Res = Result<SteadyKalman>;
    if (Status s = discreteOk(discrete); !s)
        return Res::failure(s.message());
    const Eigen::Index n = discrete.order(), p = discrete.outputs();
    if (p < 1)
        return Res::failure("a steady-state filter needs at least one output");
    if (Status s = covarianceOk(Q, n, "process noise covariance Q"); !s)
        return Res::failure(s.message());
    if (Status s = covarianceOk(R, p, "measurement noise covariance R", true); !s)
        return Res::failure(s.message());
    const Eigen::MatrixXd& a = discrete.A;
    const Eigen::MatrixXd& c = discrete.C;
    const auto gainOf = [&](const Eigen::MatrixXd& cov) {
        const Eigen::MatrixXd s = c * cov * c.transpose() + R;
        return Eigen::MatrixXd(s.llt().solve(c * cov).transpose());
    };
    // The structure-preserving doubling algorithm for P = A P (I + G P)^-1 A^T + Q with
    // G = C^T R^-1 C: step k returns the Riccati iterate number 2^k (started from zero), so
    // the convergence is quadratic and does not stall on the slowly decaying, oscillating
    // error of a lightly damped mode, where a test on the change of plain iterates stops early.
    //     W = I + G_k H_k,  A_{k+1} = A_k W^-1 A_k,  G_{k+1} = G_k + A_k W^-1 G_k A_k^T,
    //     H_{k+1} = H_k + A_k^T H_k W^-1 A_k,   A_0 = A^T, G_0 = G, H_0 = Q,  H_k -> P.
    // It has converged when P satisfies the Riccati equation to 1e-12 of its size and the last
    // doubling changed it by less than 1e-6 of its size (a covariance that grows linearly, a
    // random walk no output sees, has a small relative residual once it is large, but doubles).
    SteadyKalman out;
    const Eigen::MatrixXd identity = Eigen::MatrixXd::Identity(n, n);
    Eigen::MatrixXd ak = a.transpose(), gk = c.transpose() * R.llt().solve(c), hk = Q;
    const auto residual = [&](const Eigen::MatrixXd& cov) {
        const Eigen::MatrixXd k = gainOf(cov);
        return Eigen::MatrixXd(a * (cov - k * c * cov) * a.transpose() + Q - cov).cwiseAbs().maxCoeff();
    };
    Eigen::MatrixXd cov = Q;
    bool converged = false;
    double change = 0.0;
    for (int it = 0; it <= 60; ++it) {
        out.iterations = it;
        const double scale = hk.cwiseAbs().maxCoeff();
        if (!hk.allFinite() || !ak.allFinite() || !gk.allFinite() || scale > 1e150)
            break;
        cov = 0.5 * (hk + hk.transpose());
        if (residual(cov) <= 1e-12 * scale && change <= 1e-6 * scale) {
            converged = true;
            break;
        }
        const Eigen::PartialPivLU<Eigen::MatrixXd> w(identity + gk * hk);
        const Eigen::MatrixXd wa = w.solve(ak), wg = w.solve(gk);
        const Eigen::MatrixXd nextA = ak * wa, nextG = gk + ak * wg * ak.transpose(), nextH = hk + ak.transpose() * hk * wa;
        change = (nextH - hk).cwiseAbs().maxCoeff();
        ak = nextA;
        gk = 0.5 * (nextG + nextG.transpose());
        hk = 0.5 * (nextH + nextH.transpose());
    }
    if (!converged)
        return Res::failure("the Riccati recursion did not converge in " + std::to_string(out.iterations) +
                            " doubling steps: the pair is not detectable (an unstable or undamped mode that no output sees)");
    out.covariance = cov;
    out.gain = gainOf(cov);
    const Eigen::MatrixXd j = Eigen::MatrixXd::Identity(n, n) - out.gain * c;
    out.posterior = j * cov * j.transpose() + out.gain * R * out.gain.transpose();
    return out;
}

// --- the observer ------------------------------------------------------------------------------

Result<LuenbergerObserver> LuenbergerObserver::create(const LinearSystem& discrete, const Eigen::VectorXd& L, int output, const Eigen::VectorXd& x0)
{
    using R = Result<LuenbergerObserver>;
    if (Status s = discreteOk(discrete); !s)
        return R::failure(s.message());
    if (output < 0 || output >= discrete.outputs())
        return R::failure("the system has no output " + std::to_string(output));
    if (L.size() != discrete.order() || !L.allFinite())
        return R::failure("the observer gain must have " + std::to_string(discrete.order()) + " finite entries");
    if (x0.size() != discrete.order() || !x0.allFinite())
        return R::failure("the initial estimate must have " + std::to_string(discrete.order()) + " finite entries");
    LuenbergerObserver o;
    o.s_ = discrete;
    o.l_ = L;
    o.x_ = x0;
    o.output_ = output;
    return o;
}

Status LuenbergerObserver::step(const Eigen::VectorXd& u, double measurement)
{
    if (u.size() != s_.inputs() || !u.allFinite())
        return Status::failure("the observer's input must have " + std::to_string(s_.inputs()) + " finite entries");
    if (!std::isfinite(measurement))
        return Status::failure("the measurement is not finite (use predictOnly when there is none)");
    double predicted = s_.C.row(output_).dot(x_);
    if (s_.D.size() != 0)
        predicted += s_.D.row(output_).dot(u);
    Eigen::VectorXd next = s_.A * x_ + l_ * (measurement - predicted);
    if (s_.inputs() > 0)
        next += s_.B * u;
    x_ = next;
    return Status::success();
}

Status LuenbergerObserver::predictOnly(const Eigen::VectorXd& u)
{
    if (u.size() != s_.inputs() || !u.allFinite())
        return Status::failure("the observer's input must have " + std::to_string(s_.inputs()) + " finite entries");
    Eigen::VectorXd next = s_.A * x_;
    if (s_.inputs() > 0)
        next += s_.B * u;
    x_ = next;
    return Status::success();
}

// --- the extended filter -----------------------------------------------------------------------

namespace {

double differenceStep(double value)
{
    return std::cbrt(std::numeric_limits<double>::epsilon()) * std::max(1.0, std::abs(value));
}

dynamics::Vector toVector(const Eigen::VectorXd& v)
{
    return dynamics::Vector(v.data(), v.data() + v.size());
}

}  // namespace

Result<ExtendedKalmanFilter> ExtendedKalmanFilter::create(const dynamics::StateModel& model, double sampleTime, const Eigen::MatrixXd& Q,
                                                          const Eigen::VectorXd& x0, const Eigen::MatrixXd& P0, int substeps)
{
    using R = Result<ExtendedKalmanFilter>;
    if (!model.derivative || model.states.empty())
        return R::failure("the state model '" + model.id + "' has no states or no derivative");
    if (!std::isfinite(sampleTime) || sampleTime <= 0.0)
        return R::failure("the sample time of the filter must be > 0");
    if (substeps < 1)
        return R::failure("the filter needs at least one Runge-Kutta step per sample");
    const Eigen::Index n = model.order();
    if (Status s = covarianceOk(Q, n, "process noise covariance Q"); !s)
        return R::failure(s.message());
    if (Status s = covarianceOk(P0, n, "initial covariance P0"); !s)
        return R::failure(s.message());
    if (x0.size() != n || !x0.allFinite())
        return R::failure("the initial estimate must have " + std::to_string(n) + " finite entries");
    dynamics::IntegrationOptions solver;
    solver.method = dynamics::Method::RungeKutta4;
    solver.step = sampleTime / substeps;
    ExtendedKalmanFilter f(model, solver);
    f.sampleTime_ = sampleTime;
    f.q_ = Q;
    f.p_ = 0.5 * (P0 + P0.transpose());
    f.x_ = x0;
    return f;
}

// The state one sample later under the held input.
Status ExtendedKalmanFilter::flow(dynamics::Vector& x, const dynamics::Vector& u)
{
    const dynamics::Rhs rhs = [&](double time, const dynamics::Vector& state, dynamics::Vector& dx) { model_.derivative(time, state, u, dx); };
    double t = t_;
    if (Status s = integrator_.advance(rhs, t, x, t_ + sampleTime_); !s)
        return s;
    for (double v : x)
        if (!std::isfinite(v))
            return Status::failure("the model's state is not finite after one sample");
    return Status::success();
}

Status ExtendedKalmanFilter::predict(const dynamics::Vector& u)
{
    if (u.size() != model_.inputs.size())
        return Status::failure("the filter's input must have " + std::to_string(model_.inputs.size()) + " entries");
    const Eigen::Index n = x_.size();
    // The Jacobian of the flow over one sample, a column per perturbed state.
    Eigen::MatrixXd f(n, n);
    for (Eigen::Index j = 0; j < n; ++j) {
        const double h = differenceStep(x_(j));
        dynamics::Vector plus = toVector(x_), minus = toVector(x_);
        plus[static_cast<size_t>(j)] += h;
        minus[static_cast<size_t>(j)] -= h;
        if (Status s = flow(plus, u); !s)
            return s;
        if (Status s = flow(minus, u); !s)
            return s;
        for (Eigen::Index i = 0; i < n; ++i)
            f(i, j) = (plus[static_cast<size_t>(i)] - minus[static_cast<size_t>(i)]) / (2.0 * h);
    }
    dynamics::Vector x = toVector(x_);
    if (Status s = flow(x, u); !s)
        return s;
    x_ = Eigen::Map<const Eigen::VectorXd>(x.data(), n);
    p_ = f * p_ * f.transpose() + q_;
    p_ = 0.5 * (p_ + p_.transpose()).eval();
    t_ += sampleTime_;
    return Status::success();
}

Status ExtendedKalmanFilter::update(const std::vector<KalmanFilter::Measurement>& measurements, const dynamics::Vector& u)
{
    if (measurements.empty())
        return Status::success();
    if (!model_.output || model_.outputs.empty())
        return Status::failure("the state model '" + model_.id + "' has no outputs to measure");
    if (u.size() != model_.inputs.size())
        return Status::failure("the filter's input must have " + std::to_string(model_.inputs.size()) + " entries");
    const int outputs = static_cast<int>(model_.outputs.size());
    if (Status s = checkMeasurements(measurements, outputs); !s)
        return s;
    const Eigen::Index n = x_.size(), m = static_cast<Eigen::Index>(measurements.size());
    dynamics::Vector x = toVector(x_), y0, yp, ym;
    model_.output(t_, x, u, y0);
    if (static_cast<int>(y0.size()) != outputs)
        return Status::failure("the state model '" + model_.id + "' does not return its outputs");
    Eigen::MatrixXd h(m, n);
    for (Eigen::Index j = 0; j < n; ++j) {
        const double centre = x[static_cast<size_t>(j)], step = differenceStep(centre);
        x[static_cast<size_t>(j)] = centre + step;
        model_.output(t_, x, u, yp);
        x[static_cast<size_t>(j)] = centre - step;
        model_.output(t_, x, u, ym);
        x[static_cast<size_t>(j)] = centre;
        for (Eigen::Index i = 0; i < m; ++i) {
            const size_t row = static_cast<size_t>(measurements[static_cast<size_t>(i)].output);
            h(i, j) = (yp[row] - ym[row]) / (2.0 * step);
        }
    }
    Eigen::VectorXd innovation(m), variances(m);
    for (Eigen::Index i = 0; i < m; ++i) {
        const KalmanFilter::Measurement& z = measurements[static_cast<size_t>(i)];
        innovation(i) = z.value - y0[static_cast<size_t>(z.output)];
        variances(i) = z.variance;
    }
    if (!h.allFinite() || !innovation.allFinite())
        return Status::failure("the model's outputs are not finite at the estimate");
    double nis = 0.0;
    if (Status s = measurementUpdate(h, innovation, variances, x_, p_, nis); !s)
        return s;
    nis_ = nis;
    nisCount_ = static_cast<int>(m);
    return Status::success();
}

}  // namespace resonant::control
