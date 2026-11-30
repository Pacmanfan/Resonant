// The energy harvester in the optimization framework (Prompt 33 stage 5, REQ-CHAT-20261128-118; RES-REH-030..033):
// the adapter's variables and quantities, an optimum found by the engine and verified independently, stated limits
// and the model's validity as constraints that reject candidates with the reason, and a robust evaluation.

#include "coupling/EnergyHarvesterResponse.h"
#include "coupling/EnergyHarvesterWorkspace.h"
#include "coupling/HarvesterComparison.h"
#include "coupling/HarvesterOptimization.h"
#include "optimization/Engine.h"
#include "optimization/Persistence.h"
#include "optimization/Problem.h"
#include "optimization/Robust.h"
#include "project/Project.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>

using namespace resonant;
using namespace resonant::coupling;
using namespace resonant::optimization;
using nlohmann::json;

namespace {

std::unique_ptr<Project> harvesterProject()
{
    auto project = Project::createNew("harvester");
    HarvesterWorkspace w;
    EXPECT_TRUE(w.put(HarvesterDevice::reference()).ok());
    storeHarvesterWorkspace(*project, w);
    return project;
}

json configuration(json extra = json::object())
{
    json c = {{"device", "reh-1"}, {"range", {150.0, 320.0}}, {"points", 69}};
    for (auto& [k, v] : extra.items())
        c[k] = v;
    return c;
}

std::shared_ptr<const DesignEvaluator> adapter(const Project& p, const json& config)
{
    auto ev = bindHarvesterAdapter(designSnapshot(p), config);
    EXPECT_TRUE(ev.ok()) << ev.message();
    return ev ? ev.value() : nullptr;
}

OptimizationProblem problem(const DesignEvaluator& ev, const std::vector<std::string>& bindings, const json& config)
{
    OptimizationProblem p;
    p.id = "reh-1-problem";
    p.name = "REH-1";
    p.adapterId = kHarvesterAdapterId;
    p.adapterConfig = config;
    p.modelId = "harvester.reduced-order";
    for (const auto& b : bindings) {
        const DesignVariable* v = ev.capabilities().variable(b);
        EXPECT_NE(v, nullptr) << b;
        if (v)
            p.space.variables.push_back(*v);
    }
    return p;
}

Objective objective(const char* id, const char* quantity, Sense sense, double scale)
{
    Objective o;
    o.id = id;
    o.label = id;
    o.quantity = quantity;
    o.sense = sense;
    o.scale = scale;
    return o;
}

}  // namespace

