#include "control/LinearSystem.h"

#include <Eigen/Eigenvalues>

#include <algorithm>
#include <cmath>
#include <limits>

namespace resonant::control {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kInf = std::numeric_limits<double>::infinity();
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

bool finite(const dynamics::Vector& v)
{
    return std::all_of(v.begin(), v.end(), [](double x) { return std::isfinite(x); });
}

// The perturbation of one variable for a central difference: the cube root of the rounding
// unit balances the truncation error h^2 f'''/6 against the rounding error eps |f| / h.
double differenceStep(double value)
{
    return std::cbrt(std::numeric_limits<double>::epsilon()) * std::max(1.0, std::abs(value));
}

RankTest rankOfKalmanMatrix(const Eigen::MatrixXd& a, const Eigen::MatrixXd& b, double relativeTolerance)
{
    // [b, a b, ..., a^(n-1) b]: its column space is the reachable subspace.
    RankTest r;
    const int n = static_cast<int>(a.rows()), m = static_cast<int>(b.cols());
    r.order = n;
    r.conditionNumber = kInf;
    if (m == 0) {
        r.singularValues.assign(static_cast<size_t>(n), 0.0);
        return r;
    }
    // The rank is that of any similar pair (T^-1 a T, T^-1 b). A diagonal T that balances the
    // row and column sums of a (Parlett and Reinsch) removes the disparity of the states'
    // units - a displacement and a velocity of a mode at 3000 rad/s differ by that factor -
    // and the division by |a| the disparity of the powers of a.
    Eigen::MatrixXd as = a, bs = b;
    for (int sweep = 0; sweep < 60; ++sweep) {
        bool changed = false;
        for (int i = 0; i < n; ++i) {
            const double column = as.col(i).cwiseAbs().sum() - std::abs(as(i, i)), row = as.row(i).cwiseAbs().sum() - std::abs(as(i, i));
            if (!(column > 0.0) || !(row > 0.0))
                continue;
            const double f = std::sqrt(row / column);
            if (std::abs(f - 1.0) < 0.05)
                continue;
            as.col(i) *= f;
            as.row(i) /= f;
            bs.row(i) /= f;
            changed = true;
        }
        if (!changed)
            break;
    }
    if (const double scale = as.norm(); scale > 0.0)
        as /= scale;
    Eigen::MatrixXd k(n, n * m);
    Eigen::MatrixXd block = bs;
    for (int i = 0; i < n; ++i) {
        k.block(0, i * m, n, m) = block;
        block = as * block;
    }
    const Eigen::JacobiSVD<Eigen::MatrixXd> svd(k);
    const Eigen::VectorXd sv = svd.singularValues();
    for (int i = 0; i < sv.size(); ++i)
        r.singularValues.push_back(sv(i));
    const double largest = sv.size() > 0 ? sv(0) : 0.0;
    for (int i = 0; i < sv.size(); ++i)
        if (largest > 0.0 && sv(i) > relativeTolerance * largest)
            ++r.rank;
    r.full = r.rank == n;
    const double smallest = sv.size() > 0 ? sv(sv.size() - 1) : 0.0;
    r.conditionNumber = smallest > 0.0 ? largest / smallest : kInf;
    return r;
}

double wrapDegrees(double degrees)  // into (-180, 180]
{
    double d = std::fmod(degrees, 360.0);
    if (d > 180.0)
        d -= 360.0;
    if (d <= -180.0)
        d += 360.0;
    return d;
}

}  // namespace

Status LinearSystem::validate() const
{
    const Eigen::Index n = A.rows();
    if (n < 1 || A.cols() != n)
        return Status::failure("the state matrix A must be square with at least one state");
    if (B.size() != 0 && B.rows() != n)
        return Status::failure("the input matrix B must have one row per state");
    if (C.size() != 0 && C.cols() != n)
        return Status::failure("the output matrix C must have one column per state");
    if (D.size() != 0 && (D.rows() != C.rows() || D.cols() != B.cols()))
        return Status::failure("the feedthrough matrix D must be outputs x inputs (or empty for zero)");
    if (!A.allFinite() || !B.allFinite() || !C.allFinite() || !D.allFinite())
        return Status::failure("a linear system's matrices must be finite");
    if (!std::isfinite(sampleTime) || sampleTime < 0.0)
        return Status::failure("the sample time must be >= 0 (0: continuous)");
    if (!stateNames.empty() && static_cast<Eigen::Index>(stateNames.size()) != n)
        return Status::failure("the state names do not match the number of states");
    if (!inputNames.empty() && static_cast<Eigen::Index>(inputNames.size()) != B.cols())
        return Status::failure("the input names do not match the number of inputs");
    if (!outputNames.empty() && static_cast<Eigen::Index>(outputNames.size()) != C.rows())
        return Status::failure("the output names do not match the number of outputs");
    return Status::success();
}

