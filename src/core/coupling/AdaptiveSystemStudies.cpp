// The adaptive-system study kinds of REQ-CHAT-20261128-128 (RES-ADS-020..022):
//
//   {"kind": "adaptive-resonator", "plant": {...}, "loop": {...}, "environment": {...}, "duration", "samples",
//    "boundary": {...}, "objective": "net-energy" | "absorbed-energy" | "tracking", "compareWithFixed": true}
//       a resonator (or several) with a tuning spring in the tracking and retuning loop of
//       AdaptiveLoop.h, under a changing base excitation; with the same plant run without
//       the loop for comparison, and the statement whether adaptation improved the objective.
//
//   {"kind": "tunable-bandgap", "cell": {"hostMass", "hostStiffness", "resonatorMass", "resonatorStiffness", "spacing",
//    "resonatorLossFactor"}, "tuning": {"from", "to", "points"}, "cells", "probeHz"}
//       a mass-in-mass lattice whose resonator stiffness is tuned: for each stiffness the
//       band gap from the dispersion relation and the transmission of a finite chain. A
//       STATIC parameter variation: each stiffness is a separate steady configuration.
#include "coupling/AdaptiveLoopJson.h"
#include "coupling/AdaptiveStudySupport.h"

#include "mechanics/LocallyResonantLattice.h"
#include "simulation/Job.h"

#include <algorithm>
#include <cmath>

