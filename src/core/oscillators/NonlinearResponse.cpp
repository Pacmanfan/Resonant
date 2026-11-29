#include "oscillators/NonlinearResponse.h"

#include "simulation/Job.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace resonant::oscillators {

namespace {

constexpr double kPi = 3.14159265358979323846;

SweepPoint pointOf(const SteadyState& s, double omega, double force)
{
    SweepPoint p;
    p.omega = omega;
    p.force = force;
    p.amplitude = s.amplitude;
    p.phase = s.phase;
    p.peak = s.peak;
    p.distortion = s.distortion;
    p.suppliedPower = s.suppliedPower;
    p.converged = s.converged;
    p.periods = s.periods;
    return p;
}

Result<std::vector<SweepPoint>> sweep(const NonlinearNetwork& net, const std::vector<double>& omegas, const std::vector<double>& forces, const SweepOptions& o,
                                      JobContext* context)
{
    using R = Result<std::vector<SweepPoint>>;
    if (omegas.empty())
        return R::failure("a sweep needs at least one point");
    std::vector<SweepPoint> out;
    SteadyOptions steady = o.steady;
    for (size_t i = 0; i < omegas.size(); ++i) {
        if (context && context->cancelRequested())
            return R::failure("cancelled");
        auto s = steadyState(net, {o.coordinate, forces[i], omegas[i]}, steady, nullptr);
        if (!s)
            return R::failure("at the sweep point " + std::to_string(i + 1) + " (" + std::to_string(omegas[i]) + " rad/s, force " + std::to_string(forces[i]) +
                              "): " + s.message());
        out.push_back(pointOf(s.value(), omegas[i], forces[i]));
        steady.x0 = s.value().x;  // the next point continues from this state
        steady.v0 = s.value().v;
        if (context)
            context->reportProgress(static_cast<double>(i + 1) / static_cast<double>(omegas.size()));
    }
    return out;
}

double parameterOf(const SweepPoint& p, bool overFrequency)
{
    return overFrequency ? p.omega : p.force;
}

struct Harmonic {
    double amplitude = 0.0, phase = 0.0, peak = 0.0;
};
// The first harmonic of one state over one period from a point of a periodic response.
Harmonic harmonicOf(const dynamics::Rhs& f, const dynamics::Vector& state, double period, int steps, int observe)
{
    dynamics::IntegrationOptions o;
    o.step = period / steps;
    dynamics::Integrator integrator(o);
    dynamics::Vector y = state;
    double c = 0.0, s = 0.0;
    Harmonic h;
    for (int k = 0; k < steps; ++k) {
        const double phase = 2.0 * kPi * k / steps, x = y[static_cast<size_t>(observe)];
        c += x * std::cos(phase);
        s += x * std::sin(phase);
        h.peak = std::max(h.peak, std::abs(x));
        double t = k * o.step;
        if (!integrator.advance(f, t, y, (k + 1) * o.step))
            break;
    }
    h.amplitude = 2.0 * std::hypot(c, s) / steps;
    h.phase = std::atan2(s, c);
    return h;
}

Result<ResponseCurve> curve(const NonlinearNetwork& net, bool overFrequency, double fixed, double from, double to, const CurveOptions& o, JobContext* context)
{
    using R = Result<ResponseCurve>;
    if (Status valid = net.validate(); !valid)
        return R::failure(valid.message());
    const int n = net.linear.size();
    const int observe = o.observe < 0 ? o.coordinate : o.observe;
    if (o.coordinate < 0 || o.coordinate >= n || observe >= n)
        return R::failure("the driven or observed coordinate does not exist");
    if (!(from > 0.0) && overFrequency)
        return R::failure("a frequency range starts above zero");
    if (overFrequency ? !(to > 0.0) || !(fixed >= 0.0) : !(fixed > 0.0) || from < 0.0 || to < 0.0)
        return R::failure("a response curve needs positive frequencies and non-negative forces");
    if (from == to)
        return R::failure("a response curve needs a range of non-zero width");
    const auto omegaAt = [&](double p) { return overFrequency ? p : fixed; };
    const auto forceAt = [&](double p) { return overFrequency ? fixed : p; };
    const int coordinate = o.coordinate;
    const auto family = [&](double p) { return drivenField(net, {coordinate, forceAt(p), omegaAt(p)}).value(); };
    const auto period = [&](double p) { return 2.0 * kPi / omegaAt(p); };

    // The start: the response time integration reaches from rest.
    SteadyOptions so;
    so.stepsPerPeriod = std::max(200, o.stepsPerPeriod / 2);
    auto start = steadyState(net, {o.coordinate, forceAt(from), omegaAt(from)}, so, context);
    if (!start)
        return R::failure("no response at the start of the range: " + start.message());
    dynamics::Vector x0 = start.value().x;
    x0.insert(x0.end(), start.value().v.begin(), start.value().v.end());

    // The sizes of the states: the largest linear amplitude over the range (a finite one),
    // or the start's own.
    double size = 0.0;
    for (double a : start.value().peak)
        size = std::max(size, a);
    {
        std::vector<double> omegas;
        std::vector<double> amplitudes;
        for (int i = 0; i <= 200; ++i) {
            const double p = from + (to - from) * i / 200.0;
            auto la = linearAmplitude(net, o.coordinate, observe, forceAt(p), {omegaAt(p)});
            if (la && std::isfinite(la.value()[0]))
                size = std::max(size, la.value()[0]);
        }
    }
    if (!(size > 0.0))
        size = 1.0;
    const double omegaScale = overFrequency ? 0.5 * (from + to) : fixed;
    dynamics::ContinuationOptions co;
    co.from = from;
    co.to = to;
    co.maximumStep = o.maximumStep;
    co.step = std::min(0.002, o.maximumStep);
    co.maximumPoints = o.maximumPoints;
    co.shooting.stepsPerPeriod = o.stepsPerPeriod;
    co.shooting.tolerance = 1e-9;
    co.stateScale.assign(static_cast<size_t>(2 * n), size);
    for (int i = 0; i < n; ++i)
        co.stateScale[static_cast<size_t>(n + i)] = size * omegaScale;
    auto branch = dynamics::continuePeriodicOrbits(family, period, x0, co, context);
    if (!branch)
        return R::failure(branch.message());

    ResponseCurve out;
    out.complete = branch.value().complete;
    out.stopped = branch.value().stopped;
    for (const auto& p : branch.value().points) {
        const Harmonic h = harmonicOf(family(p.parameter), p.state, period(p.parameter), o.stepsPerPeriod, observe);
        out.points.push_back({omegaAt(p.parameter), forceAt(p.parameter), h.amplitude, h.phase, h.peak, p.stable, p.largestMultiplier});
    }
    for (const auto& b : branch.value().bifurcations) {
        const Harmonic h = harmonicOf(family(b.parameter), b.state, period(b.parameter), o.stepsPerPeriod, observe);
        out.bifurcations.push_back({b.kind, omegaAt(b.parameter), forceAt(b.parameter), h.amplitude, b.evidence});
    }
    return out;
}

}  // namespace

