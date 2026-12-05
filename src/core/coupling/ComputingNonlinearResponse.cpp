// Nonlinear physical processing (Prompt 37, section 8; REQ-CHAT-20261128-169, RES-PHC-088..093):
// see the header.
#include "coupling/ComputingNonlinearResponse.h"

#include "computing/ComputingDesign.h"
#include "coupling/ComputingNonlinear.h"
#include "optimization/Random.h"
#include "oscillators/Nonlinear.h"
#include "oscillators/NonlinearNetwork.h"
#include "oscillators/NonlinearResponse.h"

#include <Eigen/Dense>

#include <algorithm>
#include <cmath>
#include <complex>
#include <limits>
#include <map>
#include <numbers>
#include <optional>

namespace resonant::coupling {

using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

std::vector<double> linspace(double a, double b, int n)
{
    std::vector<double> v(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i)
        v[static_cast<size_t>(i)] = n == 1 ? a : a + (b - a) * i / (n - 1);
    return v;
}

// A single coordinate with linear springs and dampers and one cubic polynomial element to the
// ground: the Duffing resonator m x'' + c x' + k x + k3 x^3 = F cos(w t) of the harmonic balance.
std::optional<oscillators::DuffingOscillator> asDuffing(const oscillators::NonlinearNetwork& net)
{
    if (net.linear.size() != 1 || net.elements.size() != 1)
        return std::nullopt;
    const auto& e = net.elements.front();
    if (e.kind != "polynomial-stiffness" || e.j != -1)
        return std::nullopt;
    for (const auto& [name, v] : e.parameters)
        if (name != "linear" && name != "cubic" && v != 0.0)
            return std::nullopt;
    oscillators::DuffingOscillator d;
    d.mass = net.linear.M()(0, 0);
    d.damping = net.linear.C()(0, 0);
    d.stiffness = net.linear.K()(0, 0) + (e.parameters.count("linear") ? e.parameters.at("linear") : 0.0);
    d.cubic = e.parameters.count("cubic") ? e.parameters.at("cubic") : 0.0;
    if (!(d.stiffness > 0.0) || d.cubic == 0.0)
        return std::nullopt;
    return d;
}

// The network linearized about a rest state: its linear part with every element's tangent stiffness
// there (an element's own linear coefficient included), and its receptance from one coordinate to another.
oscillators::Network linearizedAbout(const oscillators::NonlinearNetwork& net, const std::vector<double>& x)
{
    oscillators::Network lin = net.linear;
    for (const auto& e : net.elements) {
        const double rel = x[static_cast<size_t>(e.i)] - (e.j >= 0 ? x[static_cast<size_t>(e.j)] : 0.0);
        lin.springs.push_back({e.name + " (tangent)", e.i, e.j, e.tangent(rel)});
    }
    return lin;
}
double receptance(const oscillators::Network& lin, int driven, int observed, double omega)
{
    const Eigen::MatrixXcd D = lin.K().cast<std::complex<double>>() - omega * omega * lin.M().cast<std::complex<double>>() +
                               std::complex<double>(0.0, omega) * lin.C().cast<std::complex<double>>();
    const Eigen::VectorXcd b = Eigen::VectorXcd::Unit(D.rows(), driven);
    return std::abs(D.partialPivLu().solve(b)(observed));
}

// The band of drive frequencies (rad/s) where the harmonic balance has three amplitudes.
std::optional<std::pair<double, double>> threeAmplitudeBand(const oscillators::DuffingOscillator& d, double force, double w0, double w1)
{
    double lo = 0.0, hi = 0.0;
    const int n = 4000;
    for (int i = 0; i <= n; ++i) {
        const double w = w0 + (w1 - w0) * i / n;
        if (oscillators::duffingResponse(d, force, w).size() >= 3) {
            if (lo == 0.0)
                lo = w;
            hi = w;
        }
    }
    if (lo == 0.0)
        return std::nullopt;
    return std::make_pair(lo, hi);
}

json sweepJson(const std::vector<oscillators::SweepPoint>& s, int observe, bool overFrequency)
{
    std::vector<double> axis, amplitude, distortion;
    std::vector<bool> converged;
    for (const auto& p : s) {
        axis.push_back(overFrequency ? p.omega / (2.0 * kPi) : p.force);
        amplitude.push_back(p.amplitude[static_cast<size_t>(observe)]);
        distortion.push_back(p.distortion);
        converged.push_back(p.converged);
    }
    return {{overFrequency ? "frequencyHz" : "drive", axis}, {"amplitude", amplitude}, {"distortion", distortion}, {"converged", converged}};
}

json jumpsJson(const std::vector<oscillators::SweepPoint>& s, int observe, bool overFrequency, const char* name)
{
    json out = json::array();
    for (const auto& j : oscillators::findJumps(s, observe, overFrequency)) {
        const double scale = overFrequency ? 1.0 / (2.0 * kPi) : 1.0;
        out.push_back({{"sweep", name}, {"from", j.fromParameter * scale}, {"to", j.toParameter * scale}, {"amplitudeBefore", j.amplitudeBefore},
                       {"amplitudeAfter", j.amplitudeAfter}});
    }
    return out;
}

}  // namespace