TEST(HarvesterOptimization, TheAdapterOffersTheDeviceAndItsFiguresOfMerit)
{
    auto p = harvesterProject();
    auto ev = adapter(*p, configuration());
    ASSERT_TRUE(ev);
    const Capabilities& c = ev->capabilities();
    EXPECT_TRUE(AdapterRegistry::instance().knows(kHarvesterAdapterId));
    for (const char* b : {"harvester/collector.helmholtz.cavityLength", "harvester/collector.helmholtz.neckRadius", "harvester/resonator.length",
                          "harvester/resonator.layers.1.thickness", "harvester/transducers.0.electrodeEnd", "harvester/circuit.resistance"})
        EXPECT_NE(c.variable(b), nullptr) << b;
    // Not design variables: the wave, the medium, the boundary, a sign, a tabulated constant.
    for (const char* b : {"harvester/source.amplitude", "harvester/medium.density", "harvester/boundary.interval", "harvester/transducers.0.poling",
                          "harvester/transducers.0.d31"})
        EXPECT_EQ(c.variable(b), nullptr) << b;
    for (const char* q : {"loadPower", "usefulEnergy", "overallEfficiency", "captureEfficiency", "conversionEfficiency", "bandwidth", "mass", "powerPerMass",
                          "powerDensity", "maxStress", "maxStrain", "tipDisplacement", "voltage", "current", "constraint.violations", "validity.violations"})
        EXPECT_NE(c.quantity(q), nullptr) << q;
    // The model's validity is always required; stated limits only when stated.
    ASSERT_EQ(c.requiredConstraints.size(), 1u);
    EXPECT_EQ(c.requiredConstraints[0].constraint.quantity, "validity.violations");
    // The unchanged device is evaluated at its own power resonance, as the frequency response finds it.
    const Evaluation e = ev->evaluate({}, "harvester.reduced-order");
    ASSERT_TRUE(e.ok()) << e.message;
    auto fr = harvesterFrequencyResponse(HarvesterDevice::reference(), 150.0, 320.0, 69);
    ASSERT_TRUE(fr.ok());
    EXPECT_NEAR(e.quantities.at("powerResonance"), fr.value().powerResonance, 1e-9);
    EXPECT_NEAR(e.quantities.at("loadPower"), fr.value().peakPower, 1e-9 * fr.value().peakPower);
    EXPECT_NEAR(e.quantities.at("powerPerMass"), e.quantities.at("loadPower") / e.quantities.at("mass"), 1e-15);
    EXPECT_EQ(e.quantities.at("validity.violations"), 0.0);
    EXPECT_NE(std::find(e.warnings.begin(), e.warnings.end(), "an optimized design is a prediction of the reduced-order model, not a validated device"),
              e.warnings.end());
    // Refused or invalid, with the reason.
    EXPECT_EQ(ev->evaluate({}, "harvester.fem").status, Evaluation::Status::Refused);
    EXPECT_EQ(ev->evaluate({{"harvester/collector.helmholtz.neckRadius", -1.0}}, "harvester.reduced-order").status, Evaluation::Status::InvalidDesign);
    EXPECT_FALSE(bindHarvesterAdapter(designSnapshot(*p), configuration({{"device", "no-such-device"}})).ok());
    EXPECT_FALSE(bindHarvesterAdapter(designSnapshot(*p), configuration({{"manufacturing", "ignore"}})).ok());
    EXPECT_FALSE(bindHarvesterAdapter(designSnapshot(*p), configuration({{"materialChoices", {"unobtainium"}}})).ok());
}

TEST(HarvesterOptimization, AnInvalidCandidateIsRejectedWithTheReason)
{
    auto p = harvesterProject();
    auto ev = adapter(*p, configuration({{"limits", {{"maxStress", 5e6}}}}));
    ASSERT_TRUE(ev);
    // A cavity long against the wavelength is outside the lumped model; a stress above the stated limit is a violation.
    const Evaluation longCavity = ev->evaluate({{"harvester/collector.helmholtz.cavityLength", 0.34}}, "harvester.reduced-order");
    ASSERT_TRUE(longCavity.ok()) << longCavity.message;
    EXPECT_GE(longCavity.quantities.at("validity.violations"), 1.0);
    ASSERT_FALSE(longCavity.details["validity"].empty());
    EXPECT_NE(longCavity.details["validity"][0].get<std::string>().find("not small against the wavelength"), std::string::npos);
    const Evaluation reference = ev->evaluate({}, "harvester.reduced-order");
    ASSERT_TRUE(reference.ok());
    EXPECT_GT(reference.quantities.at("maxStress"), 5e6);
    EXPECT_EQ(reference.quantities.at("constraint.violations"), 1.0);
    EXPECT_NE(reference.details["violations"][0].get<std::string>().find("root stress"), std::string::npos);
    ASSERT_EQ(ev->capabilities().requiredConstraints.size(), 2u);
}

