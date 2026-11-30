// ARS-1, Adaptive Resonance Under Variable Excitation (REQ-CHAT-20261128-132, RES-ADS-030..032):
// the reference study of the milestone as a study kind.
//
//   {"kind": "ars-1", "depth": "cases" | "full", "duration", "acceleration", "driftFraction",
//    "sensorPower", "electronicsPower", "actuatorHoldingPower", "arrayCoupling", "seed"}
//
// REH-1A (the cantilever of referenceCantilever()) under one documented environment, in four
// cases: A fixed linear, B passive nonlinear, C actively tuned, D an adaptive array of three
// mechanically coupled resonators. With depth "full" the study also repeats the cases under
// stated variations (damping, stiffness, sensor noise), sweeps the drift rate and the drift
// span, and answers the seven questions of the reference study from those runs. Every
// number in the result is computed in the run; the answers are sentences built from them.
#include "coupling/AdaptiveHarvester.h"
#include "coupling/AdaptiveLoopJson.h"
#include "coupling/AdaptiveStudySupport.h"

#include "simulation/Job.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

namespace resonant::coupling::adaptive {

using nlohmann::json;
using RJ = Result<json>;

namespace {

std::string sci(double v)
{
    char text[32];
    std::snprintf(text, sizeof text, "%.3g", v);
    return text;
}

struct Ars {
    bool full = false;
    double duration = 24.0, acceleration = 2.0, driftFraction = 0.05;
    double sensorPower = 2e-6, electronicsPower = 3e-6, holdingPower = 1e-6, arrayCoupling = 0.0;
    std::uint64_t seed = 1;
    ReferenceHarvester reference;
    json normalized;
};

Result<Ars> parseArs(const json& study)
{
    using R = Result<Ars>;
    try {
        onlyKeys(study, {"kind", "name", "id", "depth", "duration", "acceleration", "driftFraction", "sensorPower", "electronicsPower", "actuatorHoldingPower",
                         "arrayCoupling", "seed"},
                 "an ars-1 study");
        Ars a;
        const std::string depth = study.value("depth", std::string("cases"));
        if (depth != "cases" && depth != "full")
            return R::failure("the depth is 'cases' (the four cases) or 'full' (with sensitivity, drift-rate and break-even sweeps)");
        a.full = depth == "full";
        a.duration = numberAt(study, "duration", 24.0);
        a.acceleration = numberAt(study, "acceleration", 2.0);
        a.driftFraction = numberAt(study, "driftFraction", 0.05);
        a.sensorPower = numberAt(study, "sensorPower", 2e-6);
        a.electronicsPower = numberAt(study, "electronicsPower", 3e-6);
        a.holdingPower = numberAt(study, "actuatorHoldingPower", 1e-6);
        a.seed = study.value("seed", static_cast<std::uint64_t>(1));
        if (!(a.duration >= 12.0) || a.duration > 600.0 || !(a.acceleration > 0.0) || !(a.driftFraction > 0.0) || a.driftFraction > 0.15 || a.sensorPower < 0.0 ||
            a.electronicsPower < 0.0 || a.holdingPower < 0.0)
            return R::failure("ARS-1 needs a duration of 12 to 600 s, a positive acceleration, a drift fraction in (0, 0.15] and non-negative powers");
        auto reference = referenceCantilever();
        if (!reference)
            return R::failure(reference.message());
        a.reference = reference.take();
        // Coupling springs between the array's resonators: by default 2 % of a resonator's stiffness.
        a.arrayCoupling = numberAt(study, "arrayCoupling", 0.02 * a.reference.unit.stiffness / 3.0);
        if (!(a.arrayCoupling > 0.0))
            return R::failure("case D is a coupled array: its coupling stiffness must be positive");
        a.normalized = {{"kind", "ars-1"},
                        {"name", study.value("name", std::string("ARS-1: adaptive resonance under variable excitation"))},
                        {"depth", depth},
                        {"duration", a.duration},
                        {"acceleration", a.acceleration},
                        {"driftFraction", a.driftFraction},
                        {"sensorPower", a.sensorPower},
                        {"electronicsPower", a.electronicsPower},
                        {"actuatorHoldingPower", a.holdingPower},
                        {"arrayCoupling", a.arrayCoupling},
                        {"seed", a.seed}};
        if (study.contains("id"))
            a.normalized["id"] = study.at("id");
        return a;
    } catch (const std::exception& e) {
        return R::failure(e.what());
    }
}

// The documented environment, as fractions of the duration T (f0 the harvester's
// short-circuit frequency, d the drift fraction):
//   0 .. T/6      steady at f0, full amplitude
//   T/6 .. T/2    a linear drift to f0 (1 + d)
//   T/2 .. 2T/3   steady there
//   2T/3          an abrupt change (within 20 ms) to f0 (1 - 0.4 d); the amplitude falls to 60 %
//   2T/3 .. T     steady there
// plus a broadband component of 2 % of the amplitude (RMS) between 0.5 f0 and 2 f0, seeded.
json environment(const Ars& a, double driftFraction, double driftSeconds = 0.0)
{
    const double f0 = a.reference.shortCircuitHz, T = a.duration;
    const double driftEnd = driftSeconds > 0.0 ? T / 6.0 + driftSeconds : T / 2.0;
    const double step = std::max(2.0 * T / 3.0, driftEnd + 0.5);
    return {{"baseAcceleration",
             {{"frequencyHz", {{T / 6.0, f0}, {driftEnd, f0 * (1.0 + driftFraction)}, {step, f0 * (1.0 + driftFraction)}, {step + 0.02, f0 * (1.0 - 0.4 * driftFraction)}}},
              {"amplitude", {{step, a.acceleration}, {step + 0.02, 0.6 * a.acceleration}}},
              {"noise", {{"rms", 0.02 * a.acceleration}, {"lowHz", 0.5 * f0}, {"highHz", 2.0 * f0}, {"lines", 64}, {"seed", a.seed}}}}}};
}

json harvesterStudy(const Ars& a, const json& env, const std::vector<std::string>& modes, double dampingFactor = 1.0, double stiffnessFactor = 1.0, double noiseFactor = 1.0)
{
    ResonatorUnit u = a.reference.unit;
    u.damping *= dampingFactor;
    u.stiffness *= stiffnessFactor;
    const double f0 = a.reference.shortCircuitHz, k = a.reference.unit.stiffness;
    const double amplitude = harmonicResponse(a.reference.unit, 0.0, f0, a.acceleration).displacement;
    return {{"kind", "adaptive-harvester"},
            {"harvester", {{"lumped", {{"name", "REH-1A"}, {"mass", u.mass}, {"forcingMass", u.forcingMass}, {"damping", u.damping}, {"stiffness", u.stiffness},
                                       {"coupling", u.coupling}, {"capacitance", u.capacitance}, {"load", u.load}}}}},
            {"modes", modes},
            {"nonlinear", {{"cubic", 0.3 * k / (amplitude * amplitude)}}},
            {"tuning", {{"fraction", 0.25}}},
            {"array", {{"count", 3}, {"lowHz", f0 * (1.0 - 0.5 * a.driftFraction)}, {"highHz", f0 * (1.0 + 1.1 * a.driftFraction)}, {"coupling", a.arrayCoupling}}},
            {"loop",
             {{"sensor", {{"name", "base accelerometer"}, {"sampleRateHz", 4000.0}, {"noiseRms", 0.01 * noiseFactor}, {"seed", a.seed}}},
              {"tracker", {{"windowSeconds", 0.25}, {"updateSeconds", 0.125}, {"minHz", 0.5 * f0}, {"maxHz", 2.0 * f0}}},
              {"actuator", {{"timeConstant", 0.05}, {"rateLimit", 0.1 * k}, {"holdingPower", a.holdingPower}}},
              {"controlPeriod", 0.125},
              {"deadbandHz", 0.5},
              {"target", "mid"},
              {"verifySeconds", 0.5},
              {"sensorPower", a.sensorPower},
              {"electronicsPower", a.electronicsPower}}},
            {"environment", env},
            {"duration", a.duration},
            {"samples", 120}};
}

struct CaseNames {
    const char* letter;
    const char* mode;
    const char* title;
};
const std::vector<CaseNames>& cases()
{
    static const std::vector<CaseNames> c = {{"A", "fixed", "Fixed linear resonator"},
                                             {"B", "passive-nonlinear", "Passive nonlinear resonator"},
                                             {"C", "active", "Actively tuned resonator"},
                                             {"D", "adaptive-multi", "Adaptive resonator array (three coupled resonators)"}};
    return c;
}

double tableValue(const json& result, const std::string& mode, const char* key)
{
    for (const json& row : result.at("table"))
        if (row.at("mode") == mode)
            return row.value(key, 0.0);
    return 0.0;
}

RJ runArs(const json& study, JobContext* context)
{
    auto parsed = parseArs(study);
    if (!parsed)
        return RJ::failure(parsed.message());
    const Ars a = parsed.take();
    const double f0 = a.reference.shortCircuitHz;
    const json env = environment(a, a.driftFraction);
    const std::vector<std::string> all = {"fixed", "passive-nonlinear", "active", "adaptive-multi"};
    auto nominal = runAdaptiveStudy(harvesterStudy(a, env, all), context);
    if (!nominal)
        return RJ::failure("the nominal cases failed: " + nominal.message());
    const json& n = nominal.value();

    json table = json::array(), caseResults = json::object();
    for (const CaseNames& c : cases()) {
        const json& full = n.at("cases").at(c.mode);
        const json& m = full.at("metrics");
        const json tracking = full.value("tracking", json(nullptr));
        table.push_back({{"case", c.letter},
                         {"title", c.title},
                         {"mode", c.mode},
                         {"frequencyTrackingErrorRmsHz", m.value("trackingErrorRmsHz", 0.0)},
                         {"peakDisplacement", m.value("peakDisplacement", 0.0)},
                         {"usefulEnergy", m.value("grossEnergy", 0.0)},
                         {"controlEnergy", m.value("controlEnergy", 0.0)},
                         {"netEnergy", m.value("netEnergy", 0.0)},
                         {"netAveragePower", m.value("netAveragePower", 0.0)},
                         {"timeInBandFraction", m.value("timeInBandFraction", 0.0)},
                         {"retunes", m.value("retunes", 0)},
                         {"lossOfLockEvents", tracking.is_object() ? tracking.value("lossOfLockEvents", 0) : 0},
                         {"saturatedTime", m.value("saturatedTime", 0.0)},
                         {"ledgerResidual", m.value("ledgerResidual", 0.0)},
                         {"peakStress", nullptr}});
        caseResults[c.letter] = full;
    }
    const auto net = [&](const char* mode) { return tableValue(n, mode, "netEnergy"); };
    const auto gross = [&](const char* mode) { return tableValue(n, mode, "grossEnergy"); };
    const double netA = net("fixed"), netB = net("passive-nonlinear"), netC = net("active"), netD = net("adaptive-multi");
    const json& energyC = n.at("cases").at("active").at("energy");
    const double controlC = energyC.value("control", 0.0), grossC = gross("active"), grossA = gross("fixed");

    json answers = json::object(), warnings = n.value("warnings", json::array());
    answers["1 does nonlinear behaviour improve performance"] = {
        {"answer", netB > netA},
        {"statement", std::string(netB > netA ? "yes" : "no") + ", under this environment: the hardening resonator nets " + sci(netB) + " J against " + sci(netA) +
                          " J for the fixed one (the upward drift is the direction a hardening resonance follows; the downward step is not)"}};
    answers["2 does active tuning improve performance"] = {
        {"answer", netC > netA},
        {"statement", std::string(netC > netA ? "yes" : "no") + ", on net energy: " + sci(netC) + " J against " + sci(netA) + " J"}};
    answers["3 what is the energy cost of adaptation"] = {
        {"controlEnergy", controlC},
        {"shareOfGross", grossC > 0.0 ? controlC / grossC : 0.0},
        {"byTerm", {{"sensor", energyC.value("sensor", 0.0)}, {"electronics", energyC.value("electronics", 0.0)}, {"actuator", energyC.value("actuator", 0.0)},
                    {"parametricSupplied", energyC.value("parametricSupplied", 0.0)}, {"standby", energyC.value("standby", 0.0)}}},
        {"statement", "the tuned harvester's control consumption is " + sci(controlC) + " J, " + sci(grossC > 0.0 ? 100.0 * controlC / grossC : 0.0) + " % of its gross output"}};
    {
        const json tracking = n.at("cases").at("active").value("tracking", json::object());
        const int lost = tracking.value("lossOfLockEvents", 0);
        const int events = n.at("cases").at("active").at("metrics").value("retunes", 0);
        const double saturated = n.at("cases").at("active").at("metrics").value("saturatedTime", 0.0);
        const double residual = n.at("cases").at("active").at("metrics").value("ledgerResidual", 0.0);
        answers["4 does the controller remain stable under changing conditions"] = {
            {"lossOfLockEvents", lost},
            {"retunes", events},
            {"saturatedTime", saturated},
            {"ledgerResidual", residual},
            {"statement", "in this run the loop stayed bounded: " + std::to_string(events) + " adjustments, " + std::to_string(lost) +
                              " loss(es) of lock (the abrupt change), " + sci(saturated) +
                              " s at an actuator limit, energy ledger closed to " + sci(residual) +
                              ". This is an observation of the simulated record. The retuning loop is a sampled decision rule with a dead band; no linear "
                              "stability margin is computed for it, and no stability is claimed beyond the conditions simulated"}};
    }
    answers["6 is the adaptive design better than the passive baseline"] = {
        {"activeBetter", netC > netA},
        {"arrayBetter", netD > netA},
        {"statement", "against the fixed baseline on net energy: actively tuned " + std::string(netC > netA ? "better" : "not better") + " (" + sci(netC - netA) +
                          " J), adaptive array " + (netD > netA ? "better" : "not better") + " (" + sci(netD - netA) + " J)"}};

    json sensitivity = nullptr, followRate = nullptr, breakEven = nullptr;
    if (a.full) {
        // Sensitivity: the four cases again under stated variations (one at a time).
        struct Variation {
            const char* name;
            double damping, stiffness, noise;
        };
        const std::vector<Variation> variations = {{"damping x 0.8", 0.8, 1.0, 1.0}, {"damping x 1.25", 1.25, 1.0, 1.0}, {"stiffness x 0.98", 1.0, 0.98, 1.0},
                                                   {"stiffness x 1.02", 1.0, 1.02, 1.0}, {"sensor noise x 5", 1.0, 1.0, 5.0}};
        json rows = json::array();
        std::map<std::string, std::pair<double, double>> range;
        for (const CaseNames& c : cases())
            range[c.mode] = {net(c.mode), net(c.mode)};
        for (const Variation& v : variations) {
            if (context && context->cancelRequested())
                return RJ::failure("cancelled");
            auto varied = runAdaptiveStudy(harvesterStudy(a, env, all, v.damping, v.stiffness, v.noise), context);
            if (!varied)
                return RJ::failure(std::string("the variation '") + v.name + "' failed: " + varied.message());
            json row = {{"variation", v.name}};
            for (const CaseNames& c : cases()) {
                const double value = tableValue(varied.value(), c.mode, "netEnergy");
                row[std::string("netEnergy") + c.letter] = value;
                range[c.mode].first = std::min(range[c.mode].first, value);
                range[c.mode].second = std::max(range[c.mode].second, value);
            }
            rows.push_back(row);
        }
        json spread = json::object();
        for (const CaseNames& c : cases()) {
            const double nominalNet = net(c.mode);
            spread[c.letter] = {{"minimum", range[c.mode].first}, {"maximum", range[c.mode].second},
                                {"relativeRange", nominalNet != 0.0 ? (range[c.mode].second - range[c.mode].first) / std::abs(nominalNet) : 0.0}};
        }
        sensitivity = {{"variations", rows}, {"netEnergyRange", spread},
                       {"note", "one stated variation at a time (a sensitivity over a finite set, not a probability distribution)"}};

        // How fast a drift the tuned harvester follows: the same drift span covered in shorter and shorter times.
        json rates = json::array();
        double followed = 0.0;
        const double span = a.driftFraction * f0;
        for (double seconds : {a.duration / 3.0, a.duration / 6.0, a.duration / 12.0, a.duration / 24.0, a.duration / 48.0}) {
            if (context && context->cancelRequested())
                return RJ::failure("cancelled");
            auto run = runAdaptiveStudy(harvesterStudy(a, environment(a, a.driftFraction, seconds), {"fixed", "active"}), context);
            if (!run)
                return RJ::failure("the drift-rate run failed: " + run.message());
            const double rate = span / seconds;
            // Judged over the drift itself: the mean distance of the resonance from the excitation, against the half-power half-width.
            const json& s = run.value().at("cases").at("active").at("series");
            const std::vector<double> t = s.at("time").get<std::vector<double>>(), fe = s.at("excitationHz").get<std::vector<double>>();
            const json resonance = s.at("resonanceHz");  // one resonator in the tuned harvester
            const std::vector<double> fr = resonance.begin().value().get<std::vector<double>>();
            double lag = 0.0;
            int count = 0;
            for (size_t i = 0; i < t.size(); ++i)
                if (t[i] > a.duration / 6.0 && t[i] <= a.duration / 6.0 + seconds) {
                    lag += std::abs(fe[i] - fr[i]);
                    ++count;
                }
            lag = count > 0 ? lag / count : 0.0;
            const double halfWidth = a.reference.unit.damping / (4.0 * 3.14159265358979323846 * a.reference.unit.mass);
            // The loaded resonance is wider than the mechanical one; the mechanical half-width is the strict measure.
            const bool follows = count > 0 && lag <= 2.0 * halfWidth + 0.5;  // within the dead band plus two mechanical half-widths
            if (follows)
                followed = std::max(followed, rate);
            rates.push_back({{"driftRateHzPerSecond", rate}, {"meanLagHz", lag}, {"follows", follows}, {"samplesInDrift", count},
                             {"netEnergyActive", tableValue(run.value(), "active", "netEnergy")}, {"netEnergyFixed", tableValue(run.value(), "fixed", "netEnergy")}});
        }
        followRate = {{"runs", rates}, {"followsUpToHzPerSecond", followed},
                      {"criterion", "the mean distance between resonance and excitation during the drift stays within the dead band plus two mechanical half-power half-widths"}};
        answers["5 how quickly can the system follow frequency drift"] = {
            {"followsUpToHzPerSecond", followed},
            {"statement", followed > 0.0 ? "of the drift rates tried, the fastest it followed is " + sci(followed) + " Hz/s (limited by the tracker's window, the control period and "
                                                                                                                      "the actuator's rate)"
                                         : std::string("it followed none of the drift rates tried")}};

        // When adaptation ceases to be worthwhile: the drift span below which the tuned harvester does not beat the fixed one,
        // and the control power above which it does not at the nominal span.
        json spans = json::array();
        double smallestWorthwhile = -1.0;
        for (double fraction : {0.0, 0.005, 0.01, 0.02, a.driftFraction}) {
            if (context && context->cancelRequested())
                return RJ::failure("cancelled");
            // Without the abrupt change and the amplitude step: a drift of this span, held.
            const double T = a.duration;
            const json quiet = {{"baseAcceleration",
                                 {{"frequencyHz", fraction > 0.0 ? json{{T / 6.0, f0}, {T / 2.0, f0 * (1.0 + fraction)}} : json(f0)}, {"amplitude", a.acceleration}}}};
            auto run = runAdaptiveStudy(harvesterStudy(a, quiet, {"fixed", "active"}), context);
            if (!run)
                return RJ::failure("the drift-span run failed: " + run.message());
            const double active = tableValue(run.value(), "active", "netEnergy"), fixed = tableValue(run.value(), "fixed", "netEnergy");
            if (active > fixed && smallestWorthwhile < 0.0)
                smallestWorthwhile = fraction;
            spans.push_back({{"driftFraction", fraction}, {"driftHz", fraction * f0}, {"netEnergyActive", active}, {"netEnergyFixed", fixed}, {"worthwhile", active > fixed}});
        }
        const double gain = grossC - grossA;
        const double controlPowerLimit = gain > 0.0 ? gain / a.duration : 0.0;
        breakEven = {{"driftSpans", spans},
                     {"smallestWorthwhileDriftFraction", smallestWorthwhile >= 0.0 ? json(smallestWorthwhile) : json(nullptr)},
                     {"controlPowerLimit", controlPowerLimit},
                     {"note", "the control power limit is the gross gain of the tuned harvester over the fixed one in the nominal environment, per second: a loop "
                              "that draws more than that on average nets less than the fixed harvester"}};
        answers["7 under what conditions does adaptation cease to be worthwhile"] = {
            {"smallestWorthwhileDriftFraction", smallestWorthwhile >= 0.0 ? json(smallestWorthwhile) : json(nullptr)},
            {"controlPowerLimit", controlPowerLimit},
            {"statement", std::string("of the drift spans tried, adaptation pays from ") +
                              (smallestWorthwhile >= 0.0 ? sci(100.0 * smallestWorthwhile) + " % of the resonance frequency upwards" : "none") +
                              "; at the nominal drift it stops paying when the loop draws more than " + sci(controlPowerLimit) + " W on average"}};
    } else {
        const char* skipped = "not evaluated at depth 'cases': run the study with depth 'full'";
        answers["5 how quickly can the system follow frequency drift"] = {{"statement", skipped}};
        answers["7 under what conditions does adaptation cease to be worthwhile"] = {{"statement", skipped}};
    }

    return json{{"format", kAdaptiveResultFormat},
                {"version", kAdaptiveResultVersion},
                {"kind", "ars-1"},
                {"study", a.normalized},
                {"provenance", "computed (simulation of lumped models; no measurement, no hardware). Nothing in this result is entered by hand: the table and the "
                               "answers are built from the runs"},
                {"baseline", n.at("baseline")},
                {"environment", {{"definition", env},
                                 {"description", "steady at the resonance for a sixth of the duration; a linear drift up by the drift fraction until half the duration; "
                                                 "steady; at two thirds an abrupt change (20 ms) to below the resonance (0.4 of the drift fraction) with the "
                                                 "amplitude falling to 60 %; a seeded broadband component of 2 % of the amplitude"}}},
                {"harvesterStudy", n.at("study")},
                {"units", {{"energy", "J"}, {"power", "W"}, {"frequency", "Hz"}, {"displacement", "m"}}},
                {"table", table},
                {"cases", caseResults},
                {"answers", answers},
                {"sensitivity", sensitivity},
                {"driftRate", followRate},
                {"breakEven", breakEven},
                {"metrics", {{"netEnergyA", netA}, {"netEnergyB", netB}, {"netEnergyC", netC}, {"netEnergyD", netD}}},
                {"warnings", warnings},
                {"limitations", json::array({"REH-1 of Prompt 33 is not part of the application: the baseline is the existing cantilever harvester model",
                                             "the acoustic field is not modelled: the base acceleration is the environment",
                                             "peak stress is not computed (the lumped model gives the tip displacement)",
                                             "the tuning mechanism is an idealized stiffness actuator with a lag, a rate limit and a holding power",
                                             "stability is judged from the simulated record, not from a margin",
                                             "no measured data: the study is not experimentally validated"})}};
}

}  // namespace

void registerReferenceStudyKinds(std::vector<AdaptiveStudyKind>& kinds)
{
    kinds.push_back({"ars-1", "ARS-1: adaptive resonance under variable excitation",
                     "The reference study of the milestone: REH-1A as a fixed linear, a passive nonlinear, an actively tuned and an adaptive coupled-array "
                     "harvester under one documented environment (a drift, an abrupt change, an amplitude step, a broadband component), with the table of "
                     "tracking error, response, useful, control and net energy, and - at depth 'full' - the sensitivity to stated variations, the drift "
                     "rate the loop follows, the conditions under which adaptation stops paying, and the answers to the study's seven questions built "
                     "from those runs.",
                     {{"depth", "cases (four runs) or full (about forty runs)"},
                      {"duration", "s (default 24)"},
                      {"acceleration", "peak base acceleration, m/s^2 (default 2)"},
                      {"driftFraction", "the drift as a fraction of the resonance frequency (default 0.05)"},
                      {"sensorPower", "W"},
                      {"electronicsPower", "W"},
                      {"actuatorHoldingPower", "W"},
                      {"arrayCoupling", "N/m between the array's resonators"},
                      {"seed", "of the broadband component and the sensor noise"}},
                     "the steady harmonic solution of the cantilever harvester for case A; every other number is this application's own computation",
                     [](const json& study) -> RJ {
                         auto a = parseArs(study);
                         return a ? RJ(a.value().normalized) : RJ::failure(a.message());
                     },
                     runArs});
}

}  // namespace resonant::coupling::adaptive