Result<std::vector<SweepPoint>> frequencySweep(const NonlinearNetwork& net, double force, const std::vector<double>& omegas, const SweepOptions& o, JobContext* context)
{
    return sweep(net, omegas, std::vector<double>(omegas.size(), force), o, context);
}

Result<std::vector<SweepPoint>> amplitudeSweep(const NonlinearNetwork& net, double omega, const std::vector<double>& forces, const SweepOptions& o, JobContext* context)
{
    return sweep(net, std::vector<double>(forces.size(), omega), forces, o, context);
}

std::vector<Jump> findJumps(const std::vector<SweepPoint>& s, int coordinate, bool overFrequency, double ratio)
{
    std::vector<Jump> out;
    const size_t c = static_cast<size_t>(coordinate);
    const auto step = [&](size_t i) { return std::abs(s[i + 1].amplitude[c] - s[i].amplitude[c]); };
    for (size_t i = 0; i + 1 < s.size(); ++i) {
        const double a = s[i].amplitude[c], b = s[i + 1].amplitude[c];
        const double lo = std::min(a, b), hi = std::max(a, b);
        if (!(lo > 0.0) || hi / lo < ratio)
            continue;
        double neighbours = 0.0;
        if (i > 0)
            neighbours = std::max(neighbours, step(i - 1));
        if (i + 2 < s.size())
            neighbours = std::max(neighbours, step(i + 1));
        if (step(i) > 4.0 * neighbours)
            out.push_back({i, parameterOf(s[i], overFrequency), parameterOf(s[i + 1], overFrequency), a, b});
    }
    return out;
}