TEST(HarvesterOptimization, TheOptimumIsFoundAndAnIndependentSweepAgrees)
{
    // The load at the device's power resonance: the engine's optimum against a fine direct sweep of the load
    // (harvesterLoadSweep, a separate code path), and the matched-load estimate beside it.
    auto p = harvesterProject();
    const json config = configuration();
    auto ev = adapter(*p, config);
    ASSERT_TRUE(ev);
    OptimizationProblem prob = problem(*ev, {"harvester/circuit.resistance"}, config);
    prob.space.variables[0].lower = 1e4;
    prob.space.variables[0].upper = 1.2e5;
    prob.objectives = {objective("power", "loadPower", Sense::Maximize, 1e-4)};
    prob.algorithm.algorithm = "nelder-mead";
    prob.algorithm.maxEvaluations = 60;
    ASSERT_TRUE(prob.validateAgainst(ev->capabilities()).ok()) << prob.validateAgainst(ev->capabilities()).message();
    auto run = runOptimization(prob, ev);
    ASSERT_TRUE(run.ok()) << run.message();
    ASSERT_TRUE(run.value().best);
    const Candidate& best = run.value().candidates[*run.value().best];
    const double resistance = best.point.values.at("circuit.resistance");
    // The run is reproducible: the same problem gives the same optimum.
    auto again = runOptimization(prob, ev);
    ASSERT_TRUE(again.ok());
    EXPECT_NEAR(again.value().candidates[*again.value().best].point.values.at("circuit.resistance"), resistance, 1e-9 * resistance);
    // Independent: the load sweep at the optimum's power resonance.
    std::vector<double> loads;
    for (int i = 0; i <= 80; ++i)
        loads.push_back(1e4 * std::pow(12.0, i / 80.0));
    auto sweep = harvesterLoadSweep(HarvesterDevice::reference(), best.evaluation.quantities.at("powerResonance"), loads);
    ASSERT_TRUE(sweep.ok()) << sweep.message();
    EXPECT_NEAR(resistance, sweep.value().optimalResistance, 0.05 * resistance);
    EXPECT_GE(best.evaluation.quantities.at("loadPower"), 0.99 * sweep.value().optimalPower);
}

TEST(HarvesterOptimization, PowerAndMassConflictOnAParetoFront)
{
    // A longer cantilever offers the cavity a larger face and weighs more: more power for more mass, a front, not one point.
    auto p = harvesterProject();
    const json config = configuration();
    auto ev = adapter(*p, config);
    ASSERT_TRUE(ev);
    OptimizationProblem prob = problem(*ev, {"harvester/resonator.length", "harvester/collector.helmholtz.cavityLength"}, config);
    prob.space.variables[0].lower = 0.02;
    prob.space.variables[0].upper = 0.04;
    prob.space.variables[1].lower = 0.04;
    prob.space.variables[1].upper = 0.12;
    prob.objectives = {objective("power", "loadPower", Sense::Maximize, 1e-4), objective("mass", "mass", Sense::Minimize, 1e-3)};
    prob.algorithm.algorithm = "nsga2";
    prob.algorithm.maxEvaluations = 96;
    prob.algorithm.seed = 7;
    ASSERT_TRUE(prob.validateAgainst(ev->capabilities()).ok()) << prob.validateAgainst(ev->capabilities()).message();
    auto run = runOptimization(prob, ev);
    ASSERT_TRUE(run.ok()) << run.message();
    std::vector<std::pair<double, double>> front;
    for (size_t i : run.value().pareto)
        front.push_back({run.value().candidates[i].evaluation.quantities.at("mass"), run.value().candidates[i].evaluation.quantities.at("loadPower")});
    std::sort(front.begin(), front.end());
    ASSERT_GE(front.size(), 3u);
    for (size_t i = 1; i < front.size(); ++i)
        EXPECT_GE(front[i].second, front[i - 1].second);  // heavier on the front only if more powerful
}