Result<Linearization> linearize(const dynamics::StateModel& model, const dynamics::Vector& x0, const dynamics::Vector& u0, double time)
{
    using R = Result<Linearization>;
    if (!model.derivative)
        return R::failure("the state model '" + model.id + "' has no derivative");
    if (model.states.empty())
        return R::failure("the state model '" + model.id + "' has no states");
    if (x0.size() != model.states.size())
        return R::failure("the operating state has " + std::to_string(x0.size()) + " entries, the model " + std::to_string(model.states.size()) + " states");
    if (u0.size() != model.inputs.size())
        return R::failure("the operating input has " + std::to_string(u0.size()) + " entries, the model " + std::to_string(model.inputs.size()) + " inputs");
    if (!finite(x0) || !finite(u0) || !std::isfinite(time))
        return R::failure("the operating point must be finite");
    const bool hasOutputs = !model.outputs.empty() && static_cast<bool>(model.output);
    const int n = static_cast<int>(x0.size()), m = static_cast<int>(u0.size()), p = hasOutputs ? static_cast<int>(model.outputs.size()) : 0;

    dynamics::Vector f0;
    model.derivative(time, x0, u0, f0);
    if (static_cast<int>(f0.size()) != n || !finite(f0))
        return R::failure("the state model '" + model.id + "' does not return a finite derivative at the operating point");

    Linearization lin;
    LinearSystem& s = lin.system;
    s.A = Eigen::MatrixXd::Zero(n, n);
    s.B = Eigen::MatrixXd::Zero(n, m);
    s.C = Eigen::MatrixXd::Zero(p, n);
    s.D = Eigen::MatrixXd::Zero(p, m);
    for (const dynamics::Variable& v : model.states)
        s.stateNames.push_back(v.name);
    for (const dynamics::Variable& v : model.inputs)
        s.inputNames.push_back(v.name);
    if (hasOutputs)
        for (const dynamics::Variable& v : model.outputs)
            s.outputNames.push_back(v.name);

    // One column of the Jacobians per perturbed variable: (f(+h) - f(-h)) / 2h and the same for g.
    dynamics::Vector x = x0, u = u0, fp, fm, gp, gm;
    Status failure = Status::success();
    const auto column = [&](double& variable, Eigen::MatrixXd& df, Eigen::MatrixXd& dg, int col) {
        const double centre = variable, h = differenceStep(centre);
        variable = centre + h;
        model.derivative(time, x, u, fp);
        if (hasOutputs)
            model.output(time, x, u, gp);
        variable = centre - h;
        model.derivative(time, x, u, fm);
        if (hasOutputs)
            model.output(time, x, u, gm);
        variable = centre;
        if (static_cast<int>(fp.size()) != n || static_cast<int>(fm.size()) != n || !finite(fp) || !finite(fm) ||
            (hasOutputs && (static_cast<int>(gp.size()) != p || static_cast<int>(gm.size()) != p || !finite(gp) || !finite(gm)))) {
            failure = Status::failure("the state model '" + model.id + "' is not finite in a neighbourhood of the operating point");
            return;
        }
        for (int i = 0; i < n; ++i)
            df(i, col) = (fp[static_cast<size_t>(i)] - fm[static_cast<size_t>(i)]) / (2.0 * h);
        for (int i = 0; i < p; ++i)
            dg(i, col) = (gp[static_cast<size_t>(i)] - gm[static_cast<size_t>(i)]) / (2.0 * h);
    };
    for (int j = 0; j < n && failure; ++j)
        column(x[static_cast<size_t>(j)], s.A, s.C, j);
    for (int j = 0; j < m && failure; ++j)
        column(u[static_cast<size_t>(j)], s.B, s.D, j);
    if (!failure)
        return R::failure(failure.message());

    double r2 = 0.0, x2 = 0.0, u2 = 0.0;
    for (double v : f0)
        r2 += v * v;
    for (double v : x0)
        x2 += v * v;
    for (double v : u0)
        u2 += v * v;
    lin.residual = std::sqrt(r2);
    lin.equilibrium = lin.residual <= 1e-9 * (1.0 + s.A.norm() * std::sqrt(x2) + s.B.norm() * std::sqrt(u2));
    lin.scope = lin.equilibrium
                    ? "local: the linearization of '" + model.id + "' about an equilibrium; it describes small deviations from that operating point only"
                    : "local: the linearization of '" + model.id + "' about a point that is NOT an equilibrium (|f(x0, u0)| = " + std::to_string(lin.residual) +
                          "); it describes small deviations from a reference that itself moves";
    return lin;
}

