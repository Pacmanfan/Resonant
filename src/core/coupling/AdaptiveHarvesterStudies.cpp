// The adaptive-harvester study kind (REQ-CHAT-20261128-129, RES-ADS-023..025).
//
//   {"kind": "adaptive-harvester",
//    "harvester": {"preset": "reh-1a"} | {"lumped": {"mass", "forcingMass", "damping", "stiffness", "coupling", "capacitance", "load"}},
//    "modes": ["fixed", "passive-nonlinear", "active", "multi-resonator", "adaptive-multi"],
//    "nonlinear": {"cubic"}, "tuning": {"fraction"},
//    "array": {"count", "lowHz", "highHz", "coupling"},
//    "loop": {...as in adaptive-resonator, without "unit"; with the idealized mechanism the actuator's range follows from the tuning fraction},
//    "environment": {...}, "duration", "samples", "boundary": {...}}
//
// Every mode runs under the same environment, duration and energy boundary. The result
// lists gross output, control consumption by term and net energy per mode, and states
// which modes beat the fixed baseline on NET energy - and which do not.
#include "coupling/AdaptiveHarvester.h"
#include "coupling/AdaptiveLoopJson.h"
#include "coupling/AdaptiveStudySupport.h"

#include "simulation/Job.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace resonant::coupling::adaptive {

using nlohmann::json;
using RJ = Result<json>;

