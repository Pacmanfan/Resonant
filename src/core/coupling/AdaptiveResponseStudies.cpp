// The nonlinear resonance study kinds (REQ-CHAT-20261128-124, RES-ADS-007..009):
// nonlinear-frequency-sweep, nonlinear-amplitude-sweep and stability.
//
//   {"kind": "nonlinear-frequency-sweep", "model": {...}, "coordinate", "observe", "force",
//    "frequencyHz": {"from", "to", "points"}, "sweeps": ["up", "down"], "branch": true,
//    "tolerance", "maximumPeriods", "stepsPerPeriod"}
//   {"kind": "nonlinear-amplitude-sweep", "model": {...}, "coordinate", "observe", "frequencyHz",
//    "force": {"from", "to", "points"}, "sweeps": ["up", "down"], "branch": true, ...}
//   {"kind": "stability", "model": {...}, "guesses": [[x1, x2, ...], ...]}
#include "coupling/AdaptiveStudySupport.h"

#include "oscillators/NonlinearResponse.h"
#include "simulation/Job.h"

#include <algorithm>
#include <cmath>

namespace resonant::coupling::adaptive {

using nlohmann::json;
using RJ = Result<json>;

namespace {

constexpr double kTwoPi = 6.28318530717958647692;

struct SweepStudy {
    bool overFrequency = true;
    oscillators::NonlinearNetwork network;
    int coordinate = 0, observe = 0;
    double fixed = 0.0;            // the force (frequency sweep) or the frequency in Hz (amplitude sweep)
    double from = 0.0, to = 0.0;   // Hz, or force
    int points = 0;
    bool up = true, down = true, branch = true;
    double tolerance = 1e-5;
    int maximumPeriods = 4000, stepsPerPeriod = 200;
    double escape = 0.0;
    json normalized;
};

Result<SweepStudy> parseSweep(const json& study, bool overFrequency)
{
    using R = Result<SweepStudy>;
    const char* kind = overFrequency ? "nonlinear-frequency-sweep" : "nonlinear-amplitude-sweep";
    const char* swept = overFrequency ? "frequencyHz" : "force";
    const char* held = overFrequency ? "force" : "frequencyHz";
    try {
        onlyKeys(study, {"kind", "name", "id", "model", "coordinate", "observe", "force", "frequencyHz", "sweeps", "branch", "tolerance", "maximumPeriods",
                         "stepsPerPeriod", "escapeDisplacement"},
                 "a sweep study");
        SweepStudy s;
        s.overFrequency = overFrequency;
        if (!study.contains("model"))
            return R::failure("a sweep study needs a model");
        auto net = nonlinearNetworkFromJson(study.at("model"));
        if (!net)
            return R::failure(net.message());
        s.network = net.take();
        s.coordinate = study.contains("coordinate") ? coordinateIndex(s.network, study.at("coordinate"), "the drive") : 0;
        s.observe = study.contains("observe") ? coordinateIndex(s.network, study.at("observe"), "the observation") : s.coordinate;
        if (s.coordinate < 0 || s.observe < 0)
            return R::failure("the driven and the observed coordinate are coordinates of the network");
        s.fixed = required(study, held, "a sweep study");
        if (!study.contains(swept) || !study.at(swept).is_object())
            return R::failure(std::string("a ") + kind + " study needs '" + swept + "': {from, to, points}");
        const json range = study.at(swept);
        onlyKeys(range, {"from", "to", "points"}, "the swept range");
        s.from = required(range, "from", "the swept range");
        s.to = required(range, "to", "the swept range");
        s.points = integerAt(range, "points", 41);
        if (!(s.from < s.to) || s.points < 3 || s.points > 400)
            return R::failure("the swept range needs from < to and 3 to 400 points");
        if (!(s.fixed > 0.0) || (overFrequency ? !(s.from > 0.0) : s.from < 0.0))
            return R::failure("a sweep needs positive frequencies and a positive drive force");
        const json sweeps = study.value("sweeps", json::array({"up", "down"}));
        s.up = s.down = false;
        if (!sweeps.is_array())
            return R::failure("'sweeps' lists up, down or both");
        for (const json& d : sweeps) {
            if (d == "up")
                s.up = true;
            else if (d == "down")
                s.down = true;
            else
                return R::failure("a sweep direction is 'up' or 'down'");
        }
        s.branch = study.value("branch", true);
        if (!s.up && !s.down && !s.branch)
            return R::failure("the study asks for no sweep and no branch");
        s.tolerance = numberAt(study, "tolerance", 1e-5);
        s.maximumPeriods = integerAt(study, "maximumPeriods", 4000);
        s.stepsPerPeriod = integerAt(study, "stepsPerPeriod", 200);
        if (!(s.tolerance > 0.0) || s.maximumPeriods < 10 || s.maximumPeriods > 100000 || s.stepsPerPeriod < 32 || s.stepsPerPeriod > 4000)
            return R::failure("the tolerance must be positive, the periods 10 to 100000 and the steps per period 32 to 4000");
        double escape = 0.0;
        const json model = study.at("model");
        if (model.value("type", std::string()) == "duffing" && model.value("cubic", 0.0) < 0.0)
            escape = 1.5 * std::sqrt(model.value("stiffness", 1.0) / -model.value("cubic", 0.0));
        s.escape = numberAt(study, "escapeDisplacement", escape);
        json sweepList = json::array();
        if (s.up)
            sweepList.push_back("up");
        if (s.down)
            sweepList.push_back("down");
        s.normalized = {{"kind", kind},
                        {"name", study.value("name", std::string(overFrequency ? "Nonlinear frequency sweep" : "Nonlinear amplitude sweep"))},
                        {"model", toJson(s.network)},
                        {"coordinate", coordinateName(s.network, s.coordinate)},
                        {"observe", coordinateName(s.network, s.observe)},
                        {held, s.fixed},
                        {swept, {{"from", s.from}, {"to", s.to}, {"points", s.points}}},
                        {"sweeps", sweepList},
                        {"branch", s.branch},
                        {"tolerance", s.tolerance},
                        {"maximumPeriods", s.maximumPeriods},
                        {"stepsPerPeriod", s.stepsPerPeriod},
                        {"escapeDisplacement", s.escape}};
        if (study.contains("id"))
            s.normalized["id"] = study.at("id");
        return s;
    } catch (const std::exception& e) {
        return R::failure(e.what());
    }
}

RJ runSweep(const json& study, bool overFrequency, JobContext* context)
{
    auto parsed = parseSweep(study, overFrequency);
    if (!parsed)
        return RJ::failure(parsed.message());
    const SweepStudy s = parsed.take();
    const size_t obs = static_cast<size_t>(s.observe);
    std::vector<double> values;  // the swept parameter, rising
    for (int i = 0; i < s.points; ++i)
        values.push_back(s.from + (s.to - s.from) * i / (s.points - 1));
    const auto omegaOf = [&](double p) { return overFrequency ? kTwoPi * p : kTwoPi * s.fixed; };
    const auto forceOf = [&](double p) { return overFrequency ? s.fixed : p; };
    const char* axis = overFrequency ? "frequencyHz" : "force";

    oscillators::SweepOptions so;
    so.coordinate = s.coordinate;
    so.steady.tolerance = s.tolerance;
    so.steady.maximumPeriods = s.maximumPeriods;
    so.steady.stepsPerPeriod = s.stepsPerPeriod;
    so.steady.observe = s.observe;
    so.steady.escapeDisplacement = s.escape;

    json curves = json::object(), jumps = json::array(), warnings = json::array(), metrics = json::object();
    std::vector<oscillators::SweepPoint> up, down;
    const auto runDirection = [&](bool rising, std::vector<oscillators::SweepPoint>& out) -> Status {
        std::vector<double> order = values;
        if (!rising)
            std::reverse(order.begin(), order.end());
        std::vector<double> omegas, forces;
        for (double p : order) {
            omegas.push_back(omegaOf(p));
            forces.push_back(forceOf(p));
        }
        auto r = overFrequency ? oscillators::frequencySweep(s.network, s.fixed, omegas, so, context)
                               : oscillators::amplitudeSweep(s.network, omegaOf(0.0), forces, so, context);
        if (!r)
            return Status::failure(r.message());
        out = r.take();
        std::vector<double> amplitude, phase, distortion, power;
        std::vector<bool> converged;
        int notSettled = 0;
        double peak = 0.0, peakAt = 0.0;
        for (size_t i = 0; i < out.size(); ++i) {
            amplitude.push_back(out[i].amplitude[obs]);
            phase.push_back(out[i].phase[obs]);
            distortion.push_back(out[i].distortion);
            power.push_back(out[i].suppliedPower);
            converged.push_back(out[i].converged);
            notSettled += !out[i].converged;
            if (out[i].amplitude[obs] > peak) {
                peak = out[i].amplitude[obs];
                peakAt = order[i];
            }
        }
        const std::string name = rising ? "up" : "down";
        curves[name] = {{axis, order}, {"amplitude", amplitude}, {"phase", phase}, {"distortion", distortion}, {"suppliedPower", power}, {"converged", converged}};
        metrics[name + ".peakAmplitude"] = peak;
        metrics[name + (overFrequency ? ".peakFrequencyHz" : ".peakForce")] = peakAt;
        if (notSettled > 0)
            warnings.push_back(std::to_string(notSettled) + " point(s) of the " + name +
                               " sweep did not settle within the period limit: a slow transient, or a response that is not periodic with the drive");
        for (const auto& j : oscillators::findJumps(out, s.observe, overFrequency)) {
            const double scale = overFrequency ? 1.0 / kTwoPi : 1.0;
            jumps.push_back({{"sweep", name},
                             {"from", j.fromParameter * scale},
                             {"to", j.toParameter * scale},
                             {"amplitudeBefore", j.amplitudeBefore},
                             {"amplitudeAfter", j.amplitudeAfter},
                             {"note", "an amplitude discontinuity between two neighbouring sweep points: an observation of the sweep, not a bifurcation classification"}});
        }
        return Status::success();
    };
    if (s.up)
        if (Status st = runDirection(true, up); !st)
            return RJ::failure(st.message());
    if (s.down)
        if (Status st = runDirection(false, down); !st)
            return RJ::failure(st.message());

    json out = {{"format", kAdaptiveResultFormat},
                {"version", kAdaptiveResultVersion},
                {"kind", s.normalized.at("kind")},
                {"study", s.normalized},
                {"provenance", "computed (simulation of a lumped model; no measurement)"},
                {"units", {{"frequencyHz", "Hz"}, {"force", s.network.forceUnit}, {"amplitude", s.network.coordinateUnit}, {"phase", "rad"}, {"suppliedPower", "W"}}}};
    if (s.up && s.down) {
        const oscillators::Hysteresis h = oscillators::hysteresis(up, down, s.observe, overFrequency);
        const double scale = overFrequency ? 1.0 / kTwoPi : 1.0;
        out["hysteresis"] = {{"present", h.present}, {"from", h.low * scale}, {"to", h.high * scale}, {"area", h.area * scale}};
    }
    // The linear prediction: the network without its nonlinear elements.
    {
        std::vector<double> linear;
        bool ok = true;
        for (double p : values) {
            auto la = oscillators::linearAmplitude(s.network, s.coordinate, s.observe, forceOf(p), {omegaOf(p)});
            ok = ok && la && std::isfinite(la.value()[0]);
            linear.push_back(ok ? la.value()[0] : 0.0);
        }
        if (ok) {
            curves["linear"] = {{axis, values}, {"amplitude", linear}};
            const auto peak = std::max_element(linear.begin(), linear.end());
            metrics["linear.peakAmplitude"] = *peak;
            metrics[std::string("linear.") + (overFrequency ? "peakFrequencyHz" : "peakForce")] = values[static_cast<size_t>(peak - linear.begin())];
        } else {
            warnings.push_back("the linear part of the network has no finite response over the range (no linear stiffness): no linear prediction");
        }
    }
    json bifurcations = json::array();
    if (s.branch) {
        oscillators::CurveOptions co;
        co.coordinate = s.coordinate;
        co.observe = s.observe;
        co.stepsPerPeriod = std::max(200, s.stepsPerPeriod);
        auto curve = overFrequency ? oscillators::frequencyResponseCurve(s.network, s.fixed, omegaOf(s.from), omegaOf(s.to), co, context)
                                   : oscillators::forceResponseCurve(s.network, omegaOf(0.0), s.from, s.to, co, context);
        if (!curve) {
            warnings.push_back("the branch of periodic responses could not be followed: " + curve.message());
        } else {
            std::vector<double> parameter, amplitude, phase, multiplier;
            std::vector<bool> stable;
            for (const auto& p : curve.value().points) {
                parameter.push_back(overFrequency ? p.omega / kTwoPi : p.force);
                amplitude.push_back(p.amplitude);
                phase.push_back(p.phase);
                stable.push_back(p.stable);
                multiplier.push_back(p.largestMultiplier);
            }
            curves["branch"] = {{axis, parameter}, {"amplitude", amplitude}, {"phase", phase}, {"stable", stable}, {"largestMultiplier", multiplier},
                                {"complete", curve.value().complete}, {"stopped", curve.value().stopped}};
            for (const auto& b : curve.value().bifurcations)
                bifurcations.push_back({{"kind", b.kind}, {axis, overFrequency ? b.omega / kTwoPi : b.force}, {"amplitude", b.amplitude}, {"evidence", b.evidence}});
            if (!curve.value().complete)
                warnings.push_back("the branch does not span the range: " + curve.value().stopped);
            out["stabilityScope"] = curve.value().scope;
            metrics["branch.points"] = parameter.size();
        }
    }
    out["curves"] = curves;
    out["jumps"] = jumps;
    out["bifurcations"] = bifurcations;
    out["metrics"] = metrics;
    out["warnings"] = warnings;
    out["notes"] = json::array({"sweeps reach only stable responses, in the order swept; the response is not assumed unique",
                                "the branch is the one connected to the response reached from rest at the start of the range; isolated branches are not found",
                                "a bifurcation is listed only with the multiplier evidence stated with it"});
    return out;
}

// --- stability ---------------------------------------------------------------------------

RJ normalizeStability(const json& study, oscillators::NonlinearNetwork* network, std::vector<std::vector<double>>* guesses)
{
    try {
        onlyKeys(study, {"kind", "name", "id", "model", "guesses"}, "a stability study");
        if (!study.contains("model"))
            return RJ::failure("a stability study needs a model");
        auto net = nonlinearNetworkFromJson(study.at("model"));
        if (!net)
            return RJ::failure(net.message());
        const size_t n = static_cast<size_t>(net.value().linear.size());
        std::vector<std::vector<double>> g;
        if (study.contains("guesses")) {
            if (!study.at("guesses").is_array())
                return RJ::failure("'guesses' is a list of displacement lists");
            for (const json& x : study.at("guesses")) {
                if (!x.is_array() || x.size() != n)
                    return RJ::failure("every guess needs one displacement per coordinate");
                g.push_back(x.get<std::vector<double>>());
            }
        }
        if (g.empty())
            g.push_back(std::vector<double>(n, 0.0));
        if (g.size() > 200)
            return RJ::failure("at most 200 guesses");
        json normalized = {{"kind", "stability"}, {"name", study.value("name", std::string("Equilibria and their stability"))}, {"model", toJson(net.value())}, {"guesses", g}};
        if (study.contains("id"))
            normalized["id"] = study.at("id");
        if (network)
            *network = net.take();
        if (guesses)
            *guesses = g;
        return normalized;
    } catch (const std::exception& e) {
        return RJ::failure(e.what());
    }
}

RJ runStability(const json& study, JobContext*)
{
    oscillators::NonlinearNetwork net;
    std::vector<std::vector<double>> guesses;
    auto normalized = normalizeStability(study, &net, &guesses);
    if (!normalized)
        return RJ::failure(normalized.message());
    auto found = oscillators::equilibria(net, guesses);
    if (!found)
        return RJ::failure(found.message());
    json list = json::array();
    int stable = 0;
    for (const auto& e : found.value()) {
        json eigenvalues = json::array(), frequencies = json::array();
        for (const auto& ev : e.analysis.eigenvalues) {
            eigenvalues.push_back({{"real", ev.real()}, {"imaginary", ev.imag()}});
            if (ev.imag() > 0.0)
                frequencies.push_back(ev.imag() / kTwoPi);
        }
        stable += e.analysis.stable;
        list.push_back({{"displacement", e.displacement},
                        {"classification", e.analysis.classification},
                        {"stable", e.analysis.stable},
                        {"hyperbolic", e.analysis.hyperbolic},
                        {"eigenvalues", eigenvalues},
                        {"oscillationFrequenciesHz", frequencies},
                        {"potentialEnergy", e.potential},
                        {"residual", e.analysis.residual}});
    }
    return json{{"format", kAdaptiveResultFormat},
                {"version", kAdaptiveResultVersion},
                {"kind", "stability"},
                {"study", normalized.value()},
                {"provenance", "computed (linearization of a lumped model; no measurement)"},
                {"units", {{"displacement", net.coordinateUnit}, {"eigenvalues", "1/s"}, {"oscillationFrequenciesHz", "Hz"}, {"potentialEnergy", "J"}}},
                {"equilibria", list},
                {"metrics", {{"equilibria", list.size()}, {"stable", stable}}},
                {"stabilityScope", dynamics::kLocalStabilityScope},
                {"warnings", json::array()},
                {"notes", json::array({"only the equilibria reached by Newton's method from the guesses are listed: others may exist",
                                       "an equilibrium classified inconclusive has an eigenvalue with zero real part: the linearization does not decide its stability"})}};
}

}  // namespace

void registerResponseStudyKinds(std::vector<AdaptiveStudyKind>& kinds)
{
    const json sweepFields = {{"model", "duffing, pendulum or network"},
                              {"coordinate", "the driven coordinate (default: the first)"},
                              {"observe", "the coordinate whose amplitude is reported (default: the driven one)"},
                              {"sweeps", "up, down or both (default both): each point starts from the previous point's final state"},
                              {"branch", "follow the periodic responses by continuation with Floquet multipliers (default true)"},
                              {"tolerance", "relative amplitude spread that counts as settled (default 1e-5)"},
                              {"maximumPeriods", "per point (default 4000)"},
                              {"stepsPerPeriod", "Runge-Kutta steps per drive period (default 200)"}};
    json frequencyFields = sweepFields, amplitudeFields = sweepFields;
    frequencyFields["force"] = "the drive's force amplitude";
    frequencyFields["frequencyHz"] = "{from, to, points}";
    amplitudeFields["frequencyHz"] = "the drive frequency";
    amplitudeFields["force"] = "{from, to, points}";
    kinds.push_back({"nonlinear-frequency-sweep", "Nonlinear frequency response",
                     "The response amplitude over the drive frequency at a constant force: stepped sweeps up and down (hysteresis, jumps), the "
                     "linear prediction, and the branch of periodic responses by continuation with its stable and unstable parts and its bifurcations.",
                     frequencyFields, "the fold (jump) frequencies and the three amplitudes of the harmonic-balance Duffing response",
                     [](const json& study) -> RJ {
                         auto s = parseSweep(study, true);
                         return s ? RJ(s.value().normalized) : RJ::failure(s.message());
                     },
                     [](const json& study, JobContext* context) { return runSweep(study, true, context); }});
    kinds.push_back({"nonlinear-amplitude-sweep", "Nonlinear amplitude response",
                     "The response amplitude over the drive force at a constant frequency: sweeps up and down, the linear prediction and the branch by continuation.",
                     amplitudeFields, "the fold forces of the harmonic-balance Duffing response",
                     [](const json& study) -> RJ {
                         auto s = parseSweep(study, false);
                         return s ? RJ(s.value().normalized) : RJ::failure(s.message());
                     },
                     [](const json& study, JobContext* context) { return runSweep(study, false, context); }});
    kinds.push_back({"stability", "Equilibria and their local stability",
                     "The rest positions of the unforced network reached from the given guesses, with the eigenvalues of the linearization, their "
                     "classification (local) and their stored energy.",
                     {{"model", "duffing, pendulum or network"}, {"guesses", "displacement lists to start Newton's method from (default: the origin)"}},
                     "the closed-form eigenvalues of a double-well oscillator's hilltop and wells",
                     [](const json& study) { return normalizeStability(study, nullptr, nullptr); }, runStability});
}

}  // namespace resonant::coupling::adaptive