json nonlinearOperations()
{
    auto op = [](const char* id, const char* status, const char* task, const char* implementation, const char* reference, const char* validation) {
        return json{{"operation", id}, {"status", status}, {"task", task}, {"physicalImplementation", implementation}, {"reference", reference},
                    {"validation", validation}};
    };
    return json::array(
        {op("threshold", "implemented", "decide whether a pulse exceeds a level (a one-bit decision)",
            "a bistable (snap-through) element of a polynomial-spring network: the stable state it settles in after a force pulse",
            "a digital threshold at the stated level",
            "the switching force against the double well's 2|k1|/3 sqrt(|k1|/3k3) (ComputingNonlinear, RES-PHC-032); with programmed strips in parallel, "
            "against the same closed form of the material state's linear stiffness (RES-PHC-093)"),
         op("hysteretic-memory", "implemented", "hold a bit set by a positive pulse and reset by a negative one",
            "the same bistable element: each pulse from the state the previous one left", "a digital set-reset register at the stated level",
            "ComputingNonlinear.ABistableElementComputesAThresholdAndHoldsABit (RES-PHC-032)"),
         op("amplitude-dependent frequency response", "characterized", "the response of a nonlinear resonator over frequency at a drive level",
            "a polynomial-spring network driven harmonically: stepped-sine sweeps up and down, jumps and the hysteresis band",
            "the first harmonic balance of a Duffing resonator (every steady amplitude, the three-amplitude band)",
            "the sweeps' jumps against the harmonic-balance band; not an operation: its result depends on the sweep's direction and the state "
            "before, and no digital reference defines a computation with it"),
         op("nonlinear transfer", "characterized", "the output's first harmonic against the drive's amplitude at one frequency",
            "an amplitude sweep up and down: the gain, its departure from the linear gain, the distortion, the jumps",
            "the linear gain of the same network and the harmonic balance", "the linear operating range: the largest drive within the stated tolerance"),
         op("amplitude discrimination by a jump", "not supported",
            "a tone above an amplitude level read as the upper branch of a hardening resonator",
            "the jump of a hardening resonator in its three-amplitude band",
            "none defined", "not offered: the level depends on the frequency and on the state before (hysteresis), so one input has two outputs"),
         op("frequency mixing, harmonic generation as computation", "not supported", "sum and difference tones or harmonics as an output",
            "a quadratic or cubic element generates them", "none defined", "no operation of the catalog uses them; the distortion is reported, not computed with"),
         op("logic gates from coupled bistable elements", "not supported", "Boolean functions of several inputs",
            "coupled snap-through elements", "none defined", "no established model of fan-out, restoration and timing is in the application"),
         op("reservoir or chaotic computing", "not supported", "learned maps on a complex response", "a high-dimensional or chaotic network",
            "none defined", "complexity is not a capability (RES-PHC-035): no training, reference or validation method exists here"),
         op("stochastic resonance", "not supported", "a weak periodic signal detected with the help of noise",
            "a noisy bistable element", "none defined", "no rate model or reference is implemented")});
}