namespace {

// A number for a sentence: three significant digits (energies here are micro- to millijoules).
std::string sci(double v)
{
    char text[32];
    std::snprintf(text, sizeof text, "%.3g", v);
    return text;
}

struct HarvesterStudy {
    HarvesterModes modes;
    std::vector<std::string> names;
    AdaptiveRunOptions options;
    std::string baseline;  // where the base harvester came from
    json normalized;
};

Result<HarvesterStudy> parseHarvester(const json& study)
{
    using R = Result<HarvesterStudy>;
    try {
        onlyKeys(study, {"kind", "name", "id", "harvester", "modes", "nonlinear", "tuning", "array", "loop", "environment", "duration", "samples", "stepsPerTick", "boundary"},
                 "an adaptive-harvester study");
        HarvesterStudy s;
        const json harvester = study.value("harvester", json{{"preset", "reh-1a"}});
        onlyKeys(harvester, {"preset", "lumped"}, "the harvester");
        if (harvester.contains("lumped")) {
            const json l = harvester.at("lumped");
            onlyKeys(l, {"name", "mass", "forcingMass", "damping", "stiffness", "coupling", "capacitance", "load"}, "the lumped harvester");
            ResonatorUnit& u = s.modes.base;
            u.name = l.value("name", std::string("harvester"));
            u.mass = required(l, "mass", "the lumped harvester");
            u.forcingMass = numberAt(l, "forcingMass", 0.0);
            u.damping = required(l, "damping", "the lumped harvester");
            u.stiffness = required(l, "stiffness", "the lumped harvester");
            u.coupling = required(l, "coupling", "the lumped harvester");
            u.capacitance = required(l, "capacitance", "the lumped harvester");
            u.load = required(l, "load", "the lumped harvester");
            s.baseline = "lumped parameters given in the study";
        } else {
            if (harvester.value("preset", std::string("reh-1a")) != "reh-1a")
                return R::failure("the only harvester preset is 'reh-1a'");
            auto reference = referenceCantilever();
            if (!reference)
                return R::failure(reference.message());
            s.modes.base = reference.value().unit;
            s.baseline = "REH-1A baseline: " + reference.value().description;
        }
        AdaptivePlant check;
        check.units = {s.modes.base};
        if (Status v = check.validate(); !v)
            return R::failure(v.message());
        if (!(s.modes.base.coupling != 0.0))
            return R::failure("a harvester needs a transducer (coupling) and a load");
        if (!study.contains("environment"))
            return R::failure("an adaptive-harvester study needs an environment");
        auto options = adaptiveRunOptionsFromJson(study.at("environment"), study);
        if (!options)
            return R::failure(options.message());
        s.options = options.take();
        const json modes = study.value("modes", json::array({"fixed", "passive-nonlinear", "active", "multi-resonator"}));
        if (!modes.is_array() || modes.empty())
            return R::failure("'modes' lists the operating modes to compare");
        for (const json& m : modes) {
            if (!m.is_string())
                return R::failure("a mode is given by its name");
            if (std::find(s.names.begin(), s.names.end(), m.get<std::string>()) == s.names.end())
                s.names.push_back(m.get<std::string>());
        }
        if (std::find(s.names.begin(), s.names.end(), "fixed") == s.names.end())
            s.names.insert(s.names.begin(), "fixed");  // the baseline every comparison refers to
        const json nonlinear = study.value("nonlinear", json::object());
        onlyKeys(nonlinear, {"cubic"}, "'nonlinear'");
        s.modes.cubic = numberAt(nonlinear, "cubic", 0.0);
        const json tuning = study.value("tuning", json::object());
        onlyKeys(tuning, {"fraction"}, "'tuning'");
        s.modes.tuningFraction = numberAt(tuning, "fraction", 0.25);
        if (!(s.modes.tuningFraction > 0.0) || s.modes.tuningFraction > 4.0)
            return R::failure("the tuning fraction lies in (0, 4]");
        const json array = study.value("array", json::object());
        onlyKeys(array, {"count", "lowHz", "highHz", "coupling"}, "the array");
        s.modes.arrayCount = integerAt(array, "count", 3);
        // The band the array covers: given, or the range of the excitation's carrier.
        double lo = 0.0, hi = 0.0;
        for (const auto& p : s.options.baseAcceleration.frequencyHz) {
            lo = lo == 0.0 ? p.value : std::min(lo, p.value);
            hi = std::max(hi, p.value);
        }
        s.modes.arrayLowHz = numberAt(array, "lowHz", lo);
        s.modes.arrayHighHz = numberAt(array, "highHz", hi > lo ? hi : 1.05 * lo);
        s.modes.arrayCoupling = numberAt(array, "coupling", 0.0);
        if (s.modes.arrayCoupling < 0.0)
            return R::failure("the array's coupling stiffness must not be negative");
        // The loop of the active modes: validated against each active mode's plant below.
        json loop = study.value("loop", json(nullptr));
        const bool anyActive = std::find(s.names.begin(), s.names.end(), "active") != s.names.end() ||
                               std::find(s.names.begin(), s.names.end(), "adaptive-multi") != s.names.end();
        json loopNormalized = nullptr;
        if (anyActive) {
            if (!loop.is_object())
                return R::failure("the active modes need a 'loop' (sensor, tracker, actuator, controlPeriod ...)");
            if (loop.contains("unit"))
                return R::failure("the loop of an adaptive-harvester study names no resonator: each mode sets it");
            // Read against a tunable single harvester; the actuator's range is the idealized tuning range unless a mechanism is given.
            AdaptivePlant probe;
            probe.units = {s.modes.base};
            const bool idealized = !loop.contains("mechanism") || loop.at("mechanism").value("kind", std::string("idealized")) == "idealized";
            if (idealized) {
                if (!loop.contains("actuator"))
                    loop["actuator"] = json::object();
                loop["actuator"]["minimum"] = 0.0;
                loop["actuator"]["maximum"] = s.modes.tuningFraction * s.modes.base.stiffness;
                loop["actuator"]["initial"] = 0.0;
                probe.units[0].tunable = true;
                probe.units[0].tuningMaximum = s.modes.tuningFraction * s.modes.base.stiffness;
            } else {
                TuningMechanism mech;
                const json mj = loop.at("mechanism");
                mech.kind = mj.value("kind", std::string());
                mech.baseStiffness = numberAt(mj, "baseStiffness", 0.0);
                mech.eulerLoad = numberAt(mj, "eulerLoad", 0.0);
                mech.coupling = numberAt(mj, "coupling", 0.0);
                mech.capacitance = numberAt(mj, "capacitance", 0.0);
                if (Status v = mech.validate(); !v)
                    return R::failure(v.message());
                const json aj = loop.value("actuator", json::object());
                const double a = mech.stiffness(required(aj, "minimum", "the actuator")), b = mech.stiffness(required(aj, "maximum", "the actuator"));
                probe.units[0].tunable = true;
                probe.units[0].tuningMinimum = std::min(a, b);
                probe.units[0].tuningMaximum = std::max(a, b);
                probe.units[0].tuningBase = mech.stiffness(numberAt(aj, "initial", aj.at("minimum").get<double>()));
            }
            auto parsed = tuningLoopFromJson(loop, probe);
            if (!parsed)
                return R::failure(parsed.message());
            s.modes.loop = parsed.take();
            loopNormalized = toJson(s.modes.loop, probe);
            loopNormalized.erase("unit");
        }
        for (const std::string& name : s.names) {
            auto mode = harvesterMode(s.modes, name);
            if (!mode)
                return R::failure(mode.message());
        }
        const ResonatorUnit& u = s.modes.base;
        s.normalized = {{"kind", "adaptive-harvester"},
                        {"name", study.value("name", std::string("Adaptive resonant energy harvester"))},
                        {"harvester", {{"lumped", {{"name", u.name}, {"mass", u.mass}, {"forcingMass", u.forcingMass > 0.0 ? u.forcingMass : u.mass}, {"damping", u.damping},
                                                   {"stiffness", u.stiffness}, {"coupling", u.coupling}, {"capacitance", u.capacitance}, {"load", u.load}}}}},
                        {"modes", s.names},
                        {"nonlinear", {{"cubic", s.modes.cubic}}},
                        {"tuning", {{"fraction", s.modes.tuningFraction}}},
                        {"array", {{"count", s.modes.arrayCount}, {"lowHz", s.modes.arrayLowHz}, {"highHz", s.modes.arrayHighHz}, {"coupling", s.modes.arrayCoupling}}},
                        {"loop", loopNormalized},
                        {"environment", environmentToJson(s.options)},
                        {"duration", s.options.duration},
                        {"samples", s.options.samples},
                        {"stepsPerTick", s.options.stepsPerTick},
                        {"boundary", toJson(s.options.boundary)}};
        if (study.contains("id"))
            s.normalized["id"] = study.at("id");
        return s;
    } catch (const std::exception& e) {
        return R::failure(e.what());
    }
}

RJ runHarvester(const json& study, JobContext* context)
{
    auto parsed = parseHarvester(study);
    if (!parsed)
        return RJ::failure(parsed.message());
    const HarvesterStudy s = parsed.take();
    json cases = json::object(), table = json::array(), warnings = json::array();
    double fixedNet = 0.0, fixedGross = 0.0, bestNet = -1e300;
    std::string best;
    for (const std::string& name : s.names) {
        if (context && context->cancelRequested())
            return RJ::failure("cancelled");
        const ModeCase c = harvesterMode(s.modes, name).value();
        auto run = runAdaptive(c.plant, c.loop, s.options, context);
        if (!run)
            return RJ::failure("the " + name + " mode failed: " + run.message());
        json record = toJson(run.value(), c.plant, c.loop, s.options);
        record["description"] = c.description;
        record["adaptationKind"] = c.adaptation;
        record["mechanicallyCoupled"] = c.mechanicallyCoupled;
        record["plant"] = toJson(c.plant);
        const AdaptiveRecord& r = run.value();
        if (name == "fixed") {
            fixedNet = r.netEnergy_;
            fixedGross = r.grossEnergy_;
        }
        if (r.netEnergy_ > bestNet) {
            bestNet = r.netEnergy_;
            best = name;
        }
        table.push_back({{"mode", name},
                         {"adaptation", c.adaptation},
                         {"grossEnergy", r.grossEnergy_},
                         {"controlEnergy", r.controlEnergy_},
                         {"netEnergy", r.netEnergy_},
                         {"netAveragePower", r.netAveragePower},
                         {"trackingErrorRmsHz", r.trackingErrorRmsHz},
                         {"timeInBandFraction", r.timeInBandFraction},
                         {"peakDisplacement", r.peakDisplacement_},
                         {"retunes", r.events.size()},
                         {"ledgerResidual", r.ledgerResidual}});
        if (r.ledgerResidual > 1e-3)
            warnings.push_back("the energy ledger of the " + name + " mode closes only to " + std::to_string(r.ledgerResidual) + ": refine the steps (stepsPerTick)");
        cases[name] = std::move(record);
    }
    // Against the fixed baseline, on net energy.
    json verdicts = json::array();
    for (json& row : table) {
        const std::string name = row.at("mode");
        const double net = row.at("netEnergy"), gross = row.at("grossEnergy"), control = row.at("controlEnergy");
        row["netGainOverFixed"] = net - fixedNet;
        row["grossGainOverFixed"] = gross - fixedGross;
        row["betterThanFixed"] = name != "fixed" && net > fixedNet;
        if (name == "fixed")
            continue;
        std::string text;
        if (net > fixedNet)
            text = name + " delivers more net energy than the fixed harvester (" + sci(net) + " J against " + sci(fixedNet) + " J)";
        else if (gross > fixedGross)
            text = name + " generates more gross energy than the fixed harvester but NOT more net energy: its control consumption (" + sci(control) +
                   " J) exceeds its gain (" + sci(gross - fixedGross) + " J)";
        else
            text = name + " is NOT better than the fixed harvester under this environment (net " + sci(net) + " J against " + sci(fixedNet) + " J)";
        verdicts.push_back(text);
    }
    return json{{"format", kAdaptiveResultFormat},
                {"version", kAdaptiveResultVersion},
                {"kind", "adaptive-harvester"},
                {"study", s.normalized},
                {"provenance", "computed (simulation of lumped models; no measurement, no hardware)"},
                {"baseline", s.baseline},
                {"equivalence", "every mode sees the same base acceleration, duration and energy boundary; the array's resonators are 1/N of the single harvester each "
                                "(the same total material)"},
                {"units", {{"energy", "J"}, {"power", "W"}, {"frequency", "Hz"}, {"displacement", "m"}}},
                {"cases", cases},
                {"table", table},
                {"comparison", {{"baseline", "fixed"}, {"criterion", "net energy = conditioned gross output - control consumption inside the stated boundary"},
                                {"best", best}, {"verdicts", verdicts}}},
                {"metrics", {{"fixedNetEnergy", fixedNet}, {"bestNetEnergy", bestNet}}},
                {"warnings", warnings},
                {"notes", json::array({"a mode is better only on NET energy: more gross output with more control consumption is not an improvement",
                                       "peak stress is not computed: the lumped model gives the tip displacement, which is reported",
                                       "the acoustic field that would move the base is not modelled: the base acceleration is the environment"})}};
}

}  // namespace