TEST(HarvesterOptimization, ARobustEvaluationIsNotTheNominalOne)
{
    // REH-1 with a cavity length and a load: its damping ratio uncertain by +/- 50 % and the PZT's modulus by +/- 10 % (uniform,
    // stated tolerances). The nominal power is one sample of a spread; the robust report gives the spread's statistics.
    auto p = harvesterProject();
    const json config = configuration();
    auto ev = adapter(*p, config);
    ASSERT_TRUE(ev);
    OptimizationProblem prob = problem(*ev, {"harvester/collector.helmholtz.cavityLength", "harvester/circuit.resistance"}, config);
    prob.objectives = {objective("power", "loadPower", Sense::Maximize, 1e-4)};
    prob.algorithm.algorithm = "sweep";
    prob.robust.enabled = true;
    prob.robust.samples = 12;
    prob.robust.parameters.push_back({"harvester/resonator.dampingRatio", "damping ratio", Distribution::Uniform, 0.5, true, 3.0,
                                      "an assumed +/- 50 % on a stated modal damping ratio"});
    prob.robust.parameters.push_back({"harvester/resonator.layers.1.youngsModulus", "PZT-5A modulus", Distribution::Uniform, 0.1, true, 3.0,
                                      "batches of PZT-5A differ by 10-20 % (the catalog's provenance)"});
    ASSERT_TRUE(prob.validateAgainst(ev->capabilities()).ok()) << prob.validateAgainst(ev->capabilities()).message();
    DesignPoint at;
    at.values = {{"collector.helmholtz.cavityLength", HarvesterDevice::reference().collector.helmholtz.cavityLength},
                 {"circuit.resistance", HarvesterDevice::reference().system.circuit.resistance}};
    auto report = assessRobustness(prob, ev, at);
    ASSERT_TRUE(report.ok()) << report.message();
    ASSERT_TRUE(report.value().robust.robust.has_value());
    const RobustStatistics& s = *report.value().robust.robust;
    const double nominal = report.value().nominal.evaluation.quantities.at("loadPower");
    EXPECT_EQ(s.samples, 12);
    EXPECT_GT(s.stddev[0], 0.0);
    EXPECT_LT(s.minimum[0], nominal);
    EXPECT_GT(s.maximum[0], nominal);
    EXPECT_NE(s.mean[0], nominal);  // the spread's mean is not the nominal design's power
}

TEST(HarvesterOptimization, TheTemplateStartsFromTheProjectsDevice)
{
    // The template binds the load and, behind a Helmholtz resonator, the cavity's length of the project's first device,
    // with the device's available power as the objective's scale; a project without a device is told so.
    const ProblemTemplate* t = AdapterRegistry::instance().findTemplate("harvester.load-and-tuning");
    ASSERT_NE(t, nullptr);
    EXPECT_EQ(t->adapterId, kHarvesterAdapterId);
    auto empty = Project::createNew("empty");
    auto refused = t->create(*empty);
    ASSERT_FALSE(refused.ok());
    EXPECT_NE(refused.message().find("no energy harvester"), std::string::npos) << refused.message();
    auto p = harvesterProject();
    auto created = t->create(*p);
    ASSERT_TRUE(created.ok()) << created.message();
    auto problem = problemFromJson(created.value());
    ASSERT_TRUE(problem.ok()) << problem.message();
    ASSERT_EQ(problem.value().space.variables.size(), 2u);
    EXPECT_EQ(problem.value().space.variables[0].id, "circuit.resistance");
    EXPECT_EQ(problem.value().space.variables[1].id, "collector.helmholtz.cavityLength");
    auto described = describeHarvester(HarvesterDevice::reference());
    ASSERT_TRUE(described.ok());
    ASSERT_EQ(problem.value().objectives.size(), 1u);
    EXPECT_DOUBLE_EQ(problem.value().objectives[0].scale, described.value().availablePower);
    auto ev = adapter(*p, problem.value().adapterConfig);
    ASSERT_TRUE(ev);
    EXPECT_TRUE(problem.value().validateAgainst(ev->capabilities()).ok()) << problem.value().validateAgainst(ev->capabilities()).message();
}
