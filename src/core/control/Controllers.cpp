#include "control/Controllers.h"

#include <Eigen/Eigenvalues>

#include <algorithm>
#include <cmath>

namespace resonant::control {

Status PidOptions::validate() const
{
    if (!std::isfinite(gains.kp) || !std::isfinite(gains.ki) || !std::isfinite(gains.kd))
        return Status::failure("the PID gains must be finite");
    if (!std::isfinite(sampleTime) || sampleTime <= 0.0)
        return Status::failure("the PID sample time must be > 0");
    if (std::isnan(outputMin) || std::isnan(outputMax) || !(outputMin < outputMax))
        return Status::failure("the PID output limits must satisfy outputMin < outputMax");
    if (!std::isfinite(derivativeFilterTime) || derivativeFilterTime < 0.0)
        return Status::failure("the derivative filter time must be >= 0");
    if (!std::isfinite(trackingTime) || trackingTime < 0.0)
        return Status::failure("the tracking time must be >= 0");
    if (!std::isfinite(feedforwardGain))
        return Status::failure("the feedforward gain must be finite");
    return Status::success();
}

PidController::PidController(const PidOptions& options) : o_(options)
{
    double tt = o_.trackingTime;
    if (tt <= 0.0) {
        const double ti = o_.gains.ki != 0.0 ? std::abs(o_.gains.kp / o_.gains.ki) : 0.0;
        const double td = o_.gains.kp != 0.0 ? std::abs(o_.gains.kd / o_.gains.kp) : 0.0;
        tt = td > 0.0 && ti > 0.0 ? std::sqrt(ti * td) : ti;
    }
    trackingTime_ = std::max(tt, o_.sampleTime);
}

Result<PidController> PidController::create(const PidOptions& options)
{
    if (Status s = options.validate(); !s)
        return Result<PidController>::failure(s.message());
    return PidController(options);
}

void PidController::reset(double integral)
{
    integral_ = std::isfinite(integral) ? integral : 0.0;
    derivative_ = 0.0;
    hasPrevious_ = false;
}

PidController::Output PidController::update(double setpoint, double measurement, double feedforward)
{
    const double t = o_.sampleTime, tf = o_.derivativeFilterTime;
    const double error = setpoint - measurement;
    Output out;
    out.proportional = o_.gains.kp * error;
    if (hasPrevious_)
        derivative_ = tf / (tf + t) * derivative_ - o_.gains.kd / (tf + t) * (measurement - previousMeasurement_);
    previousMeasurement_ = measurement;
    hasPrevious_ = true;
    out.derivative = derivative_;
    out.feedforward = o_.feedforwardGain * feedforward;

    const double increment = o_.gains.ki * t * error;
    const double rest = out.proportional + out.derivative + out.feedforward;
    double integral = integral_ + increment;
    double v = rest + integral;
    switch (o_.antiWindup) {
    case PidOptions::AntiWindup::None:
        break;
    case PidOptions::AntiWindup::Clamp:
        // Not advanced when the output with the advanced integral is beyond a limit and the
        // increment points further beyond it.
        if ((v > o_.outputMax && increment > 0.0) || (v < o_.outputMin && increment < 0.0)) {
            integral = integral_;
            v = rest + integral;
        }
        break;
    case PidOptions::AntiWindup::BackCalculation: {
        const double u = std::min(std::max(v, o_.outputMin), o_.outputMax);
        integral += t / trackingTime_ * (u - v);
        break;
    }
    }
    integral_ = integral;
    out.integral = integral;
    out.unsaturated = v;
    out.value = std::min(std::max(v, o_.outputMin), o_.outputMax);
    out.saturated = out.value != v;
    return out;
}

std::complex<double> PidController::frequencyResponse(double omega) const
{
    const double t = o_.sampleTime;
    const std::complex<double> d = 1.0 - std::polar(1.0, -omega * t);  // 1 - z^-1
    std::complex<double> c = o_.gains.kp;
    if (o_.gains.ki != 0.0)
        c += o_.gains.ki * t / d;
    if (o_.gains.kd != 0.0)
        c += o_.gains.kd * d / (o_.derivativeFilterTime * d + t);
    return c;
}

namespace {

// The desired poles as real factors: p for a real pole, (re, |p|^2) for a conjugate pair.
struct Factors {
    std::vector<double> real;
    std::vector<std::pair<double, double>> pairs;  // s^2 - 2 re s + magnitude^2
};

Result<Factors> realFactors(const std::vector<std::complex<double>>& desired)
{
    Factors f;
    std::vector<std::complex<double>> upper, lower;
    for (const std::complex<double>& p : desired) {
        if (!std::isfinite(p.real()) || !std::isfinite(p.imag()))
            return Result<Factors>::failure("a desired pole is not finite");
        if (p.imag() == 0.0)
            f.real.push_back(p.real());
        else
            (p.imag() > 0.0 ? upper : lower).push_back(p);
    }
    if (upper.size() != lower.size())
        return Result<Factors>::failure("complex poles must come in conjugate pairs (a real gain has a real characteristic polynomial)");
    for (const std::complex<double>& p : upper) {
        size_t best = lower.size();
        for (size_t i = 0; i < lower.size(); ++i) {
            const double distance = std::abs(lower[i] - std::conj(p));
            if (distance <= 1e-9 * (1.0 + std::abs(p)) && (best == lower.size() || distance < std::abs(lower[best] - std::conj(p))))
                best = i;
        }
        if (best == lower.size())
            return Result<Factors>::failure("complex poles must come in conjugate pairs (a real gain has a real characteristic polynomial)");
        lower.erase(lower.begin() + static_cast<std::ptrdiff_t>(best));
        f.pairs.push_back({p.real(), std::norm(p)});
    }
    return f;
}

// The largest distance between the two sets after pairing each wanted pole with the nearest
// obtained one that is still free.
double poleMismatch(std::vector<std::complex<double>> obtained, const std::vector<std::complex<double>>& wanted)
{
    double worst = 0.0;
    for (const std::complex<double>& w : wanted) {
        size_t best = 0;
        for (size_t i = 1; i < obtained.size(); ++i)
            if (std::abs(obtained[i] - w) < std::abs(obtained[best] - w))
                best = i;
        if (obtained.empty())
            return std::numeric_limits<double>::infinity();
        worst = std::max(worst, std::abs(obtained[best] - w));
        obtained.erase(obtained.begin() + static_cast<std::ptrdiff_t>(best));
    }
    return worst;
}

std::vector<std::complex<double>> eigenvalues(const Eigen::MatrixXd& m)
{
    std::vector<std::complex<double>> p;
    const Eigen::EigenSolver<Eigen::MatrixXd> solver(m, false);
    for (Eigen::Index i = 0; i < solver.eigenvalues().size(); ++i)
        p.push_back(solver.eigenvalues()(i));
    return p;
}

Result<Eigen::RowVectorXd> ackermann(const Eigen::MatrixXd& a, const Eigen::VectorXd& b, const std::vector<std::complex<double>>& desired, const char* property)
{
    using R = Result<Eigen::RowVectorXd>;
    const int n = static_cast<int>(a.rows());
    if (static_cast<int>(desired.size()) != n)
        return R::failure("pole placement needs exactly " + std::to_string(n) + " poles (the order), " + std::to_string(desired.size()) + " were given");
    auto factors = realFactors(desired);
    if (!factors)
        return R::failure(factors.message());
    LinearSystem pair;
    pair.A = a;
    pair.B = b;
    const RankTest rank = controllability(pair);
    if (!rank.full)
        return R::failure(std::string("the pair is not ") + property + " (rank " + std::to_string(rank.rank) + " of " + std::to_string(n) +
                          "): the poles of the " + (property[0] == 'c' ? "unreachable" : "unobservable") + " part cannot be moved");
    Eigen::MatrixXd kalman(n, n);
    Eigen::VectorXd column = b;
    for (int i = 0; i < n; ++i) {
        kalman.col(i) = column;
        column = a * column;
    }
    // phi(A) as the product of its real factors (better conditioned than the powers of A
    // weighted by the polynomial's coefficients).
    Eigen::MatrixXd phi = Eigen::MatrixXd::Identity(n, n);
    const Eigen::MatrixXd identity = Eigen::MatrixXd::Identity(n, n);
    for (double p : factors.value().real)
        phi = phi * (a - p * identity);
    for (const auto& [re, magnitude2] : factors.value().pairs)
        phi = phi * (a * a - 2.0 * re * a + magnitude2 * identity);
    // The last row of the inverse of the Kalman matrix: the solution of K^T q = e_n.
    Eigen::VectorXd last = Eigen::VectorXd::Zero(n);
    last(n - 1) = 1.0;
    const Eigen::VectorXd q = kalman.transpose().fullPivLu().solve(last);
    const Eigen::RowVectorXd gain = q.transpose() * phi;
    if (!gain.allFinite())
        return R::failure("pole placement did not give a finite gain");
    double largest = 0.0;
    for (const std::complex<double>& p : desired)
        largest = std::max(largest, std::abs(p));
    const double mismatch = poleMismatch(eigenvalues(a - b * gain), desired);
    if (!(mismatch <= 1e-6 * (1.0 + largest)))
        return R::failure("Ackermann's formula is too ill-conditioned for this system: the poles obtained differ from the desired ones by " +
                          std::to_string(mismatch));
    return gain;
}

}  // namespace

Result<Eigen::RowVectorXd> placePoles(const LinearSystem& s, const std::vector<std::complex<double>>& desired, int input)
{
    using R = Result<Eigen::RowVectorXd>;
    if (Status v = s.validate(); !v)
        return R::failure(v.message());
    if (input < 0 || input >= s.inputs())
        return R::failure("the system has no input " + std::to_string(input));
    return ackermann(s.A, s.B.col(input), desired, "controllable");
}

std::vector<std::complex<double>> closedLoopPoles(const LinearSystem& s, const Eigen::RowVectorXd& K, int input)
{
    if (!s.validate() || input < 0 || input >= s.inputs() || K.size() != s.order())
        return {};
    return eigenvalues(s.A - s.B.col(input) * K);
}

Result<double> referenceGain(const LinearSystem& s, const Eigen::RowVectorXd& K, int output, int input)
{
    using R = Result<double>;
    if (Status v = s.validate(); !v)
        return R::failure(v.message());
    if (input < 0 || input >= s.inputs() || output < 0 || output >= s.outputs())
        return R::failure("the system has no input " + std::to_string(input) + " or no output " + std::to_string(output));
    if (K.size() != s.order())
        return R::failure("the gain has " + std::to_string(K.size()) + " entries, the system " + std::to_string(s.order()) + " states");
    const int n = s.order();
    const Eigen::VectorXd b = s.B.col(input);
    const double d = s.feedthrough(output, input);
    const Eigen::MatrixXd closed = s.A - b * K;
    // The steady state x = M^-1 b r of the closed loop: M = -(A - B K) or I - (A - B K).
    const Eigen::MatrixXd m = s.discrete() ? Eigen::MatrixXd(Eigen::MatrixXd::Identity(n, n) - closed) : Eigen::MatrixXd(-closed);
    const Eigen::FullPivLU<Eigen::MatrixXd> lu(m);
    if (!lu.isInvertible())
        return R::failure(std::string("the closed loop has a pole at ") + (s.discrete() ? "z = 1" : "the origin") + ": it has no steady state to scale");
    const Eigen::VectorXd x = lu.solve(b);
    const Eigen::RowVectorXd c = s.C.row(output) - d * K;
    const double dc = c.dot(x) + d;
    if (!std::isfinite(dc) || std::abs(dc) <= 1e-12 * (c.norm() * x.norm() + std::abs(d)))
        return R::failure("the DC gain from the reference to output " + std::to_string(output) + " is zero: no prefilter gives it a steady value");
    return 1.0 / dc;
}

Result<Eigen::VectorXd> placeObserverPoles(const LinearSystem& s, const std::vector<std::complex<double>>& desired, int output)
{
    using R = Result<Eigen::VectorXd>;
    if (Status v = s.validate(); !v)
        return R::failure(v.message());
    if (output < 0 || output >= s.outputs())
        return R::failure("the system has no output " + std::to_string(output));
    // eig(A - L C) = eig(A^T - C^T L^T): state feedback for the dual pair.
    auto gain = ackermann(s.A.transpose(), s.C.row(output).transpose(), desired, "observable");
    if (!gain)
        return R::failure(gain.message());
    return Eigen::VectorXd(gain.value().transpose());
}

}  // namespace resonant::control