void registerHarvesterStudyKinds(std::vector<AdaptiveStudyKind>& kinds)
{
    kinds.push_back({"adaptive-harvester", "REH-1A: adaptive resonant energy harvester",
                     "The piezoelectric cantilever harvester in up to five operating modes - fixed, passive nonlinear, actively tuned, a multi-resonator array, an "
                     "adaptive array - under one changing environment and one energy boundary: gross output, control consumption by term and net energy per "
                     "mode, and which modes beat the fixed baseline on net energy.",
                     {{"harvester", "preset reh-1a (the cantilever of mechanics/PiezoelectricBeam), or lumped parameters"},
                      {"modes", "fixed, passive-nonlinear, active, multi-resonator, adaptive-multi (fixed is always included)"},
                      {"nonlinear", "cubic stiffness of the passive mode"},
                      {"tuning", "fraction of the stiffness the tuning spring can add (idealized mechanism)"},
                      {"array", "count, lowHz, highHz, coupling stiffness between neighbours"},
                      {"loop", "sensor, tracker, actuator, mechanism, controlPeriod, deadbandHz, target, powers (see adaptive-resonator)"},
                      {"environment", "baseAcceleration and stiffnessDrift"},
                      {"boundary", "which control terms count, and the conditioning efficiency"}},
                     "the steady harmonic solution of the piezoelectric harvester (mechanics/PiezoelectricBeam.h) for the fixed mode",
                     [](const json& study) -> RJ {
                         auto s = parseHarvester(study);
                         return s ? RJ(s.value().normalized) : RJ::failure(s.message());
                     },
                     runHarvester});
}

}  // namespace resonant::coupling::adaptive