Hysteresis hysteresis(const std::vector<SweepPoint>& up, const std::vector<SweepPoint>& down, int coordinate, bool overFrequency, double tolerance)
{
    Hysteresis h;
    const size_t c = static_cast<size_t>(coordinate);
    std::map<double, std::pair<double, double>> both;  // parameter -> (up, down)
    std::map<double, double> ups;
    for (const auto& p : up)
        ups[parameterOf(p, overFrequency)] = p.amplitude[c];
    for (const auto& p : down) {
        const auto it = ups.find(parameterOf(p, overFrequency));
        if (it != ups.end())
            both[it->first] = {it->second, p.amplitude[c]};
    }
    double previousParameter = 0.0, previousDifference = 0.0;
    bool first = true;
    for (const auto& [parameter, a] : both) {
        const double difference = std::abs(a.first - a.second);
        if (difference > tolerance * std::max(a.first, a.second)) {
            if (!h.present)
                h.low = parameter;
            h.high = parameter;
            h.present = true;
        }
        if (!first)
            h.area += 0.5 * (difference + previousDifference) * (parameter - previousParameter);
        previousParameter = parameter;
        previousDifference = difference;
        first = false;
    }
    return h;
}

Result<std::vector<double>> linearAmplitude(const NonlinearNetwork& net, int driven, int observed, double force, const std::vector<double>& omegas)
{
    using R = Result<std::vector<double>>;
    const int n = net.linear.size();
    if (driven < 0 || driven >= n || observed < 0 || observed >= n)
        return R::failure("the driven or observed coordinate does not exist");
    std::vector<std::complex<double>> f(static_cast<size_t>(n), 0.0);
    f[static_cast<size_t>(driven)] = force;
    std::vector<double> hz;
    for (double w : omegas)
        hz.push_back(w / (2.0 * kPi));
    auto points = drivenResponse(net.linear, f, hz);
    if (!points)
        return R::failure(points.message());
    std::vector<double> out;
    for (const auto& p : points.value())
        out.push_back(std::abs(p.displacement[static_cast<size_t>(observed)]));
    return out;
}

Result<ResponseCurve> frequencyResponseCurve(const NonlinearNetwork& net, double force, double omegaFrom, double omegaTo, const CurveOptions& o, JobContext* context)
{
    return curve(net, true, force, omegaFrom, omegaTo, o, context);
}

Result<ResponseCurve> forceResponseCurve(const NonlinearNetwork& net, double omega, double forceFrom, double forceTo, const CurveOptions& o, JobContext* context)
{
    return curve(net, false, omega, forceFrom, forceTo, o, context);
}

Result<std::vector<NetworkEquilibrium>> equilibria(const NonlinearNetwork& net, const std::vector<std::vector<double>>& guesses)
{
    using R = Result<std::vector<NetworkEquilibrium>>;
    auto built = stateModel(net);
    if (!built)
        return R::failure(built.message());
    const dynamics::StateModel model = built.take();
    const size_t n = static_cast<size_t>(net.linear.size());
    const dynamics::Vector none(model.inputs.size(), 0.0);
    const dynamics::Field field = [&](const dynamics::Vector& x, dynamics::Vector& dx) { model.derivative(0.0, x, none, dx); };
    std::vector<NetworkEquilibrium> out;
    for (const auto& g : guesses) {
        if (g.size() != n)
            return R::failure("an equilibrium guess needs one displacement per coordinate");
        dynamics::Vector x = g;
        x.resize(2 * n, 0.0);
        auto e = dynamics::findEquilibrium(field, x);
        if (!e)
            continue;  // this guess reaches none; the others may
        NetworkEquilibrium ne;
        ne.displacement.assign(e.value().state.begin(), e.value().state.begin() + static_cast<long>(n));
        bool known = false;
        for (const auto& other : out) {
            double d = 0.0, size = 0.0;
            for (size_t i = 0; i < n; ++i) {
                d = std::max(d, std::abs(other.displacement[i] - ne.displacement[i]));
                size = std::max(size, std::abs(ne.displacement[i]));
            }
            known = known || d <= 1e-6 * std::max(1.0, size);
        }
        if (known)
            continue;
        dynamics::Vector y;
        model.output(0.0, e.value().state, none, y);
        ne.potential = y[3 * n];  // the stored energy, after the displacements, speeds and accelerations: at rest all of it is potential
        ne.analysis = e.take();
        out.push_back(std::move(ne));
    }
    if (out.empty())
        return R::failure("no equilibrium was reached from the given guesses");
    std::sort(out.begin(), out.end(), [](const NetworkEquilibrium& a, const NetworkEquilibrium& b) { return a.displacement < b.displacement; });
    return out;
}

}  // namespace resonant::oscillators
