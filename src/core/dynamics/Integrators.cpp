#include "dynamics/Integrators.h"

#include "simulation/Job.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>

namespace resonant::dynamics {

std::string_view toString(Method method)
{
    return method == Method::RungeKutta4 ? "rk4" : "dopri45";
}

Result<Method> methodFromString(std::string_view name)
{
    if (name == "rk4")
        return Method::RungeKutta4;
    if (name == "dopri45")
        return Method::DormandPrince45;
    return Result<Method>::failure("unknown integration method '" + std::string(name) + "' (rk4: Runge-Kutta 4 with a fixed step; dopri45: Dormand-Prince 5(4) with error control)");
}

Status IntegrationOptions::validate() const
{
    if (method == Method::RungeKutta4 && !(step > 0.0))
        return Status::failure("the Runge-Kutta method needs a positive step");
    if (method == Method::DormandPrince45 && (!(relativeTolerance > 0.0) || !(absoluteTolerance > 0.0)))
        return Status::failure("the adaptive method needs positive relative and absolute tolerances");
    if (step < 0.0 || minimumStep < 0.0 || maximumStep < 0.0 || maximumSteps < 1 || !std::isfinite(step + minimumStep + maximumStep))
        return Status::failure("the steps of the integration must be finite and not negative");
    return Status::success();
}

Integrator::Integrator(IntegrationOptions options) : o_(options)
{
    d_.method = o_.method == Method::RungeKutta4 ? "Runge-Kutta 4, fixed step" : "Dormand-Prince 5(4), adaptive step";
    if (o_.method == Method::DormandPrince45) {
        d_.relativeTolerance = o_.relativeTolerance;
        d_.absoluteTolerance = o_.absoluteTolerance;
    }
    h_ = o_.step;
}

void Integrator::rk4(const Rhs& f, double t, Vector& x, double h)
{
    const size_t n = x.size();
    for (int i = 0; i < 4; ++i)
        k_[i].resize(n);
    y_.resize(n);
    f(t, x, k_[0]);
    for (size_t i = 0; i < n; ++i)
        y_[i] = x[i] + 0.5 * h * k_[0][i];
    f(t + 0.5 * h, y_, k_[1]);
    for (size_t i = 0; i < n; ++i)
        y_[i] = x[i] + 0.5 * h * k_[1][i];
    f(t + 0.5 * h, y_, k_[2]);
    for (size_t i = 0; i < n; ++i)
        y_[i] = x[i] + h * k_[2][i];
    f(t + h, y_, k_[3]);
    for (size_t i = 0; i < n; ++i)
        x[i] += h / 6.0 * (k_[0][i] + 2.0 * k_[1][i] + 2.0 * k_[2][i] + k_[3][i]);
    d_.evaluations += 4;
}

Status Integrator::advance(const Rhs& f, double& t, Vector& x, double tEnd)
{
    const auto fail = [&](std::string message) {
        d_.failed = true;
        d_.failure = message;
        return Status::failure(std::move(message));
    };
    if (Status s = o_.validate(); !s)
        return fail(s.message());
    if (!(tEnd > t))
        return fail("the end of an integration interval must lie after its start");
    const auto started = std::chrono::steady_clock::now();
    const auto finish = [&](Status s) {
        d_.runtimeSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
        return s;
    };
    const auto note = [&](double h) {
        d_.smallestStep = d_.steps == 0 ? h : std::min(d_.smallestStep, h);
        d_.largestStep = std::max(d_.largestStep, h);
        ++d_.steps;
    };
    const auto finite = [&] {
        for (double v : x)
            if (!std::isfinite(v))
                return false;
        return true;
    };
    ++d_.restarts;
    const double span = tEnd - t;

    if (o_.method == Method::RungeKutta4) {
        const long count = std::max(1L, static_cast<long>(std::ceil(span / o_.step - 1e-9)));
        if (d_.steps + count > o_.maximumSteps)
            return finish(fail("the integration needs more than the maximum number of steps"));
        const double h = span / static_cast<double>(count), t0 = t;
        for (long s = 0; s < count; ++s) {
            rk4(f, t0 + static_cast<double>(s) * h, x, h);
            note(h);
            if (!finite())
                return finish(fail("the state became non-finite at t = " + std::to_string(t0 + static_cast<double>(s + 1) * h) +
                                   " s: the system diverged or the step is beyond the method's stability limit"));
        }
        t = tEnd;
        return finish(Status::success());
    }

    // Dormand-Prince 5(4).
    static constexpr double c2 = 1.0 / 5, c3 = 3.0 / 10, c4 = 4.0 / 5, c5 = 8.0 / 9;
    static constexpr double a21 = 1.0 / 5, a31 = 3.0 / 40, a32 = 9.0 / 40, a41 = 44.0 / 45, a42 = -56.0 / 15, a43 = 32.0 / 9;
    static constexpr double a51 = 19372.0 / 6561, a52 = -25360.0 / 2187, a53 = 64448.0 / 6561, a54 = -212.0 / 729;
    static constexpr double a61 = 9017.0 / 3168, a62 = -355.0 / 33, a63 = 46732.0 / 5247, a64 = 49.0 / 176, a65 = -5103.0 / 18656;
    static constexpr double b1 = 35.0 / 384, b3 = 500.0 / 1113, b4 = 125.0 / 192, b5 = -2187.0 / 6784, b6 = 11.0 / 84;
    static constexpr double e1 = 71.0 / 57600, e3 = -71.0 / 16695, e4 = 71.0 / 1920, e5 = -17253.0 / 339200, e6 = 22.0 / 525, e7 = -1.0 / 40;
    const size_t n = x.size();
    for (auto& k : k_)
        k.resize(n);
    y_.resize(n);
    const double hMin = o_.minimumStep > 0.0 ? o_.minimumStep : 1e-12 * span;
    const double hMax = o_.maximumStep > 0.0 ? std::min(o_.maximumStep, span) : span;
    double h = h_ > 0.0 ? std::min(h_, hMax) : std::min(hMax, span / 100.0);
    bool warnedStiff = !d_.warnings.empty();
    long rejectedInARow = 0;
    f(t, x, k_[0]);
    ++d_.evaluations;
    while (tEnd - t > 1e-14 * std::max(1.0, std::abs(tEnd))) {
        if (d_.steps >= o_.maximumSteps)
            return finish(fail("the integration needs more than the maximum number of steps"));
        const bool last = std::min(h, hMax) >= tEnd - t;
        const double hs = last ? tEnd - t : std::min(h, hMax);
        for (size_t i = 0; i < n; ++i)
            y_[i] = x[i] + hs * a21 * k_[0][i];
        f(t + c2 * hs, y_, k_[1]);
        for (size_t i = 0; i < n; ++i)
            y_[i] = x[i] + hs * (a31 * k_[0][i] + a32 * k_[1][i]);
        f(t + c3 * hs, y_, k_[2]);
        for (size_t i = 0; i < n; ++i)
            y_[i] = x[i] + hs * (a41 * k_[0][i] + a42 * k_[1][i] + a43 * k_[2][i]);
        f(t + c4 * hs, y_, k_[3]);
        for (size_t i = 0; i < n; ++i)
            y_[i] = x[i] + hs * (a51 * k_[0][i] + a52 * k_[1][i] + a53 * k_[2][i] + a54 * k_[3][i]);
        f(t + c5 * hs, y_, k_[4]);
        for (size_t i = 0; i < n; ++i)
            y_[i] = x[i] + hs * (a61 * k_[0][i] + a62 * k_[1][i] + a63 * k_[2][i] + a64 * k_[3][i] + a65 * k_[4][i]);
        f(t + hs, y_, k_[5]);
        g6_ = y_;
        for (size_t i = 0; i < n; ++i)
            y_[i] = x[i] + hs * (b1 * k_[0][i] + b3 * k_[2][i] + b4 * k_[3][i] + b5 * k_[4][i] + b6 * k_[5][i]);
        f(t + hs, y_, k_[6]);
        d_.evaluations += 6;
        double err = 0.0;
        bool ok = true;
        for (size_t i = 0; i < n; ++i) {
            const double e = hs * (e1 * k_[0][i] + e3 * k_[2][i] + e4 * k_[3][i] + e5 * k_[4][i] + e6 * k_[5][i] + e7 * k_[6][i]);
            const double scale = o_.absoluteTolerance + o_.relativeTolerance * std::max(std::abs(x[i]), std::abs(y_[i]));
            ok = ok && std::isfinite(y_[i]);
            err += (e / scale) * (e / scale);
        }
        err = ok ? std::sqrt(err / static_cast<double>(n)) : std::numeric_limits<double>::infinity();
        if (err <= 1.0) {
            // Stiffness (Hairer and Wanner): an estimate of the dominant eigenvalue from the last
            // two stages, which share their time; h |lambda| near the stability boundary (about
            // 3.3) over many consecutive steps means stability, not accuracy, sets the step.
            double df = 0.0, dy = 0.0;
            for (size_t i = 0; i < n; ++i) {
                df += (k_[6][i] - k_[5][i]) * (k_[6][i] - k_[5][i]);
                dy += (y_[i] - g6_[i]) * (y_[i] - g6_[i]);
            }
            stiffSteps_ = dy > 0.0 && hs * std::sqrt(df / dy) > 3.0 ? stiffSteps_ + 1 : 0;
            if (stiffSteps_ >= 15 && !warnedStiff) {
                warnedStiff = true;
                d_.warnings.push_back("the step is limited by stability, not accuracy, near t = " + std::to_string(t) +
                                      " s: the system is stiff for this explicit method (no implicit method is available)");
            }
            t = last ? tEnd : t + hs;
            x = y_;
            k_[0] = k_[6];  // first same as last
            note(hs);
            rejectedInARow = 0;
            const double grow = err > 0.0 ? std::min(5.0, 0.9 * std::pow(err, -0.2)) : 5.0;
            // The last step of an interval is cut to its end: that does not shrink the proposal.
            h = last ? std::max(h, hs * grow) : hs * grow;
            if (o_.maximumStep > 0.0)
                h = std::min(h, o_.maximumStep);
        } else {
            ++d_.rejected;
            ++rejectedInARow;
            const double shrink = std::isfinite(err) ? std::max(0.1, 0.9 * std::pow(err, -0.2)) : 0.1;
            h = hs * shrink;
            if (h < hMin)
                return finish(fail("the adaptive step fell below its minimum at t = " + std::to_string(t) +
                                   " s: the system is stiff or singular there (no implicit method is available)"));
            if (rejectedInARow >= 8 && !warnedStiff) {
                warnedStiff = true;
                d_.warnings.push_back("the adaptive step was rejected repeatedly near t = " + std::to_string(t) +
                                      " s: the system is stiff or not smooth there");
            }
        }
    }
    h_ = h;
    return finish(Status::success());
}

Result<Trajectory> integrate(const Rhs& f, const Vector& x0, const std::vector<double>& times, const IntegrationOptions& options, JobContext* context)
{
    using R = Result<Trajectory>;
    if (times.empty())
        return R::failure("an integration needs at least its initial time");
    Integrator integrator(options);
    Trajectory out;
    Vector x = x0;
    double t = times.front();
    out.time.push_back(t);
    out.state.push_back(x);
    for (size_t i = 1; i < times.size(); ++i) {
        if (context && context->cancelRequested())
            return R::failure("cancelled");
        if (Status s = integrator.advance(f, t, x, times[i]); !s)
            return R::failure(s.message());
        out.time.push_back(t);
        out.state.push_back(x);
        if (context && i % 64 == 0)
            context->reportProgress(static_cast<double>(i) / static_cast<double>(times.size()));
    }
    out.diagnostics = integrator.diagnostics();
    return out;
}

Result<ConvergenceStudy> stepConvergence(const std::function<Result<std::vector<double>>(double)>& run, const std::vector<std::string>& names, double step,
                                         int levels, double tolerance)
{
    using R = Result<ConvergenceStudy>;
    if (!(step > 0.0) || levels < 2 || levels > 8 || !(tolerance > 0.0))
        return R::failure("a step-convergence study needs a positive step, two to eight levels and a positive tolerance");
    ConvergenceStudy out;
    out.tolerance = tolerance;
    out.quantities.resize(names.size());
    for (size_t q = 0; q < names.size(); ++q)
        out.quantities[q].name = names[q];
    double h = step;
    for (int l = 0; l < levels; ++l, h *= 0.5) {
        auto values = run(h);
        if (!values)
            return R::failure("the run at the step " + std::to_string(h) + " s failed: " + values.message());
        if (values.value().size() != names.size())
            return R::failure("a run of the convergence study returned a different number of quantities than were named");
        out.steps.push_back(h);
        for (size_t q = 0; q < names.size(); ++q)
            out.quantities[q].values.push_back(values.value()[q]);
    }
    out.converged = true;
    for (auto& q : out.quantities) {
        const size_t n = q.values.size();
        const double fine = q.values[n - 1], d1 = std::abs(fine - q.values[n - 2]);
        q.estimatedError = d1;
        q.relativeChange = d1 / std::max(std::abs(fine), 1e-300);
        q.observedOrder = std::numeric_limits<double>::quiet_NaN();
        if (n >= 3) {
            const double d0 = std::abs(q.values[n - 2] - q.values[n - 3]);
            if (d1 > 0.0 && d0 > 0.0)
                q.observedOrder = std::log2(d0 / d1);
        }
        q.converged = q.relativeChange <= tolerance;
        out.converged = out.converged && q.converged;
    }
    return out;
}

}  // namespace resonant::dynamics
