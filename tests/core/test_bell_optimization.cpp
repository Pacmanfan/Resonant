// The Electric Bell in the optimization framework (Prompt 30, Part VI.3; REQ-CHAT-20261128-067,
// RES-BELL-023): the adapter's variables and quantities, single-objective optima for power and
// for efficiency at different loads, a Pareto front of power against mass, and
// stated limits as a required constraint.

#include "coupling/ElectricBellOptimization.h"
#include "coupling/ElectricBellStudies.h"
#include "coupling/ElectricBellWorkspace.h"
#include "optimization/Engine.h"
#include "optimization/Persistence.h"
#include "optimization/Problem.h"
#include "project/Project.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>

using namespace resonant;
using namespace resonant::coupling;
using namespace resonant::optimization;
using nlohmann::json;

namespace {

std::unique_ptr<Project> bellProject()
{
    auto project = Project::createNew("bell");
    BellWorkspace w;
    EXPECT_TRUE(w.put(ElectricBellSystem::reference()).ok());
    storeBellWorkspace(*project, w);
    return project;
}

std::shared_ptr<const DesignEvaluator> adapter(const Project& p, json config)
{
    config["system"] = "electric-bell-reference";
    auto ev = bindBellAdapter(designSnapshot(p), config);
    EXPECT_TRUE(ev.ok()) << ev.message();
    return ev ? ev.value() : nullptr;
}

OptimizationProblem problem(const DesignEvaluator& ev, const std::vector<std::string>& bindings, const json& config)
{
    OptimizationProblem p;
    p.id = "bell-problem";
    p.name = "Electric bell";
    p.adapterId = kBellAdapterId;
    p.adapterConfig = config;
    p.adapterConfig["system"] = "electric-bell-reference";
    p.modelId = "bell.reduced-order";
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

TEST(ElectricBellOptimization, TheAdapterOffersTheDesignAndItsFiguresOfMerit)
{
    auto p = bellProject();
    auto ev = adapter(*p, json::object());
    ASSERT_TRUE(ev);
    const Capabilities& c = ev->capabilities();
    EXPECT_EQ(c.adapterId, kBellAdapterId);
    for (const char* b : {"bell/source.frequency", "bell/resonator.length", "bell/resonator.width", "bell/resonator.layers.0.thickness",
                          "bell/resonator.layers.1.thickness", "bell/resonator.dampingRatio", "bell/transducers.0.electrodeEnd", "bell/circuit.resistance"})
        EXPECT_NE(c.variable(b), nullptr) << b;
    // Not design variables: where the source is, how loud it is, the fluid, a sign.
    for (const char* b : {"bell/source.position.2", "bell/source.amplitude", "bell/medium.density", "bell/transducers.0.poling", "bell/transducers.0.d31"})
        EXPECT_EQ(c.variable(b), nullptr) << b;
    for (const char* q : {"loadPower", "conversionEfficiency", "captureRatio", "voltage", "maxStress", "maxStrain", "shortCircuitFrequency", "driveFrequency",
                          "mass", "piezoVolume", "manufacturing.violations"})
        EXPECT_NE(c.quantity(q), nullptr) << q;
    EXPECT_EQ(c.quantity("halfPowerBandwidth"), nullptr);  // only when asked for
    ASSERT_EQ(c.models.size(), 2u);
    EXPECT_TRUE(c.requiredConstraints.empty());  // no limits stated
    EXPECT_TRUE(AdapterRegistry::instance().knows(kBellAdapterId));

    // The unchanged design, re-tuned: the metrics at its power resonance.
    const ElectricBellSystem ref = ElectricBellSystem::reference();
    const Evaluation e = ev->evaluate({}, "bell.reduced-order");
    ASSERT_TRUE(e.ok()) << e.message;
    const double tuned = bellPowerResonance(ref).value();
    const BellMetrics m = bellMetrics(ref, tuned).value();
    EXPECT_NEAR(e.quantities.at("driveFrequency"), tuned, 1e-9);
    EXPECT_NEAR(e.quantities.at("loadPower"), m.loadPower, 1e-12 * m.loadPower);
    EXPECT_NEAR(e.quantities.at("mass"), m.mass, 1e-15);
    EXPECT_EQ(e.model.modelId, "bell.reduced-order");
    EXPECT_NE(std::find(e.warnings.begin(), e.warnings.end(), "an optimized design is a prediction of the model, not a validated device"), e.warnings.end());
    // A thicker piezoelectric layer rings higher and weighs more; the modal model evaluates too.
    const Evaluation thick = ev->evaluate({{"bell/resonator.layers.1.thickness", 0.3e-3}}, "bell.reduced-order");
    ASSERT_TRUE(thick.ok()) << thick.message;
    EXPECT_GT(thick.quantities.at("shortCircuitFrequency"), e.quantities.at("shortCircuitFrequency"));
    EXPECT_GT(thick.quantities.at("piezoVolume"), e.quantities.at("piezoVolume"));
    const Evaluation modal = ev->evaluate({}, "bell.modal");
    ASSERT_TRUE(modal.ok()) << modal.message;
    EXPECT_LT(modal.quantities.at("driveFrequency"), e.quantities.at("driveFrequency"));  // the exact first mode is 1.5 % lower
    // Refused or invalid, with the reason.
    EXPECT_EQ(ev->evaluate({}, "bell.fem").status, Evaluation::Status::Refused);
    EXPECT_EQ(ev->evaluate({{"bell/resonator.length", -1.0}}, "bell.reduced-order").status, Evaluation::Status::InvalidDesign);
    EXPECT_EQ(ev->evaluate({{"bell/resonator.colour", 1.0}}, "bell.reduced-order").status, Evaluation::Status::InvalidDesign);
    // With the bandwidth asked for, and at the fixed drive.
    auto fixed = adapter(*p, {{"retune", false}, {"bandwidth", true}});
    ASSERT_TRUE(fixed);
    const Evaluation f = fixed->evaluate({}, "bell.reduced-order");
    ASSERT_TRUE(f.ok()) << f.message;
    EXPECT_EQ(f.quantities.at("driveFrequency"), ref.source.frequency);
    EXPECT_GT(f.quantities.at("halfPowerBandwidth"), 2 * 0.01 * 224.0);  // wider than the structure's own: the load damps
    EXPECT_GT(f.quantities.at("quality"), 5.0);
    // What cannot be bound is refused.
    json unknown = {{"system", "no-such-bell"}};
    EXPECT_FALSE(bindBellAdapter(designSnapshot(*p), unknown).ok());
    EXPECT_FALSE(bindBellAdapter(designSnapshot(*p), {{"system", "electric-bell-reference"}, {"materialChoices", {"unobtainium"}}}).ok());
    EXPECT_FALSE(bindBellAdapter(designSnapshot(*p), {{"system", "electric-bell-reference"}, {"manufacturing", "ignore"}}).ok());
}

// One variable, the load resistance, at the fixed drive: the load of most power and the load of
// best efficiency are found by the engine and are not the same. Both agree with a fine sweep.
TEST(ElectricBellOptimization, TheMostPowerfulAndTheMostEfficientLoadDiffer)
{
    auto p = bellProject();
    const json config = {{"retune", false}};
    auto ev = adapter(*p, config);
    ASSERT_TRUE(ev);
    auto best = [&](const char* quantity) {
        OptimizationProblem prob = problem(*ev, {"bell/circuit.resistance"}, config);
        prob.space.variables[0].lower = 5e3;
        prob.space.variables[0].upper = 2e5;
        prob.objectives = {objective("o", quantity, Sense::Maximize, 1.0)};
        prob.algorithm.algorithm = "sweep";
        prob.algorithm.pointsPerVariable = 61;
        prob.algorithm.maxEvaluations = 80;
        EXPECT_TRUE(prob.validateAgainst(ev->capabilities()).ok()) << prob.validateAgainst(ev->capabilities()).message();
        auto run = runOptimization(prob, ev);
        EXPECT_TRUE(run.ok()) << run.message();
        if (!run.ok() || !run.value().best)
            return std::pair<double, double>(0.0, 0.0);
        const Candidate& c = run.value().candidates[*run.value().best];
        return std::pair<double, double>(c.point.values.at("circuit.resistance"), c.evaluation.quantities.at(quantity));
    };
    const auto power = best("loadPower"), efficiency = best("conversionEfficiency");
    ASSERT_GT(power.first, 0.0);
    ASSERT_GT(efficiency.first, 0.0);
    EXPECT_GT(std::abs(std::log10(power.first / efficiency.first)), 0.05);  // different loads
    // The power found is the best of a direct sweep of the same grid.
    std::vector<double> loads;
    for (int i = 0; i <= 60; ++i)
        loads.push_back(5e3 + (2e5 - 5e3) * i / 60.0);
    const BellSweep sweep = bellSweep(ElectricBellSystem::reference(), "circuit.resistance", loads, false).value();
    EXPECT_NEAR(power.second, sweep.points[size_t(sweep.best)].metrics.loadPower, 1e-9 * power.second);
    EXPECT_NEAR(efficiency.second, sweep.points[size_t(sweep.mostEfficient)].metrics.conversionEfficiency, 1e-9);
}

// Two objectives that conflict: a longer resonator offers the sound a larger face and delivers
// more power (re-tuned to its own resonance), and it weighs more. The engine returns a Pareto
// front, not one score. (Power against piezoelectric thickness would not conflict here: with the
// damping ratio fixed, a thinner, lighter beam loses less, so less material gives more power.)
TEST(ElectricBellOptimization, PowerAgainstMassGivesAParetoFront)
{
    auto p = bellProject();
    const json config = {{"retune", true}};
    auto ev = adapter(*p, config);
    ASSERT_TRUE(ev);
    OptimizationProblem prob = problem(*ev, {"bell/resonator.length", "bell/circuit.resistance"}, config);
    prob.space.variables[0].lower = 0.020;
    prob.space.variables[0].upper = 0.045;
    prob.space.variables[1].lower = 5e3;
    prob.space.variables[1].upper = 5e5;
    prob.objectives = {objective("power", "loadPower", Sense::Maximize, 1e-6), objective("mass", "mass", Sense::Minimize, 1e-3)};
    prob.algorithm.algorithm = "nsga2";
    prob.algorithm.maxEvaluations = 200;
    prob.algorithm.seed = 7;
    ASSERT_TRUE(prob.validateAgainst(ev->capabilities()).ok()) << prob.validateAgainst(ev->capabilities()).message();
    auto run = runOptimization(prob, ev);
    ASSERT_TRUE(run.ok()) << run.message();
    const RunRecord& r = run.value();
    ASSERT_GE(r.pareto.size(), 4u);
    std::vector<std::pair<double, double>> front;  // (mass, power)
    for (size_t i : r.pareto)
        front.emplace_back(r.candidates[i].evaluation.quantities.at("mass"), r.candidates[i].evaluation.quantities.at("loadPower"));
    std::sort(front.begin(), front.end());
    for (size_t i = 1; i < front.size(); ++i)
        EXPECT_GE(front[i].second, front[i - 1].second) << "on the front, more mass buys more power";
    EXPECT_GT(front.back().second, 2.0 * front.front().second);
    EXPECT_GT(front.back().first, 1.3 * front.front().first);
    // The provenance of every candidate: the model, the adapter and the snapshot it was evaluated on.
    const Candidate& any = r.candidates[r.pareto.front()];
    EXPECT_EQ(any.evaluation.model.adapterId, kBellAdapterId);
    EXPECT_EQ(any.evaluation.model.modelId, "bell.reduced-order");
    EXPECT_FALSE(any.evaluation.model.snapshotKey.empty());
    // A chosen design is written back into a project and can be kept as a revision with its provenance.
    std::map<std::string, double, std::less<>> bindings;
    for (const auto& v : prob.space.variables)
        bindings[v.binding] = any.point.values.at(v.id);
    auto copy = bellProject();
    ASSERT_TRUE(ev->apply(bindings, *copy).ok());
    const ElectricBellSystem designed = *bellWorkspaceOf(*copy).value().find("electric-bell-reference");
    EXPECT_NEAR(designed.resonator.length, any.point.values.at("resonator.length"), 1e-15);
    auto revision = makeRevision("rev-opt", "From the front", designed, "", "optimization " + r.problem.value("id", std::string("bell-problem")));
    ASSERT_TRUE(revision.ok()) << revision.message();
    EXPECT_NE(revision.value().provenance.find("optimization"), std::string::npos);
}

// Stated limits become a constraint every problem must hold; in 'report' mode violating designs
// are evaluated and flagged; a material choice is a categorical variable.
TEST(ElectricBellOptimization, StatedLimitsAreRequiredAndTheMaterialIsAChoice)
{
    auto p = bellProject();
    const json limits = {{"minLayerThickness", 0.1e-3}, {"maxLength", 0.05}, {"maxStrain", 5e-4}, {"maxMass", 0.01}};
    auto ev = adapter(*p, {{"limits", limits}, {"materialChoices", {"PZT-4", "PZT-5A", "PZT-5H"}}});
    ASSERT_TRUE(ev);
    const auto& required = ev->capabilities().requiredConstraints;
    ASSERT_EQ(required.size(), 1u);
    EXPECT_EQ(required.front().constraint.quantity, "manufacturing.violations");
    EXPECT_TRUE(required.front().constraint.hard);
    const Evaluation thin = ev->evaluate({{"bell/resonator.layers.1.thickness", 0.06e-3}}, "bell.reduced-order");
    ASSERT_TRUE(thin.ok()) << thin.message;
    EXPECT_EQ(thin.quantities.at("manufacturing.violations"), 1.0);
    EXPECT_EQ(ev->evaluate({}, "bell.reduced-order").quantities.at("manufacturing.violations"), 0.0);
    // The material: a categorical variable whose choices change the device.
    const DesignVariable* material = ev->capabilities().variable("bell/material");
    ASSERT_NE(material, nullptr);
    EXPECT_EQ(material->kind, VariableKind::Categorical);
    EXPECT_EQ(material->choices.size(), 3u);
    EXPECT_EQ(material->initial, 1.0);  // the reference is PZT-5A
    const double hard = ev->evaluate({{"bell/material", 0.0}}, "bell.reduced-order").quantities.at("couplingSquared");
    const double soft = ev->evaluate({{"bell/material", 2.0}}, "bell.reduced-order").quantities.at("couplingSquared");
    EXPECT_GT(soft, hard);
    EXPECT_EQ(ev->evaluate({{"bell/material", 7.0}}, "bell.reduced-order").status, Evaluation::Status::InvalidDesign);
    // A run over the thickness reaches below the limit: such designs are kept, marked infeasible, and never on the front.
    OptimizationProblem prob = problem(*ev, {"bell/resonator.layers.1.thickness"}, {{"limits", limits}});
    prob.space.variables[0].lower = 0.05e-3;
    prob.space.variables[0].upper = 0.3e-3;
    prob.objectives = {objective("volume", "piezoVolume", Sense::Minimize, 1e-8)};
    prob.algorithm.algorithm = "sweep";
    prob.algorithm.pointsPerVariable = 11;
    prob.algorithm.maxEvaluations = 20;
    auto run = runOptimization(prob, ev);
    ASSERT_TRUE(run.ok()) << run.message();
    int infeasible = 0;
    for (const auto& c : run.value().candidates)
        if (c.evaluation.ok() && c.evaluation.quantities.at("manufacturing.violations") > 0.0) {
            ++infeasible;
            EXPECT_FALSE(c.feasible);
        }
    EXPECT_GT(infeasible, 0);
    ASSERT_TRUE(run.value().best.has_value());
    // The least volume that can be made: the thinnest layer at or above the limit.
    EXPECT_GE(run.value().candidates[*run.value().best].point.values.at("resonator.layers.1.thickness"), 0.1e-3 * (1 - 1e-9));
    // 'report': the same thin design is evaluated and flagged, and nothing is required of the problem.
    auto reporting = adapter(*p, {{"limits", limits}, {"manufacturing", "report"}});
    ASSERT_TRUE(reporting);
    EXPECT_TRUE(reporting->capabilities().requiredConstraints.empty());
    const Evaluation flagged = reporting->evaluate({{"bell/resonator.layers.1.thickness", 0.06e-3}}, "bell.reduced-order");
    ASSERT_TRUE(flagged.ok());
    bool said = false;
    for (const auto& w : flagged.warnings)
        said = said || w.find("reported, not enforced") != std::string::npos;
    EXPECT_TRUE(said);
}