Eigen::MatrixXd matrixExponential(const Eigen::MatrixXd& m)
{
    const Eigen::Index n = m.rows();
    if (n == 0 || m.cols() != n)
        return Eigen::MatrixXd();
    if (!m.allFinite())
        return Eigen::MatrixXd::Constant(n, n, kNaN);
    const double norm = m.cwiseAbs().rowwise().sum().maxCoeff();  // the maximum row sum
    int squarings = 0;
    if (norm > 0.5)
        squarings = static_cast<int>(std::ceil(std::log2(norm / 0.5)));
    const Eigen::MatrixXd a = m / std::ldexp(1.0, squarings);
    // |a| <= 1/2: the term of degree k is at most 0.5^k / k!, below the rounding unit from k = 14 on.
    Eigen::MatrixXd sum = Eigen::MatrixXd::Identity(n, n), term = Eigen::MatrixXd::Identity(n, n);
    for (int k = 1; k <= 24; ++k) {
        term = term * a / static_cast<double>(k);
        sum += term;
        if (term.cwiseAbs().maxCoeff() <= 1e-18 * sum.cwiseAbs().maxCoeff())
            break;
    }
    for (int i = 0; i < squarings; ++i)
        sum = sum * sum;
    return sum;
}

Result<LinearSystem> discretize(const LinearSystem& continuous, double sampleTime)
{
    using R = Result<LinearSystem>;
    if (Status s = continuous.validate(); !s)
        return R::failure(s.message());
    if (continuous.discrete())
        return R::failure("the system is already discrete");
    if (!std::isfinite(sampleTime) || sampleTime <= 0.0)
        return R::failure("the sample time of a discretization must be > 0");
    const int n = continuous.order(), m = continuous.inputs();
    Eigen::MatrixXd augmented = Eigen::MatrixXd::Zero(n + m, n + m);
    augmented.topLeftCorner(n, n) = continuous.A * sampleTime;
    if (m > 0)
        augmented.topRightCorner(n, m) = continuous.B * sampleTime;
    const Eigen::MatrixXd e = matrixExponential(augmented);
    if (!e.allFinite())
        return R::failure("the matrix exponential of the system over the sample time is not finite");
    LinearSystem d = continuous;
    d.A = e.topLeftCorner(n, n);
    d.B = e.topRightCorner(n, m);
    d.sampleTime = sampleTime;
    return d;
}

RankTest controllability(const LinearSystem& s, double relativeTolerance)
{
    if (!s.validate())
        return RankTest{};
    return rankOfKalmanMatrix(s.A, s.B, relativeTolerance);
}

RankTest observability(const LinearSystem& s, double relativeTolerance)
{
    if (!s.validate())
        return RankTest{};
    // The dual pair: (A, C) is observable exactly when (A^T, C^T) is controllable.
    return rankOfKalmanMatrix(s.A.transpose(), s.C.size() == 0 ? Eigen::MatrixXd(s.A.rows(), 0) : Eigen::MatrixXd(s.C.transpose()), relativeTolerance);
}

std::vector<std::complex<double>> poles(const LinearSystem& s)
{
    std::vector<std::complex<double>> p;
    if (s.A.rows() < 1 || s.A.rows() != s.A.cols() || !s.A.allFinite())
        return p;
    const Eigen::EigenSolver<Eigen::MatrixXd> solver(s.A, false);
    for (Eigen::Index i = 0; i < solver.eigenvalues().size(); ++i)
        p.push_back(solver.eigenvalues()(i));
    return p;
}

bool stable(const LinearSystem& s)
{
    const std::vector<std::complex<double>> p = poles(s);
    if (p.empty())
        return false;
    for (const std::complex<double>& pole : p)
        if (s.discrete() ? !(std::abs(pole) < 1.0) : !(pole.real() < 0.0))
            return false;
    return true;
}

std::complex<double> frequencyResponse(const LinearSystem& s, double omega, int input, int output)
{
    const std::complex<double> nan(kNaN, kNaN);
    if (!s.validate() || input < 0 || input >= s.inputs() || output < 0 || output >= s.outputs() || !std::isfinite(omega))
        return nan;
    const int n = s.order();
    const std::complex<double> p = s.discrete() ? std::polar(1.0, omega * s.sampleTime) : std::complex<double>(0.0, omega);
    const Eigen::MatrixXcd m = p * Eigen::MatrixXcd::Identity(n, n) - s.A.cast<std::complex<double>>();
    const Eigen::VectorXcd x = m.partialPivLu().solve(s.B.col(input).cast<std::complex<double>>());
    const std::complex<double> g = (s.C.row(output).cast<std::complex<double>>() * x)(0) + s.feedthrough(output, input);
    return g;
}