Result<json> nonlinearResponse(const computing::PhysicalComputingDesign& design, std::string_view configuration, const NonlinearResponseOptions& o,
                               JobContext* context)
{
    using R = Result<json>;
    auto model = buildNonlinearModel(design, configuration);
    if (!model)
        return R::failure(model.message());
    const NonlinearModel& m = model.value();
    const oscillators::NonlinearNetwork& net = m.network;
    const size_t in = o.input.empty() ? 0 : static_cast<size_t>(std::find(m.inputs.begin(), m.inputs.end(), o.input) - m.inputs.begin());
    const size_t out = o.output.empty() ? 0 : static_cast<size_t>(std::find(m.outputs.begin(), m.outputs.end(), o.output) - m.outputs.begin());
    if (in >= m.inputs.size() || out >= m.outputs.size())
        return R::failure("the drive's input or the output read is not a channel in use");
    if (m.outputVelocity[out])
        return R::failure("the nonlinear response is read as a displacement");
    if (!(o.linearTolerance > 0.0) || o.points < 5 || o.noiseRms < 0.0)
        return R::failure("the tolerance is positive, the sweep has five points or more and the noise is not negative");
    const int driven = m.inputCoordinate[in], observed = m.outputCoordinate[out], n = net.linear.size();
    // The rest state: the stable equilibrium nearest the origin, and the modes linearized about it.
    double scale = 0.0;
    for (const auto& e : net.elements) {
        const double k1 = e.parameters.count("linear") ? e.parameters.at("linear") : 0.0, k3 = e.parameters.count("cubic") ? e.parameters.at("cubic") : 0.0;
        if (k1 != 0.0 && k3 != 0.0)
            scale = std::max(scale, std::sqrt(std::abs(k1 / k3)));
    }
    if (!(scale > 0.0))
        return R::failure("no polynomial element with a linear and a cubic coefficient: the network has no nonlinear length scale");
    std::vector<std::vector<double>> guesses;
    for (double g : {0.0, -0.5, 0.5, -1.0, 1.0, -1.5, 1.5}) {
        std::vector<double> x(static_cast<size_t>(n), 0.0);
        x[static_cast<size_t>(observed)] = g * scale;
        guesses.push_back(x);
    }
    auto eqs = oscillators::equilibria(net, guesses);
    if (!eqs)
        return R::failure(eqs.message());
    const oscillators::NetworkEquilibrium* rest = nullptr;
    for (const auto& e : eqs.value())
        if (e.analysis.stable && (!rest || std::abs(e.displacement[static_cast<size_t>(observed)]) < std::abs(rest->displacement[static_cast<size_t>(observed)])))
            rest = &e;
    if (!rest)
        return R::failure("the network has no stable rest state to drive from");
    std::vector<double> modes;
    for (const auto& l : rest->analysis.eigenvalues)
        if (l.imag() > 0.0)
            modes.push_back(l.imag() / (2.0 * kPi));
    std::sort(modes.begin(), modes.end());
    if (modes.empty())
        return R::failure("the rest state is overdamped: no resonance to characterize");
    const double f0 = modes.front();
    const double fromHz = o.fromHz > 0.0 ? o.fromHz : 0.6 * f0, toHz = o.toHz > 0.0 ? o.toHz : 1.6 * std::max(f0, modes.back());
    if (!(toHz > fromHz))
        return R::failure("the sweep's range is empty");
    const std::vector<double> omegas = [&] {
        std::vector<double> w;
        for (double f : linspace(fromHz, toHz, o.points))
            w.push_back(2.0 * kPi * f);
        return w;
    }();
    // The network linearized about the rest state: its response per unit drive over the sweep.
    const oscillators::Network linearized = linearizedAbout(net, rest->displacement);
    std::vector<double> linear;
    for (double w : omegas)
        linear.push_back(receptance(linearized, driven, observed, w));
    const double linearPeak = *std::max_element(linear.begin(), linear.end());
    std::vector<double> levels = o.levels;
    if (levels.empty())
        levels = {0.05 * scale / linearPeak, scale / linearPeak};
    std::sort(levels.begin(), levels.end());
    oscillators::SweepOptions so;
    so.coordinate = driven;
    so.steady.stepsPerPeriod = o.stepsPerPeriod;
    so.steady.maximumPeriods = o.maximumPeriods;
    so.steady.observe = observed;
    so.steady.x0 = rest->displacement;
    so.steady.v0.assign(static_cast<size_t>(n), 0.0);
    const auto duffing = asDuffing(net);
    json result = {{"format", "resonant.computing-nonlinear-response"},
                   {"configuration", std::string(configuration)},
                   {"key", m.configurationKey},
                   {"input", m.inputs[in]},
                   {"output", m.outputs[out]},
                   {"units", {{"drive", m.inputUnits[in]}, {"response", m.outputUnits[out]}}},
                   {"rest", {{"displacement", rest->displacement}, {"classification", rest->analysis.classification}}},
                   {"linearizedModesHz", modes},
                   {"scale", scale}};
    // --- the frequency response at each level --------------------------------------------------
    json responses = json::array();
    json widest;
    double widestWidth = 0.0;
    std::vector<oscillators::SweepPoint> topUp;
    for (double level : levels) {
        auto up = oscillators::frequencySweep(net, level, omegas, so, context);
        if (!up)
            return R::failure(up.message());
        std::vector<double> down = omegas;
        std::reverse(down.begin(), down.end());
        auto dn = oscillators::frequencySweep(net, level, down, so, context);
        if (!dn)
            return R::failure(dn.message());
        const auto h = oscillators::hysteresis(up.value(), dn.value(), observed, true);
        json jumps = jumpsJson(up.value(), observed, true, "up");
        for (const auto& j : jumpsJson(dn.value(), observed, true, "down"))
            jumps.push_back(j);
        double peak = 0.0, peakHz = 0.0;
        for (const auto& p : up.value())
            if (p.amplitude[static_cast<size_t>(observed)] > peak) {
                peak = p.amplitude[static_cast<size_t>(observed)];
                peakHz = p.omega / (2.0 * kPi);
            }
        std::vector<double> linearAtLevel;
        for (double a : linear)
            linearAtLevel.push_back(a * level);
        int unsettled = 0;
        for (const auto* s : {&up.value(), &dn.value()})
            for (const auto& p : *s)
                unsettled += !p.converged;
        json r = {{"level", level},
                  {"up", sweepJson(up.value(), observed, true)},
                  {"down", sweepJson(dn.value(), observed, true)},
                  {"linear", linearAtLevel},
                  {"jumps", jumps},
                  {"hysteresis", {{"present", h.present}, {"fromHz", h.low / (2.0 * kPi)}, {"toHz", h.high / (2.0 * kPi)}}},
                  {"peak", {{"frequencyHz", peakHz}, {"amplitude", peak}, {"shift", peakHz / f0}}},
                  {"unsettledPoints", unsettled}};
        // Coupled oscillators: the response peak nearest each linearized mode and each coordinate's share in it.
        if (n >= 2) {
            json modeRows = json::array();
            for (double fm : modes) {
                size_t best = 0;
                double bestDistance = std::numeric_limits<double>::infinity();
                for (size_t k = 1; k + 1 < up.value().size(); ++k) {
                    auto total = [&](size_t q) {
                        double s2 = 0.0;
                        for (double a : up.value()[q].amplitude)
                            s2 += a * a;
                        return s2;
                    };
                    if (total(k) >= total(k - 1) && total(k) >= total(k + 1)) {
                        const double d = std::abs(up.value()[k].omega / (2.0 * kPi) - fm);
                        if (d < bestDistance) {
                            bestDistance = d;
                            best = k;
                        }
                    }
                }
                if (!std::isfinite(bestDistance))
                    continue;
                const auto& p = up.value()[best];
                double s2 = 0.0;
                for (double a : p.amplitude)
                    s2 += a * a;
                std::vector<double> share;
                for (double a : p.amplitude)
                    share.push_back(s2 > 0.0 ? a * a / s2 : 0.0);
                modeRows.push_back({{"linearHz", fm}, {"peakHz", p.omega / (2.0 * kPi)}, {"shift", p.omega / (2.0 * kPi) / fm}, {"share", share}});
            }
            r["modes"] = modeRows;
        }
        if (duffing) {
            // The harmonic balance: every steady amplitude on a fine grid, and its three-amplitude band.
            json hb = json::array();
            for (double w : omegas) {
                json amps = json::array();
                for (const auto& b : oscillators::duffingResponse(*duffing, level, w))
                    amps.push_back({{"amplitude", b.amplitude}, {"stable", b.stable}});
                hb.push_back({{"frequencyHz", w / (2.0 * kPi)}, {"amplitudes", amps}});
            }
            const auto band = threeAmplitudeBand(*duffing, level, omegas.front(), omegas.back());
            r["harmonicBalance"] = {{"model", "m x'' + c x' + k x + k3 x^3 = F cos(w t), first harmonic: [(k - m w^2 + 3/4 k3 A^2)^2 + (c w)^2] A^2 = F^2"},
                                    {"points", hb},
                                    {"threeAmplitudeBand", band ? json{{"fromHz", band->first / (2.0 * kPi)}, {"toHz", band->second / (2.0 * kPi)}} : json()},
                                    {"backboneHzAtPeak", oscillators::duffingBackbone(*duffing, peak) / (2.0 * kPi)}};
        }
        if (h.present && h.high - h.low > widestWidth) {
            widestWidth = h.high - h.low;
            widest = {{"level", level}, {"fromHz", h.low / (2.0 * kPi)}, {"toHz", h.high / (2.0 * kPi)}};
        }
        if (level == levels.back())
            topUp = up.value();
        responses.push_back(r);
    }
    result["frequencyResponse"] = responses;
    // --- the nonlinear transfer at one frequency ------------------------------------------------
    const double fT = o.transferFrequencyHz > 0.0 ? o.transferFrequencyHz : 1.15 * f0;
    const double wT = 2.0 * kPi * fT;
    std::vector<double> drives = o.amplitudes;
    if (drives.empty())
        for (int i = 0; i < 24; ++i)
            drives.push_back(levels.back() * 0.01 * std::pow(300.0, i / 23.0));
    std::sort(drives.begin(), drives.end());
    const double gainLinear = receptance(linearized, driven, observed, wT);
    auto aUp = oscillators::amplitudeSweep(net, wT, drives, so, context);
    if (!aUp)
        return R::failure(aUp.message());
    std::vector<double> drivesDown = drives;
    std::reverse(drivesDown.begin(), drivesDown.end());
    auto aDown = oscillators::amplitudeSweep(net, wT, drivesDown, so, context);
    if (!aDown)
        return R::failure(aDown.message());
    std::vector<double> gain, departure;
    double linearUpTo = 0.0;
    bool within = true;
    for (const auto& p : aUp.value()) {
        const double g = p.amplitude[static_cast<size_t>(observed)] / p.force;
        gain.push_back(g);
        departure.push_back(g / gainLinear - 1.0);
        within = within && std::abs(g / gainLinear - 1.0) <= o.linearTolerance && p.distortion <= o.linearTolerance;
        if (within)
            linearUpTo = p.force;
    }
    json transferJumps = jumpsJson(aUp.value(), observed, false, "up");
    for (const auto& j : jumpsJson(aDown.value(), observed, false, "down"))
        transferJumps.push_back(j);
    const auto ah = oscillators::hysteresis(aUp.value(), aDown.value(), observed, false);
    result["transfer"] = {{"frequencyHz", fT},
                          {"up", sweepJson(aUp.value(), observed, false)},
                          {"down", sweepJson(aDown.value(), observed, false)},
                          {"gain", gain},
                          {"linearGain", gainLinear},
                          {"departureFromLinear", departure},
                          {"jumps", transferJumps},
                          {"hysteresis", {{"present", ah.present}, {"from", ah.low}, {"to", ah.high}}},
                          {"operatingRange",
                           {{"linearUpTo", linearUpTo > 0.0 ? json(linearUpTo) : json()},
                            {"tolerance", o.linearTolerance},
                            {"how", "the largest drive of the rising sweep up to which every point's gain lies within the tolerance of the linear gain and "
                                    "its distortion within the tolerance"}}}};
    // --- initial-condition dependence and noise in the widest hysteresis band ---------------------
    if (!widest.is_null()) {
        const double fC = 0.5 * (widest["fromHz"].get<double>() + widest["toHz"].get<double>()), wC = 2.0 * kPi * fC;
        const double level = widest["level"].get<double>();
        oscillators::HarmonicDrive drive{driven, level, wC};
        oscillators::SteadyOptions st = so.steady;
        auto fromRest = oscillators::steadyState(net, drive, st, context);
        // The upper state: the largest amplitude the harmonic balance gives there, or twice the rest state's.
        double start = 2.0 * (fromRest ? fromRest.value().amplitude[static_cast<size_t>(observed)] : scale);
        if (duffing) {
            const auto roots = oscillators::duffingResponse(*duffing, level, wC);
            if (!roots.empty())
                start = std::max_element(roots.begin(), roots.end(), [](const auto& a, const auto& b) { return a.amplitude < b.amplitude; })->amplitude;
        }
        oscillators::SteadyOptions high = st;
        high.x0 = rest->displacement;
        high.x0[static_cast<size_t>(observed)] += start;
        auto fromHigh = oscillators::steadyState(net, drive, high, context);
        if (!fromRest || !fromHigh)
            return R::failure("the coexistence test did not integrate");
        const double a0 = fromRest.value().amplitude[static_cast<size_t>(observed)], a1 = fromHigh.value().amplitude[static_cast<size_t>(observed)];
        json coexistence = {{"frequencyHz", fC},
                            {"level", level},
                            {"fromRest", {{"amplitude", a0}, {"converged", fromRest.value().converged}}},
                            {"fromLarge", {{"initialDisplacement", start}, {"amplitude", a1}, {"converged", fromHigh.value().converged}}},
                            {"initialConditionDependent", std::abs(a1 - a0) > o.linearTolerance * std::max(a0, a1)},
                            {"stability", "both responses are reached by time integration and hold still over the convergence window: attracting; the "
                                          "unstable response between them is never reached by integration (for a Duffing resonator, the harmonic "
                                          "balance gives it)"}};
        if (o.noiseRms > 0.0 && a1 > a0) {
            // The upper state under force noise for fifty periods, then without it: kept or lost.
            const double dt = 1.0 / (fC * o.stepsPerPeriod);
            const double T = 50.0 / fC;
            int kept = 0;
            std::vector<double> finals;
            for (int trial = 0; trial < o.noiseTrials; ++trial) {
                optimization::Random rng(o.seed + static_cast<std::uint64_t>(trial));
                std::vector<double> noise(static_cast<size_t>(T / dt) + 2);
                for (auto& v : noise)
                    v = o.noiseRms * rng.normal();
                oscillators::NonlinearOptions io;
                io.duration = T;
                io.x0 = fromHigh.value().x;
                io.v0 = fromHigh.value().v;
                io.solver.step = dt;
                io.samples = 10;
                io.force = [&, wC, level](double t) {
                    std::vector<double> f(static_cast<size_t>(n), 0.0);
                    const size_t k = std::min(noise.size() - 1, static_cast<size_t>(std::max(0.0, t / dt)));
                    f[static_cast<size_t>(driven)] = level * std::cos(wC * t) + noise[k];
                    return f;
                };
                auto rec = oscillators::integrate(net, io, context);
                if (!rec)
                    return R::failure("the noise test did not integrate: " + rec.message());
                oscillators::SteadyOptions after = st;
                after.x0.assign(static_cast<size_t>(n), 0.0);
                after.v0.assign(static_cast<size_t>(n), 0.0);
                for (int i = 0; i < n; ++i) {
                    after.x0[static_cast<size_t>(i)] = rec.value().displacement[static_cast<size_t>(i)].back();
                    after.v0[static_cast<size_t>(i)] = rec.value().velocity[static_cast<size_t>(i)].back();
                }
                // The drive resumes at the phase the noise run ended on.
                oscillators::HarmonicDrive shifted = drive;
                auto s = oscillators::steadyState(net, shifted, after, context);
                if (!s)
                    return R::failure(s.message());
                const double a = s.value().amplitude[static_cast<size_t>(observed)];
                finals.push_back(a);
                kept += std::abs(a - a1) < std::abs(a - a0);
            }
            double mean = 0.0, var = 0.0;
            for (double a : finals)
                mean += a / static_cast<double>(finals.size());
            for (double a : finals)
                var += (a - mean) * (a - mean) / std::max<double>(1.0, static_cast<double>(finals.size()) - 1.0);
            coexistence["noise"] = {{"noiseRms", o.noiseRms},
                                    {"trials", o.noiseTrials},
                                    {"keptUpperState", kept},
                                    {"finalAmplitudes", finals},
                                    {"spread", std::sqrt(var)},
                                    {"how", "the upper state driven with seeded white force noise (held over a hundredth of a period) for fifty periods, "
                                            "then without noise until steady: kept when nearer the upper amplitude"}};
        }
        result["coexistence"] = coexistence;
    } else {
        result["coexistence"] = {{"note", "no hysteresis band at the levels swept: one steady response from every state the sweeps tried"}};
    }
    // --- sensitivity: the steady amplitude at the transfer frequency, top level, from rest --------
    if (o.sensitivity) {
        oscillators::HarmonicDrive drive{driven, levels.back(), wT};
        auto base = oscillators::steadyState(net, drive, so.steady, context);
        if (!base)
            return R::failure(base.message());
        const double a0 = base.value().amplitude[static_cast<size_t>(observed)];
        json rows = json::array();
        for (size_t k = 0; k < net.elements.size(); ++k)
            for (const auto& [name, v] : net.elements[k].parameters) {
                if (v == 0.0)
                    continue;
                oscillators::NonlinearNetwork p = net;
                p.elements[k].parameters[name] = 1.01 * v;
                auto s = oscillators::steadyState(p, drive, so.steady, context);
                if (!s)
                    return R::failure(s.message());
                rows.push_back({{"parameter", net.elements[k].name + "." + name},
                                {"normalized", (s.value().amplitude[static_cast<size_t>(observed)] / a0 - 1.0) / 0.01}});
            }
        result["sensitivity"] = {{"quantity", "the steady first-harmonic amplitude at the transfer frequency and the top level, reached from rest"},
                                 {"amplitude", a0},
                                 {"rows", rows},
                                 {"how", "the normalized change (dA / A) / (dp / p) for +1 % of each polynomial coefficient"}};
    }
    // --- deterministic or chaotic ------------------------------------------------------------------
    std::vector<double> x0(static_cast<size_t>(2 * n), 0.0);
    for (int i = 0; i < n; ++i)
        x0[static_cast<size_t>(i)] = rest->displacement[static_cast<size_t>(i)];
    auto lambda = largestLyapunovExponent(net, driven, levels.back(), wT, o.lyapunovPeriods, 50.0, x0);
    if (lambda) {
        const double l = lambda.value();
        json chaos = {{"driveFrequencyHz", fT}, {"level", levels.back()}, {"largestLyapunovExponent", l}};
        if (l > 0.0) {
            chaos["classification"] = "chaotic";
            chaos["predictionHorizon"] = std::log(1e-2 / 1e-8) / l;
            chaos["note"] = "a chaotic response is reported as such; it is not offered as a computational resource";
        } else {
            chaos["classification"] = "deterministic (negative largest Lyapunov exponent: neighbouring states converge)";
        }
        result["chaos"] = chaos;
    } else {
        result["chaos"] = {{"classification", "not evaluated"}, {"reason", lambda.message()}};
    }
    result["operations"] = nonlinearOperations();
    result["record"] = computing::toJson(m.record);
    result["limitations"] = json::array(
        {"lumped masses and polynomial restoring forces: a truncated expansion valid over the displacements it was derived for",
         "stepped-sine sweeps reach only attracting responses; isolated branches are not found",
         "the harmonic balance is a reference for one coordinate with a cubic spring only",
         "internal resonances and nonlinear normal modes beyond the swept peaks are not analysed",
         "noise is white force noise; trial counts are finite and stated"});
    return result;
}

}  // namespace resonant::coupling
