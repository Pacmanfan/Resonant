#include "dynamics/Stability.h"

#include "simulation/Job.h"

#include <Eigen/Eigenvalues>
#include <Eigen/LU>

#include <algorithm>
#include <cmath>
#include <limits>
#include <sstream>

namespace resonant::dynamics {

namespace {

Eigen::VectorXd toEigen(const Vector& v)
{
    return Eigen::Map<const Eigen::VectorXd>(v.data(), static_cast<Eigen::Index>(v.size()));
}

std::vector<std::complex<double>> eigenvaluesOf(const Eigen::MatrixXd& m)
{
    const Eigen::VectorXcd ev = Eigen::EigenSolver<Eigen::MatrixXd>(m, false).eigenvalues();
    std::vector<std::complex<double>> out(ev.data(), ev.data() + ev.size());
    std::sort(out.begin(), out.end(), [](const std::complex<double>& a, const std::complex<double>& b) {
        return a.real() != b.real() ? a.real() > b.real() : a.imag() > b.imag();
    });
    return out;
}

// The state after one period from t = 0 (Runge-Kutta 4 at a fixed number of steps).
Result<Vector> flow(const Rhs& f, const Vector& x, double period, int steps)
{
    IntegrationOptions o;
    o.step = period / steps;
    Integrator integrator(o);
    Vector y = x;
    double t = 0.0;
    if (Status s = integrator.advance(f, t, y, period); !s)
        return Result<Vector>::failure(s.message());
    return y;
}

Result<Eigen::MatrixXd> monodromyOf(const Rhs& f, const Vector& x, double period, const ShootingOptions& o)
{
    const size_t n = x.size();
    Eigen::MatrixXd m(static_cast<Eigen::Index>(n), static_cast<Eigen::Index>(n));
    for (size_t j = 0; j < n; ++j) {
        const double h = o.differenceStep * std::max(1.0, std::abs(x[j]));
        Vector plus = x, minus = x;
        plus[j] += h;
        minus[j] -= h;
        auto a = flow(f, plus, period, o.stepsPerPeriod), b = flow(f, minus, period, o.stepsPerPeriod);
        if (!a || !b)
            return Result<Eigen::MatrixXd>::failure(a ? b.message() : a.message());
        m.col(static_cast<Eigen::Index>(j)) = (toEigen(a.value()) - toEigen(b.value())) / (2.0 * h);
    }
    return m;
}

double norm(const Vector& v)
{
    double s = 0.0;
    for (double x : v)
        s += x * x;
    return std::sqrt(s);
}

void describeMultipliers(PeriodicOrbit& orbit, bool autonomous)
{
    orbit.multipliers = eigenvaluesOf(orbit.monodromy);
    std::vector<std::complex<double>> m = orbit.multipliers;
    if (autonomous && !m.empty()) {
        // The trivial multiplier 1 (a shift along the orbit) is the one closest to +1.
        const auto trivial = std::min_element(m.begin(), m.end(), [](const std::complex<double>& a, const std::complex<double>& b) {
            return std::abs(a - 1.0) < std::abs(b - 1.0);
        });
        m.erase(trivial);
    }
    orbit.largestMultiplier = 0.0;
    std::complex<double> leading = 0.0;
    for (const auto& mu : m)
        if (std::abs(mu) > orbit.largestMultiplier) {
            orbit.largestMultiplier = std::abs(mu);
            leading = mu;
        }
    orbit.stable = orbit.largestMultiplier < 1.0;
    orbit.leading = std::abs(leading.imag()) > 1e-8 * std::max(1.0, std::abs(leading)) ? "complex" : leading.real() >= 0.0 ? "real-positive" : "real-negative";
}

std::string text(double v)
{
    std::ostringstream s;
    s.precision(6);
    s << v;
    return s.str();
}

}  // namespace

Eigen::MatrixXd jacobian(const Field& f, const Vector& x, double relativeStep)
{
    const size_t n = x.size();
    Eigen::MatrixXd j(static_cast<Eigen::Index>(n), static_cast<Eigen::Index>(n));
    Vector plus, minus, fp, fm;
    for (size_t k = 0; k < n; ++k) {
        const double h = relativeStep * std::max(1.0, std::abs(x[k]));
        plus = x;
        minus = x;
        plus[k] += h;
        minus[k] -= h;
        f(plus, fp);
        f(minus, fm);
        for (size_t i = 0; i < n; ++i)
            j(static_cast<Eigen::Index>(i), static_cast<Eigen::Index>(k)) = (fp[i] - fm[i]) / (2.0 * h);
    }
    return j;
}

Equilibrium classifyEquilibrium(const Field& f, const Vector& x, double zeroTolerance)
{
    Equilibrium e;
    e.state = x;
    Vector fx;
    f(x, fx);
    e.residual = norm(fx);
    e.eigenvalues = eigenvaluesOf(jacobian(f, x));
    double scale = 0.0;
    for (const auto& ev : e.eigenvalues)
        scale = std::max(scale, std::abs(ev));
    const double zero = zeroTolerance * std::max(1.0, scale);
    int positive = 0, negative = 0, marginal = 0;
    bool oscillatory = false;
    for (const auto& ev : e.eigenvalues) {
        if (std::abs(ev.real()) <= zero)
            ++marginal;
        else if (ev.real() > 0.0)
            ++positive;
        else
            ++negative;
        oscillatory = oscillatory || std::abs(ev.imag()) > zero;
    }
    e.hyperbolic = marginal == 0;
    e.stable = positive == 0 && marginal == 0;
    if (!e.hyperbolic)
        e.classification = positive > 0 ? "unstable (with a non-hyperbolic direction)" : "inconclusive (non-hyperbolic): the linearization does not decide stability";
    else if (positive > 0 && negative > 0)
        e.classification = "saddle";
    else if (positive > 0)
        e.classification = oscillatory ? "unstable focus" : "unstable node";
    else
        e.classification = oscillatory ? "stable focus" : "stable node";
    return e;
}

Result<Equilibrium> findEquilibrium(const Field& f, const Vector& guess, double tolerance, int maximumIterations)
{
    using R = Result<Equilibrium>;
    if (guess.empty())
        return R::failure("an equilibrium needs a state to start from");
    Vector x = guess, fx;
    f(x, fx);
    if (fx.size() != x.size())
        return R::failure("the field returns a different number of derivatives than there are states");
    int it = 0;
    for (; it < maximumIterations; ++it) {
        const double r = norm(fx);
        if (!std::isfinite(r))
            return R::failure("the field is not finite near the equilibrium guess");
        if (r <= tolerance * std::max(1.0, norm(x)))
            break;
        const Eigen::MatrixXd j = jacobian(f, x);
        Eigen::FullPivLU<Eigen::MatrixXd> lu(j);
        if (!lu.isInvertible())
            return R::failure("the Jacobian is singular at the iterate: the equilibrium is not isolated there (a bifurcation point, or a neutral direction)");
        const Eigen::VectorXd dx = lu.solve(-toEigen(fx));
        // Damped: halve the step until the residual decreases.
        double damping = 1.0;
        Vector trial, ft;
        for (int k = 0; k < 12; ++k, damping *= 0.5) {
            trial = x;
            for (size_t i = 0; i < x.size(); ++i)
                trial[i] += damping * dx(static_cast<Eigen::Index>(i));
            f(trial, ft);
            if (norm(ft) < r)
                break;
        }
        x = trial;
        fx = ft;
    }
    if (norm(fx) > tolerance * std::max(1.0, norm(x)))
        return R::failure("Newton's method did not reach an equilibrium from this guess (residual " + text(norm(fx)) + ")");
    Equilibrium e = classifyEquilibrium(f, x);
    e.iterations = it;
    return e;
}

Result<EquilibriumPath> followEquilibrium(const std::function<Field(double)>& family, const Vector& guess, const std::vector<double>& parameters)
{
    using R = Result<EquilibriumPath>;
    EquilibriumPath out;
    Vector x = guess;
    for (double p : parameters) {
        auto e = findEquilibrium(family(p), x);
        if (!e)
            return R::failure("at the parameter " + text(p) + ": " + e.message());
        x = e.value().state;
        out.parameter.push_back(p);
        out.equilibria.push_back(e.take());
    }
    for (size_t i = 1; i < out.equilibria.size(); ++i) {
        // Eigenvalues are sorted by real part: the first is the rightmost.
        const auto &a = out.equilibria[i - 1].eigenvalues.front(), &b = out.equilibria[i].eigenvalues.front();
        if ((a.real() < 0.0) == (b.real() < 0.0))
            continue;
        StabilityChange c;
        c.parameter = out.parameter[i - 1] + (out.parameter[i] - out.parameter[i - 1]) * (-a.real()) / (b.real() - a.real());
        const auto& crossing = a.real() > 0.0 ? a : b;  // the eigenvalue on the unstable side
        const bool complexPair = std::abs(crossing.imag()) > 1e-7 * std::max(1.0, std::abs(crossing));
        c.kind = complexPair ? "hopf" : "real-eigenvalue";
        c.frequency = complexPair ? std::abs(crossing.imag()) : 0.0;
        c.evidence = "the rightmost eigenvalue's real part goes from " + text(a.real()) + " at " + text(out.parameter[i - 1]) + " to " + text(b.real()) + " at " +
                     text(out.parameter[i]) +
                     (complexPair ? " with the imaginary part " + text(crossing.imag()) + " rad/s: a complex pair crosses the imaginary axis"
                                  : " with no imaginary part: a real eigenvalue crosses zero (fold, transcritical or pitchfork: not decided by this analysis)");
        out.changes.push_back(std::move(c));
    }
    return out;
}

PeriodicOrbit floquet(const Rhs& f, const Vector& onOrbit, double period, const ShootingOptions& o)
{
    PeriodicOrbit orbit;
    orbit.state = onOrbit;
    orbit.period = period;
    auto end = flow(f, onOrbit, period, o.stepsPerPeriod);
    auto m = monodromyOf(f, onOrbit, period, o);
    if (!end || !m) {
        orbit.residual = std::numeric_limits<double>::infinity();
        return orbit;
    }
    Vector r = end.value();
    for (size_t i = 0; i < r.size(); ++i)
        r[i] -= onOrbit[i];
    orbit.residual = norm(r);
    orbit.monodromy = m.take();
    describeMultipliers(orbit, false);
    return orbit;
}

Result<PeriodicOrbit> periodicOrbit(const Rhs& f, const Vector& guess, double period, const ShootingOptions& o)
{
    using R = Result<PeriodicOrbit>;
    if (guess.empty() || !(period > 0.0) || o.stepsPerPeriod < 16)
        return R::failure("a periodic response needs a starting state, a positive period and at least 16 steps per period");
    Vector x = guess;
    const size_t n = x.size();
    int it = 0;
    double residual = 0.0;
    for (;; ++it) {
        auto end = flow(f, x, period, o.stepsPerPeriod);
        if (!end)
            return R::failure(end.message());
        Eigen::VectorXd r = toEigen(end.value()) - toEigen(x);
        residual = r.norm();
        if (residual <= o.tolerance * std::max(1.0, norm(x)))
            break;
        if (it >= o.maximumIterations)
            return R::failure("shooting did not converge to a periodic response from this guess (residual " + text(residual) + ")");
        auto m = monodromyOf(f, x, period, o);
        if (!m)
            return R::failure(m.message());
        Eigen::FullPivLU<Eigen::MatrixXd> lu(m.value() - Eigen::MatrixXd::Identity(static_cast<Eigen::Index>(n), static_cast<Eigen::Index>(n)));
        if (!lu.isInvertible())
            return R::failure("the shooting equations are singular at the iterate: a multiplier is +1 there (a fold or a branch point of the periodic responses)");
        const Eigen::VectorXd dx = lu.solve(-r);
        double damping = 1.0;
        Vector trial;
        for (int k = 0; k < 10; ++k, damping *= 0.5) {
            trial = x;
            for (size_t i = 0; i < n; ++i)
                trial[i] += damping * dx(static_cast<Eigen::Index>(i));
            auto te = flow(f, trial, period, o.stepsPerPeriod);
            if (te && (toEigen(te.value()) - toEigen(trial)).norm() < residual)
                break;
        }
        x = trial;
    }
    PeriodicOrbit orbit = floquet(f, x, period, o);
    orbit.iterations = it;
    if (!std::isfinite(orbit.residual))
        return R::failure("the flow about the periodic response could not be integrated");
    return orbit;
}

Result<PeriodicOrbit> limitCycle(const Field& field, const Vector& guess, double periodGuess, const ShootingOptions& o)
{
    using R = Result<PeriodicOrbit>;
    if (guess.empty() || !(periodGuess > 0.0) || o.stepsPerPeriod < 16)
        return R::failure("a limit cycle needs a starting state, a positive period guess and at least 16 steps per period");
    const Rhs f = [&field](double, const Vector& x, Vector& dx) { field(x, dx); };
    const size_t n = guess.size();
    Vector x = guess, fref;
    field(guess, fref);
    if (norm(fref) == 0.0)
        return R::failure("the starting state of a limit cycle is an equilibrium: start on the cycle");
    const Eigen::VectorXd phase = toEigen(fref) / norm(fref), reference = toEigen(guess);
    double period = periodGuess, residual = 0.0;
    int it = 0;
    for (;; ++it) {
        auto end = flow(f, x, period, o.stepsPerPeriod);
        if (!end)
            return R::failure(end.message());
        Eigen::VectorXd r(static_cast<Eigen::Index>(n + 1));
        r.head(static_cast<Eigen::Index>(n)) = toEigen(end.value()) - toEigen(x);
        r(static_cast<Eigen::Index>(n)) = phase.dot(toEigen(x) - reference);  // stay on the section through the guess
        residual = r.norm();
        if (residual <= o.tolerance * std::max(1.0, norm(x)))
            break;
        if (it >= o.maximumIterations)
            return R::failure("shooting did not converge to a limit cycle from this guess (residual " + text(residual) + ")");
        auto m = monodromyOf(f, x, period, o);
        if (!m)
            return R::failure(m.message());
        Vector fEnd;
        field(end.value(), fEnd);
        Eigen::MatrixXd j = Eigen::MatrixXd::Zero(static_cast<Eigen::Index>(n + 1), static_cast<Eigen::Index>(n + 1));
        j.topLeftCorner(static_cast<Eigen::Index>(n), static_cast<Eigen::Index>(n)) =
            m.value() - Eigen::MatrixXd::Identity(static_cast<Eigen::Index>(n), static_cast<Eigen::Index>(n));
        j.topRightCorner(static_cast<Eigen::Index>(n), 1) = toEigen(fEnd);  // d flow / d period
        j.bottomLeftCorner(1, static_cast<Eigen::Index>(n)) = phase.transpose();
        Eigen::FullPivLU<Eigen::MatrixXd> lu(j);
        if (!lu.isInvertible())
            return R::failure("the limit-cycle equations are singular at the iterate");
        const Eigen::VectorXd dz = lu.solve(-r);
        double damping = 1.0;
        // Keep the period positive and the step moderate.
        while (period + damping * dz(static_cast<Eigen::Index>(n)) <= 0.2 * period && damping > 1e-3)
            damping *= 0.5;
        for (size_t i = 0; i < n; ++i)
            x[i] += damping * dz(static_cast<Eigen::Index>(i));
        period += damping * dz(static_cast<Eigen::Index>(n));
    }
    PeriodicOrbit orbit;
    orbit.state = x;
    orbit.period = period;
    orbit.residual = residual;
    orbit.iterations = it;
    auto m = monodromyOf(f, x, period, o);
    if (!m)
        return R::failure(m.message());
    orbit.monodromy = m.take();
    describeMultipliers(orbit, true);
    // A "cycle" of zero size is an equilibrium the iteration collapsed onto.
    Vector fx;
    field(x, fx);
    if (norm(fx) * period <= 1e-6 * std::max(1.0, norm(x)))
        return R::failure("the iteration collapsed onto an equilibrium: no limit cycle was found from this guess");
    return orbit;
}

Result<Branch> continuePeriodicOrbits(const std::function<Rhs(double)>& family, const std::function<double(double)>& period, const Vector& start,
                                      const ContinuationOptions& o, JobContext* context)
{
    using R = Result<Branch>;
    const Eigen::Index n = static_cast<Eigen::Index>(start.size());
    if (n < 1 || o.from == o.to || !std::isfinite(o.from + o.to))
        return R::failure("a continuation needs a starting state and a parameter range of non-zero width");
    if (!o.stateScale.empty() && static_cast<Eigen::Index>(o.stateScale.size()) != n)
        return R::failure("the state scale of a continuation needs one value per state");
    if (!(o.minimumStep > 0.0) || !(o.maximumStep >= o.minimumStep) || o.maximumPoints < 2)
        return R::failure("a continuation needs 0 < minimumStep <= maximumStep and at least two points");
    Eigen::VectorXd sx = Eigen::VectorXd::Ones(n);
    for (Eigen::Index i = 0; i < n; ++i)
        if (!o.stateScale.empty()) {
            if (!(o.stateScale[static_cast<size_t>(i)] > 0.0))
                return R::failure("the state scales of a continuation must be positive");
            sx(i) = o.stateScale[static_cast<size_t>(i)];
        }
    const double span = o.to - o.from;
    // z = (x / sx, mu) with the parameter = from + mu (to - from).
    const auto parameterOf = [&](const Eigen::VectorXd& z) { return o.from + z(n) * span; };
    const auto stateOf = [&](const Eigen::VectorXd& z) {
        Vector x(static_cast<size_t>(n));
        for (Eigen::Index i = 0; i < n; ++i)
            x[static_cast<size_t>(i)] = z(i) * sx(i);
        return x;
    };
    struct Evaluation {
        Eigen::VectorXd g;        // scaled residual
        Eigen::MatrixXd j;        // n x (n + 1), scaled
        Eigen::MatrixXd monodromy;
    };
    const auto residual = [&](const Eigen::VectorXd& z) -> Result<Eigen::VectorXd> {
        const double p = parameterOf(z);
        const Vector x = stateOf(z);
        auto end = flow(family(p), x, period(p), o.shooting.stepsPerPeriod);
        if (!end)
            return Result<Eigen::VectorXd>::failure(end.message());
        return Eigen::VectorXd(((toEigen(end.value()) - toEigen(x)).array() / sx.array()).matrix());
    };
    const auto evaluate = [&](const Eigen::VectorXd& z) -> Result<Evaluation> {
        Evaluation e;
        auto g = residual(z);
        if (!g)
            return Result<Evaluation>::failure(g.message());
        e.g = g.take();
        const double p = parameterOf(z);
        auto m = monodromyOf(family(p), stateOf(z), period(p), o.shooting);
        if (!m)
            return Result<Evaluation>::failure(m.message());
        e.monodromy = m.take();
        e.j.resize(n, n + 1);
        for (Eigen::Index i = 0; i < n; ++i)
            for (Eigen::Index k = 0; k < n; ++k)
                e.j(i, k) = (e.monodromy(i, k) - (i == k ? 1.0 : 0.0)) * sx(k) / sx(i);
        const double dmu = 1e-6;
        Eigen::VectorXd zp = z, zm = z;
        zp(n) += dmu;
        zm(n) -= dmu;
        auto gp = residual(zp), gm = residual(zm);
        if (!gp || !gm)
            return Result<Evaluation>::failure(gp ? gm.message() : gp.message());
        e.j.col(n) = (gp.value() - gm.value()) / (2.0 * dmu);
        return e;
    };
    const auto tangentOf = [&](const Evaluation& e, const Eigen::VectorXd& previous) -> Result<Eigen::VectorXd> {
        Eigen::FullPivLU<Eigen::MatrixXd> lu(e.j);
        const Eigen::MatrixXd kernel = lu.kernel();
        if (kernel.cols() != 1)
            return Result<Eigen::VectorXd>::failure("the branch is not a simple curve here (the continuation equations have a kernel of dimension " +
                                                    std::to_string(kernel.cols()) + "): a branch point; branch switching is not provided");
        Eigen::VectorXd t = kernel.col(0).normalized();
        if (t.dot(previous) < 0.0)
            t = -t;
        return t;
    };
    // Newton on [G(z); tangent . (z - predicted)] = 0.
    struct Corrected {
        Eigen::VectorXd z;
        Evaluation e;
        int iterations = 0;
    };
    const auto correct = [&](const Eigen::VectorXd& predicted, const Eigen::VectorXd& tangent) -> Result<Corrected> {
        Corrected c;
        c.z = predicted;
        for (int it = 0; it < 10; ++it) {
            auto e = evaluate(c.z);
            if (!e)
                return Result<Corrected>::failure(e.message());
            c.e = e.take();
            c.iterations = it;
            if (c.e.g.norm() <= o.shooting.tolerance * std::max(1.0, c.z.head(n).norm()))
                return c;
            Eigen::MatrixXd a(n + 1, n + 1);
            a.topRows(n) = c.e.j;
            a.bottomRows(1) = tangent.transpose();
            Eigen::VectorXd b(n + 1);
            b.head(n) = -c.e.g;
            b(n) = -tangent.dot(c.z - predicted);
            Eigen::FullPivLU<Eigen::MatrixXd> lu(a);
            if (!lu.isInvertible())
                return Result<Corrected>::failure("singular corrector");
            c.z += lu.solve(b);
            if (!c.z.allFinite())
                return Result<Corrected>::failure("the corrector diverged");
        }
        return Result<Corrected>::failure("the corrector did not converge");
    };
    const auto pointOf = [&](const Corrected& c) {
        PeriodicOrbit orbit;
        orbit.monodromy = c.e.monodromy;
        describeMultipliers(orbit, false);
        BranchPoint p;
        p.parameter = parameterOf(c.z);
        p.state = stateOf(c.z);
        p.period = period(p.parameter);
        p.multipliers = orbit.multipliers;
        p.largestMultiplier = orbit.largestMultiplier;
        p.stable = orbit.stable;
        return p;
    };

    // The first point: the periodic response at `from`.
    auto first = periodicOrbit(family(o.from), start, period(o.from), o.shooting);
    if (!first)
        return R::failure("no periodic response at the start of the range: " + first.message());
    Corrected current;
    current.z.resize(n + 1);
    for (Eigen::Index i = 0; i < n; ++i)
        current.z(i) = first.value().state[static_cast<size_t>(i)] / sx(i);
    current.z(n) = 0.0;
    {
        auto e = evaluate(current.z);
        if (!e)
            return R::failure(e.message());
        current.e = e.take();
    }
    Eigen::VectorXd forward = Eigen::VectorXd::Zero(n + 1);
    forward(n) = 1.0;  // start towards `to`
    auto t0 = tangentOf(current.e, forward);
    if (!t0)
        return R::failure(t0.message());
    Eigen::VectorXd tangent = t0.take();

    Branch out;
    out.points.push_back(pointOf(current));
    double ds = o.step > 0.0 ? o.step : 0.005;
    ds = std::clamp(ds, o.minimumStep, o.maximumStep);

    // The smallest real multiplier (period doubling watches it pass -1).
    const auto smallestReal = [](const BranchPoint& p) {
        double v = std::numeric_limits<double>::infinity();
        for (const auto& mu : p.multipliers)
            if (std::abs(mu.imag()) <= 1e-8 * std::max(1.0, std::abs(mu)))
                v = std::min(v, mu.real());
        return v;
    };
    const auto largestReal = [](const BranchPoint& p) {
        double v = -std::numeric_limits<double>::infinity();
        for (const auto& mu : p.multipliers)
            if (std::abs(mu.imag()) <= 1e-8 * std::max(1.0, std::abs(mu)))
                v = std::max(v, mu.real());
        return v;
    };
    const auto largestComplex = [](const BranchPoint& p) {
        double v = 0.0;
        for (const auto& mu : p.multipliers)
            if (std::abs(mu.imag()) > 1e-8 * std::max(1.0, std::abs(mu)))
                v = std::max(v, std::abs(mu));
        return v;
    };

    while (static_cast<int>(out.points.size()) < o.maximumPoints) {
        if (context && context->cancelRequested())
            return R::failure("cancelled");
        const Eigen::VectorXd predicted = current.z + ds * tangent;
        auto next = correct(predicted, tangent);
        if (!next || next.value().iterations > 6) {
            ds *= 0.5;
            if (ds < o.minimumStep) {
                out.stopped = "the continuation step fell below its minimum at the parameter " + text(parameterOf(current.z)) + ": " +
                              (next ? std::string("slow convergence") : next.message());
                return out;
            }
            continue;
        }
        auto nt = tangentOf(next.value().e, tangent);
        if (!nt) {
            out.stopped = nt.message();
            return out;
        }
        const Eigen::VectorXd nextTangent = nt.take();
        const BranchPoint a = out.points.back(), b = pointOf(next.value());

        // A fold: the branch turns back in the parameter between the two points.
        if (tangent(n) * nextTangent(n) < 0.0) {
            // Bisection on the arclength from the current point for the zero of d parameter / d arclength.
            double lo = 0.0, hi = ds;
            Eigen::VectorXd zFold = next.value().z;
            for (int k = 0; k < 30; ++k) {
                const double mid = 0.5 * (lo + hi);
                auto c = correct(current.z + mid * tangent, tangent);
                if (!c)
                    break;
                auto tm = tangentOf(c.value().e, tangent);
                if (!tm)
                    break;
                zFold = c.value().z;
                if (tm.value()(n) * tangent(n) > 0.0)
                    lo = mid;
                else
                    hi = mid;
            }
            Bifurcation fold;
            fold.parameter = parameterOf(zFold);
            fold.state = stateOf(zFold);
            const double before = largestReal(a), after = largestReal(b);
            const bool crossed = a.stable != b.stable && std::isfinite(before) && std::isfinite(after) && (before - 1.0) * (after - 1.0) < 0.0;
            fold.kind = crossed ? "saddle-node" : "turning-point";
            fold.evidence = "the branch turns back in the parameter (d parameter / d arclength changes sign)" +
                            (crossed ? " and the largest real Floquet multiplier goes from " + text(before) + " to " + text(after) + " through +1: the response " +
                                           (a.stable ? "loses" : "regains") + " stability"
                                     : std::string("; no real multiplier was seen to cross +1 between the two neighbouring points, so the fold is not classified as a saddle-node"));
            out.bifurcations.push_back(std::move(fold));
        } else if (a.stable != b.stable || (smallestReal(a) + 1.0) * (smallestReal(b) + 1.0) < 0.0) {
            const double sa = smallestReal(a), sb = smallestReal(b);
            const double ca = largestComplex(a), cb = largestComplex(b);
            const double ra = largestReal(a), rb = largestReal(b);
            Bifurcation bif;
            const auto interpolate = [&](double va, double vb, double level) {
                const double w = (level - va) / (vb - va);
                bif.parameter = a.parameter + w * (b.parameter - a.parameter);
                bif.state = a.state;
                for (size_t i = 0; i < bif.state.size(); ++i)
                    bif.state[i] += w * (b.state[i] - a.state[i]);
            };
            if (std::isfinite(sa) && std::isfinite(sb) && (sa + 1.0) * (sb + 1.0) < 0.0) {
                bif.kind = "period-doubling";
                interpolate(sa, sb, -1.0);
                bif.evidence = "a real Floquet multiplier goes from " + text(sa) + " to " + text(sb) + " through -1: a response of twice the period is born (not followed)";
            } else if ((ca - 1.0) * (cb - 1.0) < 0.0 && ca > 0.0 && cb > 0.0) {
                bif.kind = "neimark-sacker";
                interpolate(ca, cb, 1.0);
                bif.evidence = "a complex pair of Floquet multipliers goes from the magnitude " + text(ca) + " to " + text(cb) +
                               " through the unit circle: a quasi-periodic response is born (not followed)";
            } else if (std::isfinite(ra) && std::isfinite(rb) && (ra - 1.0) * (rb - 1.0) < 0.0) {
                bif.kind = "multiplier-through-plus-one";
                interpolate(ra, rb, 1.0);
                bif.evidence = "a real Floquet multiplier goes from " + text(ra) + " to " + text(rb) +
                               " through +1 without a turning point: a symmetry-breaking (pitchfork) or transcritical bifurcation; the emerging branches are not followed";
            }
            if (!bif.kind.empty())
                out.bifurcations.push_back(std::move(bif));
        }

        if (b.parameter < std::min(o.from, o.to) - 1e-12 * std::abs(span) || b.parameter > std::max(o.from, o.to) + 1e-12 * std::abs(span)) {
            const bool end = (b.parameter - o.to) * span >= 0.0;
            out.complete = end;
            if (!end)
                out.stopped = "the branch came back to the start of the parameter range (it does not reach the other end)";
            return out;
        }
        out.points.push_back(b);
        current = next.take();
        tangent = nextTangent;
        if (current.iterations <= 2)
            ds = std::min(o.maximumStep, 1.5 * ds);
        else if (current.iterations >= 5)
            ds = std::max(o.minimumStep, 0.7 * ds);
        if (context && out.points.size() % 32 == 0)
            context->reportProgress(std::clamp(std::abs(current.z(n)), 0.0, 1.0));
    }
    out.stopped = "the maximum number of points was reached at the parameter " + text(parameterOf(current.z));
    return out;
}

}  // namespace resonant::dynamics