Margins stabilityMargins(const std::function<std::complex<double>(double omega)>& loop, double omegaMin, double omegaMax, int points)
{
    Margins m;
    m.scope = "margins of the LINEAR loop transfer function between " + std::to_string(omegaMin) + " and " + std::to_string(omegaMax) +
              " rad/s; saturation, rate limits and every other nonlinearity of the real loop are not in them";
    if (!loop || !(omegaMin > 0.0) || !(omegaMax > omegaMin) || !std::isfinite(omegaMax) || points < 2) {
        m.reason = "the margins need a loop function, 0 < omegaMin < omegaMax and at least two grid points";
        m.gainMargin = m.gainMarginDb = m.phaseMarginDeg = m.delayMargin = m.phaseCrossover = m.gainCrossover = kNaN;
        return m;
    }
    m.valid = true;
    m.gainMargin = m.gainMarginDb = m.phaseMarginDeg = m.delayMargin = kInf;

    const double ratio = std::log(omegaMax / omegaMin) / static_cast<double>(points - 1);
    std::vector<double> w(static_cast<size_t>(points));
    std::vector<std::complex<double>> l(static_cast<size_t>(points));
    for (int i = 0; i < points; ++i) {
        w[static_cast<size_t>(i)] = i == points - 1 ? omegaMax : omegaMin * std::exp(ratio * i);
        l[static_cast<size_t>(i)] = loop(w[static_cast<size_t>(i)]);
    }
    // A root of `value` between two frequencies of opposite sign, by bisection in log(omega).
    const auto bisect = [&](double lo, double hi, const std::function<double(std::complex<double>)>& value) {
        bool positiveLo = value(loop(lo)) > 0.0;
        for (int it = 0; it < 80; ++it) {
            const double mid = std::sqrt(lo * hi);
            if (!(mid > lo) || !(mid < hi))
                break;
            if ((value(loop(mid)) > 0.0) == positiveLo)
                lo = mid;
            else
                hi = mid;
        }
        return std::sqrt(lo * hi);
    };
    const auto gainValue = [](std::complex<double> v) { return std::abs(v) - 1.0; };
    const auto imagValue = [](std::complex<double> v) { return v.imag(); };
    bool delayDefined = true;
    for (size_t i = 1; i < w.size(); ++i) {
        const std::complex<double> a = l[i - 1], b = l[i];
        if (!std::isfinite(a.real()) || !std::isfinite(a.imag()) || !std::isfinite(b.real()) || !std::isfinite(b.imag()))
            continue;
        if ((gainValue(a) > 0.0) != (gainValue(b) > 0.0)) {
            const double wc = bisect(w[i - 1], w[i], gainValue);
            const double pm = wrapDegrees(180.0 + std::arg(loop(wc)) * 180.0 / kPi);
            m.gainCrossovers.push_back(wc);
            if (!m.hasGainCrossover || pm < m.phaseMarginDeg) {
                m.phaseMarginDeg = pm;
                m.gainCrossover = wc;
            }
            m.hasGainCrossover = true;
            if (pm > 0.0)
                m.delayMargin = std::min(m.delayMargin, pm * kPi / 180.0 / wc);
            else
                delayDefined = false;
        }
        if ((imagValue(a) > 0.0) != (imagValue(b) > 0.0)) {
            const double wc = bisect(w[i - 1], w[i], imagValue);
            const std::complex<double> v = loop(wc);
            // The negative real axis, crossed continuously: a sign change of Im L through a
            // pole on the imaginary axis (|L| unbounded) is not a crossover.
            if (v.real() < 0.0 && std::abs(v.imag()) <= 1e-6 * std::abs(v)) {
                const double gm = 1.0 / std::abs(v);
                m.phaseCrossovers.push_back(wc);
                if (!m.hasPhaseCrossover || gm < m.gainMargin) {
                    m.gainMargin = gm;
                    m.phaseCrossover = wc;
                }
                m.hasPhaseCrossover = true;
            }
        }
    }
    if (!delayDefined)
        m.delayMargin = 0.0;
    m.gainMarginDb = m.hasPhaseCrossover ? 20.0 * std::log10(m.gainMargin) : kInf;
    return m;
}

}  // namespace resonant::control
