#include "coupling/HarvesterStudy.h"

#include "coupling/EnergyHarvesterResponse.h"
#include "coupling/EnergyHarvesterWorkspace.h"
#include "coupling/HarvesterAccounting.h"
#include "coupling/HarvesterComparison.h"
#include "coupling/HarvesterLaboratory.h"
#include "coupling/HarvesterOptimization.h"
#include "foundation/Time.h"
#include "laboratory/Laboratory.h"
#include "optimization/Engine.h"
#include "optimization/Persistence.h"
#include "optimization/Robust.h"
#include "optimization/Sensitivity.h"
#include "project/Project.h"

#include <cmath>
#include <cstdio>
#include <sstream>

namespace resonant::coupling {

using nlohmann::json;
namespace opt = optimization;

namespace {

std::string number(double v, int digits = 4)
{
    char b[48];
    std::snprintf(b, sizeof b, "%.*g", digits, v);
    return b;
}

HarvesterDevice withStage(const HarvesterDevice& d, HarvesterStage stage, const json& form)
{
    auto changed = withHarvesterStage(d, stage, form);
    return changed.ok() ? changed.take() : d;
}

json gradedSubstrate()
{
    return json::array({{{"layer", 0},
                         {"kind", "graded"},
                         {"basis", "aluminium at the back face to brass at the transducer: an illustrative functionally graded substrate (handbook moduli)"},
                         {"parameters",
                          {{"constituents",
                            {{{"name", "aluminium"}, {"youngsModulus", 70e9}, {"poissonRatio", 0.33}, {"density", 2700.0}},
                             {{"name", "brass"}, {"youngsModulus", 100e9}, {"poissonRatio", 0.33}, {"density", 8500.0}}}},
                           {"fraction", {{"kind", "power-law"}, {"from", 0.0}, {"to", 1.0}, {"exponent", 2.0}}},
                           {"sublayers", 20},
                           {"method", "hill"},
                           {"lossFactor", 0.002}}}},
                        {{"layer", 1}, {"kind", "homogeneous"}}});
}

json latticeSubstrate()
{
    return json::array({{{"layer", 0},
                         {"kind", "lattice"},
                         {"basis", "a brass octet-truss lattice at 30 % relative density: illustrative, homogenized by its family's stiffness law"},
                         {"parameters",
                          {{"family", "octet-truss"},
                           {"relativeDensity", 0.3},
                           {"solid", {{"name", "brass"}, {"youngsModulus", 100e9}, {"density", 8500.0}}},
                           {"poissonRatio", 0.3},
                           {"cellSize", 20e-6},
                           {"lossFactor", 0.002}}}},
                        {{"layer", 1}, {"kind", "homogeneous"}}});
}

json comparisonJson(const HarvesterComparison& c, const std::vector<HarvesterDesign>& designs)
{
    json j = c.toJson();
    for (size_t i = 0; i < designs.size() && i < j["designs"].size(); ++i)
        j["designs"][i]["definition"] = designs[i].device.toJson();
    return j;
}

Result<HarvesterComparison> compare(const std::vector<HarvesterDesign>& designs, const HarvesterStudyOptions& o)
{
    HarvesterComparisonOptions c;
    c.startHz = o.startHz;
    c.endHz = o.endHz;
    c.points = o.points;
    c.bandwidthFraction = 0.5;
    c.interval = 3600.0;  // an hour of the steady incident sound
    return compareHarvesterDesigns(designs, c);
}

}  // namespace

namespace {

json studyInputs(const HarvesterDevice& d, const HarvesterStudyOptions& o)
{
    return {{"definition", d.toJson()},
            {"options", {{"startHz", o.startHz}, {"endHz", o.endHz}, {"points", o.points}, {"optimizationEvaluations", o.optimizationEvaluations},
                         {"robustSamples", o.robustSamples}, {"optimizationPoints", o.optimizationPoints}}}};
}

}  // namespace

std::string harvesterStudyRunId(const HarvesterDevice& device, const HarvesterStudyOptions& options)
{
    return "reh-study-" + laboratory::fingerprint(studyInputs(device, options));
}

json HarvesterStudy::toJson() const
{
    return {{"format", "resonant.energy-harvester-study"}, {"version", 1}, {"title", title}, {"runId", runId}, {"created", created},
            {"device", device}, {"revision", revision}, {"parts", parts}};
}

Result<HarvesterStudy> runHarvesterStudy(const HarvesterDevice& baseline, const HarvesterStudyOptions& o)
{
    using R = Result<HarvesterStudy>;
    if (Status v = baseline.validate(); !v)
        return R::failure(v.message());
    if (baseline.collector.kind != "helmholtz")
        return R::failure("the reference study is of a device with a Helmholtz collector (its conventional resonator)");
    if (!(o.startHz > 0.0 && o.endHz > o.startHz) || o.points < 3)
        return R::failure("the study's range is 0 < start < end with at least three frequencies");
    HarvesterStudy s;
    s.device = baseline.id;
    s.revision = baseline.revision;
    s.created = utcNowIso8601();
    s.runId = harvesterStudyRunId(baseline, o);
    json& p = s.parts;
    p["inputs"] = studyInputs(baseline, o)["options"];

    // 1-4: what follows from the definition.
    auto described = describeHarvester(baseline);
    if (!described)
        return R::failure(described.message());
    const json d = described.value().toJson();
    p["environment"] = {{"incident", d["incident"]}, {"medium", baseline.system.medium.name}, {"boundary", d["boundary"]}, {"aperture", d["aperture"]},
                        {"computedBy", "describeHarvester (the definition)"}};
    p["resonator"] = {{"collector", baseline.toJson()["collector"]}, {"cantilever", d["resonator"]}, {"stages", d["stages"]}};
    p["transducer"] = baseline.toJson()["system"]["transducers"];
    p["load"] = baseline.toJson()["system"]["circuit"];
    p["parameters"] = d["parameters"];
    p["fidelity"] = d["fidelityStatement"];

    // 6: the frequency response (first: it gives the power resonance the ledger is taken at).
    auto fr = harvesterFrequencyResponse(baseline, o.startHz, o.endHz, o.points);
    if (!fr)
        return R::failure("the frequency response: " + fr.message());
    p["frequencyResponse"] = fr.value().toJson();
    // 5: the ledger and the diagnostics at the power resonance.
    auto atPeak = solveHarvesterHarmonic(baseline, fr.value().powerResonance);
    if (!atPeak)
        return R::failure(atPeak.message());
    p["ledger"] = {{"frequency", fr.value().powerResonance},
                   {"steadyState", atPeak.value().toJson()},
                   {"ledger", harvesterLedger(atPeak.value()).toJson()},
                   {"diagnostics", harvesterDiagnostics(baseline, atPeak.value()).toJson()}};

    // 7: material architecture.
    const std::vector<HarvesterDesign> materials = {
        {"homogeneous", "REH-1: homogeneous brass substrate", "conventional", baseline},
        {"graded", "graded aluminium-to-brass substrate", "architected", withStage(baseline, HarvesterStage::Material, gradedSubstrate())},
        {"lattice", "brass octet-truss lattice substrate (30 %)", "architected", withStage(baseline, HarvesterStage::Material, latticeSubstrate())}};
    auto m = compare(materials, o);
    if (!m)
        return R::failure("the material comparison: " + m.message());
    p["materials"] = comparisonJson(m.value(), materials);

    // 8: engineered propagation, with the same cantilever.
    const HarvesterDevice face = withStage(baseline, HarvesterStage::Collection, {{"kind", "baffle"}});
    const std::vector<HarvesterDesign> structures = {
        {"helmholtz", "REH-1: behind the Helmholtz resonator", "conventional", baseline},
        {"face", "the cantilever flush in the wall", "other", face},
        {"quarter-wave", "the face closing a quarter-wave channel (radius 20 mm, 0.38 m)", "metamaterial-assisted",
         withStage(face, HarvesterStage::Structure, {{"kind", "duct"}, {"parameters", {{"radius", 0.02}, {"length", 0.38}}}})},
        {"resonator-duct", "the face behind a locally resonant channel (three Helmholtz side branches)", "metamaterial-assisted",
         withStage(face, HarvesterStage::Structure,
                   {{"kind", "resonator-duct"},
                    {"parameters",
                     {{"radius", 0.02},
                      {"spacing", 0.05},
                      {"cells", 3},
                      {"resonator", {{"neckRadius", 0.004}, {"neckLength", 0.006}, {"cavityRadius", 0.015}, {"cavityLength", 0.03}}}}}})}};
    auto st = compare(structures, o);
    if (!st)
        return R::failure("the structure comparison: " + st.message());
    p["structures"] = comparisonJson(st.value(), structures);

    // 9: the optimization run, on a scratch project holding the device.
    auto project = Project::createNew("reh-study");
    HarvesterWorkspace w;
    if (Status put = w.put(baseline); !put)
        return R::failure(put.message());
    storeHarvesterWorkspace(*project, w);
    const opt::ProblemTemplate* t = opt::AdapterRegistry::instance().findTemplate("harvester.load-and-tuning");
    if (!t)
        return R::failure("the optimization template harvester.load-and-tuning is not registered");
    auto created = t->create(*project);
    if (!created)
        return R::failure(created.message());
    auto problem = opt::problemFromJson(created.value());
    if (!problem)
        return R::failure(problem.message());
    opt::OptimizationProblem prob = problem.take();
    // Beyond the template's load and tuning: the neck (its viscous loss), the beam's length and the transducer layer's
    // thickness, each within half to one and a half times its value; the lumped model's validity stays required.
    prob.id = "reh-study-optimization";
    prob.name = "REH-1: load, collector and cantilever for the most power";
    prob.adapterConfig["range"] = {o.startHz, o.endHz};
    prob.adapterConfig["points"] = o.optimizationPoints;
    prob.algorithm.maxEvaluations = o.optimizationEvaluations;
    auto evaluator = opt::AdapterRegistry::instance().bind(prob.adapterId, opt::designSnapshot(*project), prob.adapterConfig);
    if (!evaluator)
        return R::failure(evaluator.message());
    for (const char* binding : {"harvester/collector.helmholtz.neckRadius", "harvester/resonator.length", "harvester/resonator.layers.1.thickness"}) {
        const opt::DesignVariable* v = evaluator.value()->capabilities().variable(binding);
        if (!v)
            continue;
        opt::DesignVariable x = *v;
        x.lower = 0.5 * x.initial;
        x.upper = 1.5 * x.initial;
        prob.space.variables.push_back(x);
    }
    if (Status v = prob.validateAgainst(evaluator.value()->capabilities()); !v)
        return R::failure(v.message());
    opt::RunOptions ro;
    ro.runId = s.runId + "-optimization";
    auto run = opt::runOptimization(prob, evaluator.value(), ro);
    if (!run)
        return R::failure("the optimization: " + run.message());
    if (!run.value().best)
        return R::failure("the optimization found no feasible design");
    const opt::Candidate& best = run.value().candidates[*run.value().best];
    HarvesterDevice optimized = baseline;
    for (const auto& [id, value] : best.point.values) {
        auto changed = withHarvesterParameter(optimized, id, value);
        if (!changed)
            return R::failure(changed.message());
        optimized = changed.take();
    }
    optimized.id = baseline.id + "-optimized";
    optimized.name = baseline.name + " (load, collector and cantilever optimized)";
    optimized.provenance = "optimization " + ro.runId + " (" + prob.algorithm.algorithm + ", " + std::to_string(run.value().candidates.size()) +
                           " candidates) of " + baseline.id + " revision " + baseline.revision;
    const double resonance = best.evaluation.quantities.at("powerResonance");
    std::vector<double> loads;
    for (int i = 0; i <= 80; ++i)
        loads.push_back(optimized.system.circuit.resistance * std::pow(10.0, -1.0 + i / 40.0));
    auto sweep = harvesterLoadSweep(optimized, resonance, loads);
    if (!sweep)
        return R::failure("the optimum's verification: " + sweep.message());
    // Where the optimum lies against the lumped collector's validity (k max(2R, L) <= 0.5, RES-REH-031).
    const auto& hh = optimized.collector.helmholtz;
    const double kSize = 2.0 * 3.14159265358979323846 * resonance / optimized.system.medium.soundSpeed * std::max(2.0 * hh.cavityRadius, hh.cavityLength);
    json history = json::array();
    int feasible = 0, infeasible = 0;
    for (const auto& c : run.value().candidates) {
        c.feasible ? ++feasible : ++infeasible;
        history.push_back({{"id", c.id}, {"feasible", c.feasible}, {"values", c.point.values},
                           {"loadPower", c.evaluation.quantities.count("loadPower") ? c.evaluation.quantities.at("loadPower") : 0.0}});
    }
    const std::vector<HarvesterDesign> before = {{"baseline", "REH-1 baseline", "conventional", baseline},
                                                 {"optimized", "REH-1 optimized (load, collector and cantilever)", "integrated", optimized}};
    auto versus = compare(before, o);
    if (!versus)
        return R::failure("the optimum's comparison: " + versus.message());
    p["optimization"] = {{"problem", opt::toJson(prob)},
                         {"run", {{"id", ro.runId},
                                  {"algorithm", prob.algorithm.algorithm},
                                  {"candidates", run.value().candidates.size()},
                                  {"feasible", feasible},
                                  {"infeasible", infeasible},
                                  {"termination", run.value().termination.reason},
                                  {"best", best.id},
                                  {"values", best.point.values},
                                  {"quantities", best.evaluation.quantities}}},
                         {"history", history},
                         {"verification",
                          {{"method", "a direct load sweep of the optimized device at its power resonance (harvesterLoadSweep), a separate code path"},
                           {"frequency", resonance},
                           {"optimalResistance", sweep.value().optimalResistance},
                           {"optimalPower", sweep.value().optimalPower},
                           {"engineResistance", optimized.system.circuit.resistance},
                           {"enginePower", best.evaluation.quantities.at("loadPower")},
                           {"agreement", std::abs(sweep.value().optimalResistance - optimized.system.circuit.resistance) / sweep.value().optimalResistance}}},
                         {"validity",
                          {{"cavityKSize", kSize},
                           {"limit", 0.5},
                           {"atLimit", kSize > 0.45},
                           {"statement", kSize > 0.45 ? "the optimum lies at the lumped collector's validity limit: a larger cavity is outside the model, "
                                                         "not shown to be a worse design"
                                                       : "the optimum lies inside the lumped collector's validity"}}},
                         {"comparison", comparisonJson(versus.value(), before)},
                         {"optimized", optimized.toJson()}};

    // 10: sensitivity at the optimum and robustness over stated tolerances.
    opt::ServiceOptions so;
    so.runId = s.runId + "-sensitivity";
    opt::EvaluationService service(prob, evaluator.value(), so);
    // At the baseline (where the beam's and the neck's derivatives are not zero) and at the optimum (where the first
    // derivatives nearly vanish: the engine marks a derivative whose one-sided differences disagree as unreliable).
    opt::DesignPoint start;
    for (const auto& v : prob.space.variables)
        start.values[v.id] = v.initial;
    auto sensitivity = [&](const opt::DesignPoint& at) {
        const opt::SensitivityReport r = opt::localSensitivity(service, at, 0.01);
        json entries = json::array();
        for (const auto& e : r.entries)
            entries.push_back({{"variable", e.variable}, {"objective", e.objective}, {"unit", e.unit}, {"derivative", e.derivative},
                               {"normalized", e.normalized}, {"reliable", e.reliable}, {"note", e.note}});
        return json{{"entries", entries}, {"ranking", r.ranking}, {"negligible", r.negligible}, {"warnings", r.warnings}};
    };
    const json atBaseline = sensitivity(start), atOptimum = sensitivity(best.point);
    opt::OptimizationProblem robust = prob;
    robust.robust.enabled = true;
    robust.robust.samples = o.robustSamples;
    robust.robust.parameters.push_back({"harvester/resonator.dampingRatio", "damping ratio", opt::Distribution::Uniform, 0.5, true, 3.0,
                                        "an assumed +/- 50 % on the stated modal damping ratio (no measurement)"});
    robust.robust.parameters.push_back({"harvester/resonator.layers.1.youngsModulus", "PZT-5A modulus", opt::Distribution::Uniform, 0.1, true, 3.0,
                                        "PZT-5A batches differ by about 10 % (handbook spread)"});
    if (Status v = robust.validateAgainst(evaluator.value()->capabilities()); !v)
        return R::failure(v.message());
    json uncertainty = json::object();
    for (const auto& [label, point] : {std::pair<const char*, opt::DesignPoint>{"optimized", best.point}}) {
        auto rep = opt::assessRobustness(robust, evaluator.value(), point);
        if (!rep)
            return R::failure("the robustness: " + rep.message());
        if (rep.value().robust.robust) {
            const auto& r = *rep.value().robust.robust;
            uncertainty[label] = {{"samples", r.samples}, {"nominal", rep.value().nominal.evaluation.quantities.at("loadPower")},
                                  {"mean", r.mean.front()}, {"stddev", r.stddev.front()}, {"minimum", r.minimum.front()}, {"maximum", r.maximum.front()},
                                  {"measure", r.measure}, {"notes", rep.value().notes}};
        }
    }
    json tolerances = json::array();
    for (const auto& u : robust.robust.parameters)
        tolerances.push_back({{"binding", u.binding}, {"label", u.label}, {"distribution", "uniform"}, {"halfWidth", u.width}, {"relative", u.relative},
                              {"source", u.source}});
    p["sensitivity"] = {{"local", {{"step", 0.01},
                                   {"baseline", atBaseline},
                                   {"optimum", atOptimum},
                                   {"method", "central finite differences of the load power at the baseline and at the optimum (optimization/Sensitivity)"}}},
                        {"uncertainty", uncertainty},
                        {"tolerances", tolerances},
                        {"method", "Latin-hypercube samples of the stated tolerances (optimization/Robust assessRobustness)"}};

    // 11: the measurement that would validate it.
    const double f0 = fr.value().powerResonance;
    p["measurement"] = {
        {"laboratoryModel", kHarvesterLabModel},
        {"configuration", {{"device", baseline.id}, {"output", "voltage"}}},
        {"sensors",
         json::array({{{"quantity", "voltage"}, {"where", "across the load resistor"}, {"output", "voltage"}},
                      {{"quantity", "current"}, {"where", "in series with the load (or v / R)"}, {"output", "current"}},
                      {{"quantity", "acceleration"}, {"where", "an accelerometer at the cantilever's tip (its mass adds to the tip)"}, {"output", "acceleration"}},
                      {{"quantity", "pressure"}, {"where", "a probe microphone in the Helmholtz cavity"}, {"output", "cavity-pressure"}},
                      {{"quantity", "pressure"}, {"where", "the reference microphone at the aperture with the device blocked or absent"}, {"output", "incident-pressure"}},
                      {{"quantity", "impedance"}, {"where", "an impedance analyzer at the terminals, sound off"}, {"output", "impedance"}}})},
        {"excitation", "a stepped sine at constant incident level (" + number(described.value().soundPressureLevel, 4) + " dB re 20 uPa), normal incidence"},
        {"range", {{"from", 0.9 * fr.value().powerPeaks.front()}, {"to", 1.1 * fr.value().powerPeaks.back()}, {"step", 0.5}, {"unit", "Hz"}}},
        {"parameters", {"resonator.dampingRatio", "transducers.0.d31"}},
        {"roles", {{"calibration", "one sweep, imported with role calibration"}, {"validation", "an independent repeat (other day or other frequencies), role validation; never the calibration data"}}},
        {"record", {"instrument", "acquisition", "sample rate", "calibration", "uncertainty", "sensor", "excitation", "environment", "frequency reference"}},
        {"status", "unvalidated against experiment: no measurement of REH-1 exists"},
        {"powerResonance", f0}};

    p["limitations"] = {"REH-1 is an illustrative design with handbook constants: nothing is measured, and the device is unvalidated against experiment",
                        "the incident wave is prescribed: the device does not act back on its source",
                        "reduced-order models: the lumped Helmholtz collector (valid for k a << 1), the cantilever's first bending mode, linear piezoelectricity",
                        "the structures are plane-wave channels; the architected layers are homogenized (graded by sublayers, lattices by their family's law)",
                        "the optimization and the robustness use the same reduced-order model; a candidate outside its validity is rejected, not extrapolated",
                        "no thermal, nonlinear or fatigue behaviour is modelled"};
    p["assumptions"] = described.value().toJson().value("assumptions", json::array());
    return s;
}

// --- the report and the exports ---------------------------------------------------------------------------

namespace {

double val(const json& q)
{
    if (q.is_number())
        return q.get<double>();
    if (q.is_object() && q.contains("value") && q["value"].is_number())
        return q["value"].get<double>();
    return 0.0;
}

std::string table(const json& designs)
{
    std::string t = "| Design | Category | Power resonance (Hz) | Load power (W) | Useful band (Hz) | Overall efficiency | Mass (kg) | Gain = availability x "
                    "collection x coupling x conversion x delivery |\n|---|---|---|---|---|---|---|---|\n";
    for (const json& d : designs) {
        const json g = d.value("gain", json::object());
        t += "| " + d.value("label", std::string()) + " | " + d.value("category", std::string()) + " | " + number(val(d["powerResonance"])) + " | " +
             number(val(d["loadPower"])) + " | " + number(val(d["bandwidth"])) + " | " + number(d.value("overallEfficiency", 0.0)) + " | " +
             number(val(d["mass"])) + " | " + number(g.value("overall", 0.0), 3) + " = " + number(g.value("availability", 0.0), 3) + " x " +
             number(g.value("collection", 0.0), 3) + " x " + number(g.value("coupling", 0.0), 3) + " x " + number(g.value("conversion", 0.0), 3) + " x " +
             number(g.value("delivery", 0.0), 3) + " |\n";
    }
    return t;
}

std::string markdown(const HarvesterStudy& s)
{
    const json& p = s.parts;
    std::ostringstream o;
    o << "# " << s.title << "\n\n";
    o << "Study run `" << s.runId << "` of device `" << s.device << "` revision " << s.revision << ", " << s.created << ".\n\n";
    o << "**Status against experiment: unvalidated.** Every number below is **calculated** by the application's reduced-order models in this run; "
         "values marked *assumed* or *literature* are inputs; **nothing is an experimental observation**.\n\n";
    o << "## 1. Device description\n\n" << p.value("fidelity", std::string()) << "\n\n";
    o << "| Stage | Kind | Model | Fidelity |\n|---|---|---|---|\n";
    for (const json& st : p["resonator"].value("stages", json::array()))
        o << "| " << st.value("stage", std::string()) << " | " << st.value("kind", std::string()) << " | " << st.value("model", std::string()) << " | "
          << st.value("fidelity", std::string()) << " |\n";
    o << "\n## 2. Geometry and material architecture\n\n| Parameter | Value | Unit | Basis |\n|---|---|---|---|\n";
    for (const json& q : p.value("parameters", json::array()))
        o << "| " << q.value("label", std::string()) << " (`" << q.value("path", std::string()) << "`) | " << number(q.value("value", 0.0), 6) << " | "
          << q.value("unit", std::string()) << " | " << q.value("basis", std::string()) << " |\n";
    const json inc = p["environment"]["incident"], ap = p["environment"]["aperture"];
    o << "\n## 3. Acoustic environment\n\n";
    o << "- Incident: " << number(val(inc["pressureRms"])) << " Pa rms (" << number(val(inc["soundPressureLevel"])) << " dB re 20 uPa) at "
      << number(val(inc["frequency"])) << " Hz, " << (inc.value("planeWave", false) ? "a plane wave" : "not a plane wave") << ", in "
      << p["environment"].value("medium", std::string()) << " (calculated from the definition).\n";
    o << "- Active intensity into the aperture: " << number(val(inc["intensity"])) << " W/m^2; wavelength " << number(val(inc["wavelength"])) << " m.\n";
    o << "- Available power of the compact aperture: " << number(val(ap["availablePower"])) << " W (I lambda^2 / 2 pi); the aperture's area "
      << number(val(ap["area"])) << " m^2.\n\n";
    o << "## 4. Mechanical, piezoelectric and electrical models\n\n";
    o << "- Collector: `" << p["resonator"]["collector"].dump() << "`\n- Transducer: `" << p["transducer"].dump() << "`\n- Load: `" << p["load"].dump()
      << "`\n\n";
    o << "## 5. Solver configuration and model fidelity\n\n";
    o << "- Range " << number(p["inputs"].value("startHz", 0.0)) << " to " << number(p["inputs"].value("endHz", 0.0)) << " Hz, "
      << p["inputs"].value("points", 0) << " frequencies; the power peaks refined by golden section; resistances of the collector at each frequency.\n";
    o << "- Fidelity: reduced-order (the lumped collector, the cantilever's first mode, linear), partially coupled (the incident wave prescribed).\n\n";
    o << "## 6. Assumptions and exclusions\n\n";
    for (const json& a : p.value("assumptions", json::array()))
        o << "- " << (a.is_string() ? a.get<std::string>() : a.dump()) << "\n";
    const json fr = p["frequencyResponse"];
    o << "\n## 7. Frequency response (calculated)\n\n";
    o << "- Power peaks:";
    for (const json& x : fr.value("powerPeaks", json::array()))
        o << " " << number(x.get<double>()) << " Hz";
    o << "; the largest " << number(val(fr["peakPower"])) << " W at " << number(val(fr["powerResonance"])) << " Hz.\n";
    o << "- Coupled natural frequencies (terminals shorted):";
    for (const json& x : fr["natural"].value("shorted", json::array()))
        o << " " << number(x.get<double>()) << " Hz";
    o << ".\n\n";
    const json led = p["ledger"], ss = led["steadyState"], dg = led["diagnostics"];
    o << "## 8. Electrical output and energy accounting (calculated, at " << number(led.value("frequency", 0.0)) << " Hz)\n\n";
    o << "| Term | W |\n|---|---|\n";
    for (const auto& [k, v] : ss["powers"].items())
        if (val(v) != 0.0 || v.is_object())
            o << "| " << k << " | " << number(val(v)) << " |\n";
    o << "\nRatios:\n\n";
    for (const json& r : ss.value("ratios", json::array()))
        o << "- " << r.value("name", std::string()) << ": " << number(r.value("value", 0.0)) << " (" << r.value("numerator", std::string()) << " over "
          << r.value("denominator", std::string()) << ")\n";
    o << "\nConservation: input " << number(dg.value("input", 0.0)) << " W, residual " << number(dg.value("absoluteResidual", 0.0)) << " W (relative "
      << number(dg.value("relativeResidual", 0.0)) << "); " << dg.value("statement", std::string()) << "\n\n";
    o << "## 9. Material architecture comparison (calculated)\n\n" << table(p["materials"]["designs"]) << "\n";
    o << "## 10. Engineered propagation comparison (calculated)\n\n" << table(p["structures"]["designs"]) << "\n";
    const json op = p["optimization"], run = op["run"], ver = op["verification"];
    o << "## 11. Optimization (calculated)\n\n";
    o << "- Run `" << run.value("id", std::string()) << "`: " << run.value("algorithm", std::string()) << ", " << run.value("candidates", 0) << " candidates ("
      << run.value("feasible", 0) << " feasible, " << run.value("infeasible", 0) << " rejected), ended: " << run.value("termination", std::string()) << ".\n";
    o << "- Best `" << run.value("best", std::string()) << "`: " << run["values"].dump() << "; load power " << number(val(run["quantities"]["loadPower"]))
      << " W at " << number(val(run["quantities"]["powerResonance"])) << " Hz.\n";
    o << "- Verified independently: " << ver.value("method", std::string()) << " gives " << number(ver.value("optimalResistance", 0.0)) << " ohm for "
      << number(ver.value("optimalPower", 0.0)) << " W (the engine's " << number(ver.value("engineResistance", 0.0)) << " ohm; relative difference "
      << number(ver.value("agreement", 0.0), 2) << "; the load power is flat near its optimum resistor).\n";
    o << "- The cavity's k max(2R, L) = " << number(op["validity"].value("cavityKSize", 0.0), 3) << " against the limit 0.5: "
      << op["validity"].value("statement", std::string()) << ".\n\n";
    o << table(op["comparison"]["designs"]) << "\n";
    o << "## 12. Sensitivity and uncertainty (calculated)\n\n";
    o << "Central differences of the load power (1 % of each range). At the optimum the first derivatives nearly vanish, and the engine marks a "
         "derivative whose forward and backward differences disagree as unreliable: the optimum is flat to first order.\n\n";
    o << "| Variable | at the baseline: d(load power)/dx | normalized | reliable | at the optimum: d(load power)/dx | normalized | reliable |\n"
         "|---|---|---|---|---|---|---|\n";
    const json base = p["sensitivity"]["local"]["baseline"].value("entries", json::array());
    const json best = p["sensitivity"]["local"]["optimum"].value("entries", json::array());
    for (size_t i = 0; i < base.size(); ++i) {
        const json& a = base[i];
        const json b = i < best.size() ? best[i] : json::object();
        o << "| " << a.value("variable", std::string()) << " | " << number(a.value("derivative", 0.0)) << " " << a.value("unit", std::string()) << " | "
          << number(a.value("normalized", 0.0), 3) << " | " << (a.value("reliable", false) ? "yes" : "no") << " | " << number(b.value("derivative", 0.0)) << " | "
          << number(b.value("normalized", 0.0), 3) << " | " << (b.value("reliable", false) ? "yes" : "no") << " |\n";
    }
    for (const auto& [label, u] : p["sensitivity"]["uncertainty"].items())
        o << "\nThe " << label << " design over " << u.value("samples", 0) << " samples of the stated tolerances: load power mean "
          << number(u.value("mean", 0.0)) << " W, standard deviation " << number(u.value("stddev", 0.0)) << " W, from " << number(u.value("minimum", 0.0))
          << " to " << number(u.value("maximum", 0.0)) << " W (nominal " << number(u.value("nominal", 0.0)) << " W).\n";
    o << "\nTolerances (assumed):\n\n";
    for (const json& t : p["sensitivity"].value("tolerances", json::array()))
        o << "- " << t.value("label", std::string()) << ": uniform, +/- " << number(100.0 * t.value("halfWidth", 0.0)) << " % (" << t.value("source", std::string())
          << ")\n";
    const json ms = p["measurement"];
    o << "\n## 13. Validation status and the measurement that would validate it\n\n**" << ms.value("status", std::string()) << "**\n\n";
    o << "- Laboratory model `" << ms.value("laboratoryModel", std::string()) << "`, configuration `" << ms["configuration"].dump() << "`.\n";
    o << "- Excitation: " << ms.value("excitation", std::string()) << "; range " << number(ms["range"].value("from", 0.0)) << " to "
      << number(ms["range"].value("to", 0.0)) << " Hz in " << number(ms["range"].value("step", 0.0)) << " Hz steps.\n";
    for (const json& x : ms.value("sensors", json::array()))
        o << "- " << x.value("quantity", std::string()) << ": " << x.value("where", std::string()) << " (output `" << x.value("output", std::string()) << "`)\n";
    o << "- Calibration: " << ms["roles"].value("calibration", std::string()) << "; validation: " << ms["roles"].value("validation", std::string()) << ".\n\n";
    o << "## 14. Known limitations\n\n";
    for (const json& l : p.value("limitations", json::array()))
        o << "- " << l.get<std::string>() << "\n";
    return o.str();
}

std::string escape(const std::string& s)
{
    std::string out;
    for (char c : s)
        out += c == '<' ? std::string("&lt;") : c == '>' ? std::string("&gt;") : c == '&' ? std::string("&amp;") : std::string(1, c);
    return out;
}

// A minimal markdown-to-HTML of the report's own constructs: headings, tables, bullets, paragraphs, bold and code.
std::string html(const std::string& md, const std::string& title)
{
    std::istringstream in(md);
    std::ostringstream o;
    o << "<!doctype html>\n<html><head><meta charset=\"utf-8\"><title>" << escape(title) << "</title></head><body>\n";
    std::string line;
    bool list = false, tableOpen = false;
    auto inline_ = [](std::string t) {
        t = escape(t);
        for (const auto& [mark, open, close] : {std::tuple{std::string("**"), std::string("<strong>"), std::string("</strong>")},
                                               std::tuple{std::string("`"), std::string("<code>"), std::string("</code>")}}) {
            bool on = false;
            size_t at;
            while ((at = t.find(mark)) != std::string::npos) {
                t.replace(at, mark.size(), on ? close : open);
                on = !on;
            }
        }
        return t;
    };
    while (std::getline(in, line)) {
        const bool row = line.rfind("|", 0) == 0;
        if (!row && tableOpen) {
            o << "</table>\n";
            tableOpen = false;
        }
        if (line.rfind("- ", 0) != 0 && list) {
            o << "</ul>\n";
            list = false;
        }
        if (line.rfind("# ", 0) == 0)
            o << "<h1>" << inline_(line.substr(2)) << "</h1>\n";
        else if (line.rfind("## ", 0) == 0)
            o << "<h2>" << inline_(line.substr(3)) << "</h2>\n";
        else if (row) {
            if (line.find("|---") != std::string::npos)
                continue;
            if (!tableOpen) {
                o << "<table border=\"1\">\n";
                tableOpen = true;
            }
            o << "<tr>";
            std::string cell;
            std::istringstream cells(line.substr(1));
            while (std::getline(cells, cell, '|'))
                o << "<td>" << inline_(cell) << "</td>";
            o << "</tr>\n";
        } else if (line.rfind("- ", 0) == 0) {
            if (!list) {
                o << "<ul>\n";
                list = true;
            }
            o << "<li>" << inline_(line.substr(2)) << "</li>\n";
        } else if (!line.empty())
            o << "<p>" << inline_(line) << "</p>\n";
    }
    if (tableOpen)
        o << "</table>\n";
    if (list)
        o << "</ul>\n";
    o << "</body></html>\n";
    return o.str();
}

std::string header(const HarvesterStudy& s, const char* what)
{
    return "# " + std::string(what) + " of the study '" + s.title + "'\n# study run: " + s.runId + "\n# device: " + s.device + ", revision " + s.revision +
           "\n# created: " + s.created + "\n# provenance: calculated (reduced-order models of the application); nothing measured\n";
}

}  // namespace

Result<std::string> harvesterStudyReport(const HarvesterStudy& study, const std::string& format)
{
    if (format == "markdown")
        return markdown(study);
    if (format == "html")
        return html(markdown(study), study.title);
    return Result<std::string>::failure("the report format is markdown or html");
}

Result<std::string> harvesterStudyExport(const HarvesterStudy& s, const std::string& what)
{
    const json& p = s.parts;
    std::ostringstream o;
    if (what == "study") {
        return s.toJson().dump(2);
    }
    if (what == "frequency-response") {
        o << header(s, "The frequency response");
        const json fr = p["frequencyResponse"];
        o << "frequency [Hz], load power [W], voltage [V], current [A], tip displacement [m], aperture work [W], capture efficiency [1]\n";
        const auto& f = fr["frequency"];
        for (size_t i = 0; i < f.size(); ++i)
            o << number(f[i].get<double>(), 8) << ", " << number(fr["loadPower"][i].get<double>(), 8) << ", " << number(fr["voltage"][i].get<double>(), 8) << ", "
              << number(fr["current"][i].get<double>(), 8) << ", " << number(fr["tipDisplacement"][i].get<double>(), 8) << ", "
              << number(fr["apertureWork"][i].get<double>(), 8) << ", " << number(fr["captureEfficiency"][i].get<double>(), 8) << "\n";
        return o.str();
    }
    if (what == "comparisons") {
        o << header(s, "The design comparisons");
        o << "comparison, design, category, power resonance [Hz], load power [W], useful band [Hz], overall efficiency [1], mass [kg], gain [1]\n";
        for (const char* c : {"materials", "structures"})
            for (const json& d : p[c]["designs"])
                o << c << ", " << d.value("id", std::string()) << ", " << d.value("category", std::string()) << ", " << number(val(d["powerResonance"]), 8) << ", "
                  << number(val(d["loadPower"]), 8) << ", " << number(val(d["bandwidth"]), 8) << ", " << number(d.value("overallEfficiency", 0.0), 8) << ", "
                  << number(val(d["mass"]), 8) << ", " << number(d["gain"].value("overall", 0.0), 8) << "\n";
        for (const json& d : p["optimization"]["comparison"]["designs"])
            o << "optimization, " << d.value("id", std::string()) << ", " << d.value("category", std::string()) << ", " << number(val(d["powerResonance"]), 8)
              << ", " << number(val(d["loadPower"]), 8) << ", " << number(val(d["bandwidth"]), 8) << ", " << number(d.value("overallEfficiency", 0.0), 8) << ", "
              << number(val(d["mass"]), 8) << ", " << number(d["gain"].value("overall", 0.0), 8) << "\n";
        return o.str();
    }
    if (what == "ledger") {
        o << header(s, "The steady state's powers at the power resonance");
        o << "term, value [W]\n";
        for (const auto& [k, v] : p["ledger"]["steadyState"]["powers"].items())
            o << k << ", " << number(val(v), 10) << "\n";
        return o.str();
    }
    return Result<std::string>::failure("unknown export '" + what + "' (frequency-response, comparisons, ledger, study)");
}

}  // namespace resonant::coupling