namespace resonant::coupling::adaptive {

using nlohmann::json;
using RJ = Result<json>;

namespace {

constexpr double kTwoPi = 6.28318530717958647692;

struct ResonatorStudy {
    AdaptivePlant plant;
    TuningLoop loop;
    AdaptiveRunOptions options;
    std::string objective = "net-energy";
    bool compare = true;
    json normalized;
};

Result<ResonatorStudy> parseResonator(const json& study)
{
    using R = Result<ResonatorStudy>;
    try {
        onlyKeys(study, {"kind", "name", "id", "plant", "loop", "environment", "duration", "samples", "stepsPerTick", "boundary", "objective", "compareWithFixed"},
                 "an adaptive-resonator study");
        ResonatorStudy s;
        if (!study.contains("plant") || !study.contains("environment"))
            return R::failure("an adaptive-resonator study needs a plant and an environment");
        auto plant = adaptivePlantFromJson(study.at("plant"));
        if (!plant)
            return R::failure(plant.message());
        s.plant = plant.take();
        auto loop = tuningLoopFromJson(study.value("loop", json(nullptr)), s.plant);
        if (!loop)
            return R::failure(loop.message());
        s.loop = loop.take();
        auto options = adaptiveRunOptionsFromJson(study.at("environment"), study);
        if (!options)
            return R::failure(options.message());
        s.options = options.take();
        bool anyLoad = false;
        for (const auto& u : s.plant.units)
            anyLoad = anyLoad || u.coupling != 0.0;
        s.objective = study.value("objective", std::string(anyLoad ? "net-energy" : "absorbed-energy"));
        if (s.objective != "net-energy" && s.objective != "absorbed-energy" && s.objective != "tracking")
            return R::failure("the objective is net-energy, absorbed-energy or tracking");
        if (s.objective == "net-energy" && !anyLoad)
            return R::failure("the objective net-energy needs a resonator with a transducer and a load: this plant delivers no electrical energy");
        s.compare = study.value("compareWithFixed", true);
        s.normalized = {{"kind", "adaptive-resonator"},
                        {"name", study.value("name", std::string("Adaptive resonator"))},
                        {"plant", toJson(s.plant)},
                        {"loop", toJson(s.loop, s.plant)},
                        {"environment", environmentToJson(s.options)},
                        {"duration", s.options.duration},
                        {"samples", s.options.samples},
                        {"stepsPerTick", s.options.stepsPerTick},
                        {"boundary", toJson(s.options.boundary)},
                        {"objective", s.objective},
                        {"compareWithFixed", s.compare}};
        if (study.contains("id"))
            s.normalized["id"] = study.at("id");
        return s;
    } catch (const std::exception& e) {
        return R::failure(e.what());
    }
}

double objectiveValue(const AdaptiveRecord& r, const std::string& objective)
{
    if (objective == "absorbed-energy")
        return r.mechanicalLoss + r.grossEnergy_;  // what the resonators took from the base motion and did not store
    if (objective == "tracking")
        return -r.trackingErrorRmsHz;              // larger is better
    return r.netEnergy_;
}

RJ runResonator(const json& study, JobContext* context)
{
    auto parsed = parseResonator(study);
    if (!parsed)
        return RJ::failure(parsed.message());
    const ResonatorStudy s = parsed.take();
    auto run = runAdaptive(s.plant, s.loop, s.options, context);
    if (!run)
        return RJ::failure(run.message());
    json out = {{"format", kAdaptiveResultFormat},
                {"version", kAdaptiveResultVersion},
                {"kind", "adaptive-resonator"},
                {"study", s.normalized},
                {"provenance", "computed (simulation of lumped models of the plant, the sensor, the tracker, the actuator and the mechanism; no measurement, no hardware)"},
                {"units", {{"time", "s"}, {"frequency", "Hz"}, {"energy", "J"}, {"power", "W"}, {"displacement", "m"}, {"stiffness", "N/m"},
                           {"command", s.loop.enabled ? s.loop.mechanism.outputUnit() : std::string("N/m")}}}};
    const json record = toJson(run.value(), s.plant, s.loop, s.options);
    for (const auto& [key, value] : record.items())
        out[key] = value;
    json warnings = run.value().diagnostics.warnings;
    out["objective"] = {{"name", s.objective}, {"value", objectiveValue(run.value(), s.objective)}};
    if (s.compare && s.loop.enabled) {
        TuningLoop off;
        auto fixed = runAdaptive(s.plant, off, s.options, context);
        if (!fixed)
            return RJ::failure("the fixed comparison failed: " + fixed.message());
        const double adaptive = objectiveValue(run.value(), s.objective), baseline = objectiveValue(fixed.value(), s.objective);
        const bool improved = adaptive > baseline;
        const json fixedRecord = toJson(fixed.value(), s.plant, off, s.options);
        out["fixed"] = {{"metrics", fixedRecord.at("metrics")}, {"energy", fixedRecord.at("energy")},
                        {"note", "the same plant under the same environment with the loop off and the tuning spring at its base value"}};
        out["comparison"] = {{"objective", s.objective},
                             {"adaptive", adaptive},
                             {"fixed", baseline},
                             {"difference", adaptive - baseline},
                             {"improved", improved},
                             {"statement", improved ? "adaptation improved the " + s.objective + " objective under this environment"
                                                    : "adaptation did NOT improve the " + s.objective + " objective under this environment: " +
                                                          (s.objective == "net-energy" ? "its control consumption and tracking losses outweigh what retuning gained"
                                                                                       : "the fixed resonator did at least as well")}};
        if (!improved)
            warnings.push_back("adaptation did not improve the selected objective; see 'comparison'");
    }
    if (s.loop.enabled && s.loop.actuator.idealized)
        warnings.push_back("the tuning input is an idealized control input: no physical mechanism is modelled behind the actuator's limits, lag and power");
    out["warnings"] = warnings;
    out["notes"] = json::array({"passive adaptation is the plant's own nonlinearity; active adaptation is the actuator changing the tuning spring; computational "
                                "adaptation is the controller's choice of target and of the resonator to retune",
                                "an adjustment is recorded with the mean output power before and after it: 'improved' is a measured comparison, not an assumption",
                                "the loop is a model acting on a model: it drives no hardware"});
    return out;
}

// --- tunable band gap -------------------------------------------------------------------------

RJ normalizeBandgap(const json& study, mechanics::MassInMassCell* cell, std::vector<double>* stiffnesses, int* cells, double* probe)
{
    try {
        onlyKeys(study, {"kind", "name", "id", "cell", "tuning", "cells", "probeHz"}, "a tunable-bandgap study");
        if (!study.contains("cell") || !study.contains("tuning"))
            return RJ::failure("a tunable-bandgap study needs a cell and a tuning range");
        const json c = study.at("cell");
        onlyKeys(c, {"hostMass", "hostStiffness", "resonatorMass", "resonatorStiffness", "spacing", "resonatorLossFactor"}, "the cell");
        mechanics::MassInMassCell m;
        m.hostMass = required(c, "hostMass", "the cell");
        m.hostStiffness = required(c, "hostStiffness", "the cell");
        m.resonatorMass = required(c, "resonatorMass", "the cell");
        m.resonatorStiffness = required(c, "resonatorStiffness", "the cell");
        m.spacing = numberAt(c, "spacing", 1.0);
        m.resonatorLossFactor = numberAt(c, "resonatorLossFactor", 0.0);
        if (Status s = m.validate(); !s)
            return RJ::failure(s.message());
        const json t = study.at("tuning");
        onlyKeys(t, {"from", "to", "points"}, "the tuning range");
        const double from = required(t, "from", "the tuning range"), to = required(t, "to", "the tuning range");
        const int points = integerAt(t, "points", 9);
        if (!(from > 0.0) || !(to > from) || points < 2 || points > 200)
            return RJ::failure("the tuning range of the resonator stiffness needs 0 < from < to and 2 to 200 points");
        const int n = integerAt(study, "cells", 12);
        if (n < 2 || n > 400)
            return RJ::failure("the finite chain has 2 to 400 cells");
        const double f = numberAt(study, "probeHz", mechanics::localResonanceHz(m) * 1.05);
        if (!(f > 0.0))
            return RJ::failure("the probe frequency must be positive");
        if (cell)
            *cell = m;
        if (stiffnesses)
            for (int i = 0; i < points; ++i)
                stiffnesses->push_back(from + (to - from) * i / (points - 1));
        if (cells)
            *cells = n;
        if (probe)
            *probe = f;
        json normalized = {{"kind", "tunable-bandgap"},
                           {"name", study.value("name", std::string("Tunable band gap"))},
                           {"cell", {{"hostMass", m.hostMass}, {"hostStiffness", m.hostStiffness}, {"resonatorMass", m.resonatorMass},
                                     {"resonatorStiffness", m.resonatorStiffness}, {"spacing", m.spacing}, {"resonatorLossFactor", m.resonatorLossFactor}}},
                           {"tuning", {{"from", from}, {"to", to}, {"points", points}}},
                           {"cells", n},
                           {"probeHz", f}};
        if (study.contains("id"))
            normalized["id"] = study.at("id");
        return normalized;
    } catch (const std::exception& e) {
        return RJ::failure(e.what());
    }
}

RJ runBandgap(const json& study, JobContext*)
{
    mechanics::MassInMassCell cell;
    std::vector<double> stiffnesses;
    int cells = 0;
    double probe = 0.0;
    auto normalized = normalizeBandgap(study, &cell, &stiffnesses, &cells, &probe);
    if (!normalized)
        return RJ::failure(normalized.message());
    std::vector<double> lower, upper, local, transmission, attenuation;
    std::vector<bool> probeInGap;
    for (double k2 : stiffnesses) {
        mechanics::MassInMassCell c = cell;
        c.resonatorStiffness = k2;
        const mechanics::LatticeGap gap = mechanics::massInMassGap(c);
        lower.push_back(gap.lowerHz);
        upper.push_back(gap.upperHz);
        local.push_back(mechanics::localResonanceHz(c));
        probeInGap.push_back(probe > gap.lowerHz && probe < gap.upperHz);
        // The finite chain: the first host mass is driven, the last one's displacement over the first's.
        const oscillators::Network chain = mechanics::massInMassChain(c, cells);
        std::vector<std::complex<double>> force(static_cast<size_t>(chain.size()), 0.0);
        force[0] = 1.0;
        auto response = oscillators::drivenResponse(chain, force, {probe});
        if (!response)
            return RJ::failure("the finite chain could not be solved: " + response.message());
        const auto& x = response.value()[0].displacement;
        // Host masses are the even coordinates of the chain (host, resonator, host, ...).
        const double first = std::abs(x[0]), last = std::abs(x[static_cast<size_t>(2 * (cells - 1))]);
        transmission.push_back(first > 0.0 ? last / first : 0.0);
        // The infinite lattice's decay per cell at the probe: Im of the Bloch wavenumber times the spacing.
        attenuation.push_back(std::abs(mechanics::massInMassBlochWavenumber(c, probe).imag()) * c.spacing);
    }
    return json{{"format", kAdaptiveResultFormat},
                {"version", kAdaptiveResultVersion},
                {"kind", "tunable-bandgap"},
                {"study", normalized.value()},
                {"provenance", "computed (dispersion relation of the infinite lattice and the harmonic response of a finite chain; no measurement)"},
                {"variation", "static parameter variation: each resonator stiffness is a separate steady configuration. A stiffness that changes in time, the "
                              "mechanism that would change it and its energy are not modelled for the lattice"},
                {"units", {{"resonatorStiffness", "N/m"}, {"frequency", "Hz"}, {"transmission", "1"}, {"attenuationPerCell", "Np"}}},
                {"curves", {{"resonatorStiffness", stiffnesses}, {"gapLowerHz", lower}, {"gapUpperHz", upper}, {"localResonanceHz", local},
                            {"transmission", transmission}, {"attenuationPerCell", attenuation}, {"probeInGap", probeInGap}}},
                {"metrics", {{"gapLowerHzFrom", lower.front()}, {"gapLowerHzTo", lower.back()}, {"gapUpperHzFrom", upper.front()}, {"gapUpperHzTo", upper.back()},
                             {"transmissionMinimum", *std::min_element(transmission.begin(), transmission.end())},
                             {"transmissionMaximum", *std::max_element(transmission.begin(), transmission.end())}}},
                {"warnings", json::array()},
                {"notes", json::array({"the gap edges come from the dispersion relation; the transmission from a chain of the stated number of cells driven at its first mass",
                                       "transmission is the last host mass's displacement over the first's at the probe frequency"})}};
}

}  // namespace

void registerSystemStudyKinds(std::vector<AdaptiveStudyKind>& kinds)
{
    kinds.push_back({"adaptive-resonator", "Adaptive resonator: tracking and retuning",
                     "A resonator with a tuning spring in a loop of a sensor, a resonance tracker, a decision rule, an actuator and a tuning mechanism, under a "
                     "changing base excitation: what the loop estimated and commanded, how the resonance followed, every adjustment with the output power "
                     "before and after it, the control energy by term, and the same plant without the loop for comparison.",
                     {{"plant", "units (mass, damping, stiffness, cubic, coupling, capacitance, load, tuning {minimum, maximum, base}) and coupling springs"},
                      {"loop", "sensed, sensor, tracker, actuator, mechanism (idealized, preload, shunt), unit, controlPeriod, deadbandHz, minimumConfidence, requireLock, "
                               "compensateLatency, target, verifySeconds, sensorPower, electronicsPower, standbyPower; omitted or enabled false: no loop"},
                      {"environment", "baseAcceleration (an excitation: schedules, tones, broadband) and stiffnessDrift"},
                      {"duration", "s"},
                      {"boundary", "which control terms count against the output, and the conditioning efficiency"},
                      {"objective", "net-energy, absorbed-energy or tracking"},
                      {"compareWithFixed", "also run the plant without the loop (default true)"}},
                     "the steady harmonic solution of the piezoelectric harvester (mechanics); adiabatic invariance of a slowly tuned oscillator",
                     [](const json& study) -> RJ {
                         auto s = parseResonator(study);
                         return s ? RJ(s.value().normalized) : RJ::failure(s.message());
                     },
                     runResonator});
    kinds.push_back({"tunable-bandgap", "Tunable band gap of a locally resonant lattice",
                     "A mass-in-mass lattice whose resonator stiffness is varied: the band gap from the dispersion relation and the transmission of a finite "
                     "chain at a probe frequency, for each stiffness. A static parameter variation, labelled as such.",
                     {{"cell", "hostMass, hostStiffness, resonatorMass, resonatorStiffness, spacing, resonatorLossFactor"},
                      {"tuning", "the resonator stiffness {from, to, points}"},
                      {"cells", "of the finite chain (default 12)"},
                      {"probeHz", "the frequency at which the chain's transmission is evaluated"}},
                     "the negative-mass band [f2, f2 sqrt(1 + m2 / m1)] of the mass-in-mass lattice; the Bloch decay per cell",
                     [](const json& study) { return normalizeBandgap(study, nullptr, nullptr, nullptr, nullptr); }, runBandgap});
}

}  // namespace resonant::coupling::adaptive
