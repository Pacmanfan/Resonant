// Design and inverse design of engineered wave structures with the existing optimization framework
// (RES-META-028): the analyses' metrics as objectives and the structure's parameters as design variables
// through the functional-structure adapter; a band gap widened within bounds and a manufacturing constraint;
// inverse design of a gap's centre frequency against the scaling law; a trade-off front between gap width
// and material usage. Nothing here is a second optimization engine.
#include "coupling/EngineeredStructureAnalyses.h"
#include "coupling/FunctionalAdapter.h"
#include "functional/FunctionalStructure.h"
#include "optimization/Engine.h"
#include "optimization/Evaluator.h"
#include "optimization/Persistence.h"
#include "project/Project.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>

using namespace resonant;
using namespace resonant::functional;
using namespace resonant::metastructure;
using namespace resonant::optimization;
using nlohmann::json;

namespace {

// Steel rods in air on a square lattice of constant a (a parameter), radius r = ratio * a (a parameter).
std::unique_ptr<Project> crystalProject(bool withWallConstraint)
{
    auto project = Project::createNew("crystal");
    FunctionalStructure s;
    s.id = "fs-crystal";
    s.name = "Sonic crystal";
    s.domains = {"acoustic"};
    s.analysis.kind = coupling::kPeriodicBandsAnalysis;
    s.analysis.settings = {{"cell", circularInclusionCell(Lattice::square(0.02), 0.006, "mat-air", "mat-steel").toJson()},
                           {"harmonics", 5}, {"bands", 3}, {"pointsPerSegment", 8},
                           {"parameters", {{"lattice.a", "a"}, {"region/inclusion/radius", "r"}}}};
    Parameter a;
    a.id = "a";
    a.name = "Lattice constant";
    a.kind = ParameterKind::Free;
    a.value = 0.02;
    a.minimum = 0.012;
    a.maximum = 0.03;
    a.unit = "m";
    Parameter ratio;
    ratio.id = "ratio";
    ratio.name = "Rod radius over lattice constant";
    ratio.kind = ParameterKind::Free;
    ratio.value = 0.3;
    ratio.minimum = 0.15;
    ratio.maximum = 0.47;
    Parameter r;
    r.id = "r";
    r.name = "Rod radius";
    r.kind = ParameterKind::Derived;
    r.expression = "ratio * a";
    r.unit = "m";
    s.parameters = {a, ratio, r};
    if (withWallConstraint) {
        Constraint wall;
        wall.id = "c-wall";
        wall.expression = "a - 2 * r";
        wall.relation = ">=";
        wall.limit = 0.003;
        wall.unit = "m";
        wall.category = "manufacturing";
        wall.description = "at least 3 mm between neighbouring rods";
        s.constraints.push_back(wall);
    }
    storeStructures(*project, {s});
    return project;
}

std::shared_ptr<const DesignEvaluator> evaluatorOf(const Project& project)
{
    auto bound = AdapterRegistry::instance().bind(coupling::kFunctionalAdapterId, designSnapshot(project), {{"structure", "fs-crystal"}});
    EXPECT_TRUE(bound) << bound.message();
    return bound ? bound.value() : nullptr;
}

// The value a candidate gives to the variable bound to `key`.
double valueOf(const OptimizationProblem& p, const Candidate& c, const std::string& key)
{
    for (const auto& v : p.space.variables)
        if (v.key() == key)
            return c.point.values.at(v.id);
    ADD_FAILURE() << "no variable bound to " << key;
    return 0.0;
}

OptimizationProblem problemOf(const DesignEvaluator& ev, const std::vector<std::string>& variables)
{
    OptimizationProblem p;
    p.id = "p";
    p.name = "Sonic crystal";
    p.adapterId = coupling::kFunctionalAdapterId;
    p.adapterConfig = {{"structure", "fs-crystal"}};
    p.modelId = coupling::kPlaneWaveBlochModel;
    for (const auto& v : ev.capabilities().variables)
        if (std::find(variables.begin(), variables.end(), v.key()) != variables.end())
            p.space.variables.push_back(v);
    return p;
}

}  // namespace

TEST(MetastructureOptimization, TheStructuresParametersAreVariablesAndItsMetricsAreObjectives)
{
    const auto project = crystalProject(true);
    const auto ev = evaluatorOf(*project);
    ASSERT_NE(ev, nullptr);
    const auto& caps = ev->capabilities();
    ASSERT_NE(caps.variable("parameter/a"), nullptr);
    ASSERT_NE(caps.variable("parameter/ratio"), nullptr);
    EXPECT_EQ(caps.variable("parameter/r"), nullptr);  // derived: not a variable
    for (const char* q : {"gap.relativeWidth", "gap.centre", "gap.lower", "gap.upper", "cell.fillFraction", "longWave.speed", "constraint.c-wall"})
        EXPECT_NE(caps.quantity(q), nullptr) << q;
    // One candidate: the gap of rods of radius 0.4 a (reference values 8588 to 11051 Hz for a = 20 mm).
    const Evaluation e = ev->evaluate({{"parameter/a", 0.02}, {"parameter/ratio", 0.4}}, "", nullptr);
    ASSERT_TRUE(e.ok()) << e.message;
    EXPECT_NEAR(e.quantities.at("gap.centre"), 0.5 * (8588.0 + 11051.0), 60.0);
    EXPECT_NEAR(e.quantities.at("constraint.c-wall"), 0.02 - 2.0 * 0.008, 1e-12);
    // A design that cannot exist (rods wider than the cell) is an invalid design, not a number.
    const Evaluation touching = ev->evaluate({{"parameter/a", 0.02}, {"parameter/ratio", 0.6}}, "", nullptr);
    EXPECT_FALSE(touching.ok());
}

TEST(MetastructureOptimization, AGapIsWidenedWithinBoundsAndTheManufacturingConstraint)
{
    const auto project = crystalProject(true);
    const auto ev = evaluatorOf(*project);
    ASSERT_NE(ev, nullptr);
    OptimizationProblem p = problemOf(*ev, {"parameter/ratio"});
    optimization::Objective width;
    width.id = "gap";
    width.label = "Relative gap width";
    width.quantity = "gap.relativeWidth";
    width.sense = Sense::Maximize;
    p.objectives = {width};
    DesignConstraint wall;
    wall.id = "wall";
    wall.label = "Wall between rods";
    wall.quantity = "constraint.c-wall";
    wall.relation = Relation::AtLeast;
    wall.limit = 0.003;
    wall.category = ConstraintCategory::Manufacturing;
    p.constraints = {wall};
    p.algorithm.algorithm = "sweep";
    p.algorithm.pointsPerVariable = 9;
    ASSERT_TRUE(p.validateAgainst(ev->capabilities()).ok()) << p.validateAgainst(ev->capabilities()).message();
    const auto run = runOptimization(p, ev);
    ASSERT_TRUE(run.ok()) << run.message();
    ASSERT_TRUE(run.value().best.has_value());
    const Candidate& best = run.value().candidates[*run.value().best];
    const double ratio = valueOf(p, best, "parameter/ratio");
    // Wider rods widen the gap; the wall of 3 mm stops them at r = 8.5 mm (ratio 0.425) for a = 20 mm.
    EXPECT_LE(ratio, 0.425 + 1e-9);
    EXPECT_GE(ratio, 0.38);
    EXPECT_TRUE(best.feasible);
    EXPECT_GT(best.evaluation.quantities.at("gap.relativeWidth"), 0.2);
    // The start (ratio 0.3) has no complete gap at all: the optimum is a different design, not a rescaled one.
    const Evaluation start = ev->evaluate({{"parameter/a", 0.02}, {"parameter/ratio", 0.3}}, "", nullptr);
    ASSERT_TRUE(start.ok());
    EXPECT_EQ(start.quantities.at("gap.relativeWidth"), 0.0);
    // Candidates that violate the wall are kept and marked, not hidden.
    bool infeasibleKept = false;
    for (const Candidate& c : run.value().candidates) {
        EXPECT_GE(valueOf(p, c, "parameter/ratio"), 0.15 - 1e-12);
        EXPECT_LE(valueOf(p, c, "parameter/ratio"), 0.47 + 1e-12);
        infeasibleKept = infeasibleKept || (!c.feasible && valueOf(p, c, "parameter/ratio") > 0.43);
    }
    EXPECT_TRUE(infeasibleKept);
}

TEST(MetastructureOptimization, InverseDesignOfAGapsCentreFollowsTheScalingLaw)
{
    // Desired behaviour: a gap centred at 9 kHz. All frequencies of a crystal scale with 1 / a at a fixed
    // radius ratio, so the answer is known: a = 20 mm * (centre at 20 mm) / 9000.
    const auto project = crystalProject(false);
    const auto ev = evaluatorOf(*project);
    ASSERT_NE(ev, nullptr);
    const Evaluation reference = ev->evaluate({{"parameter/a", 0.02}, {"parameter/ratio", 0.4}}, "", nullptr);
    ASSERT_TRUE(reference.ok());
    const double expected = 0.02 * reference.quantities.at("gap.centre") / 9000.0;
    // The ratio is fixed at 0.4 for this problem: only the lattice constant varies.
    auto fixed = crystalProject(false);
    auto structures = structuresOf(*fixed).value();
    structures[0].parameter("ratio")->value = 0.4;
    storeStructures(*fixed, structures);
    const auto ev2 = evaluatorOf(*fixed);
    ASSERT_NE(ev2, nullptr);
    OptimizationProblem p = problemOf(*ev2, {"parameter/a"});
    optimization::Objective centre;
    centre.id = "centre";
    centre.label = "Gap centre";
    centre.quantity = "gap.centre";
    centre.sense = Sense::Target;
    centre.target = 9000.0;
    centre.scale = 9000.0;
    p.objectives = {centre};
    p.algorithm.algorithm = "nelder-mead";
    p.algorithm.maxEvaluations = 40;
    p.algorithm.tolerance = 1e-5;
    ASSERT_TRUE(p.validateAgainst(ev2->capabilities()).ok()) << p.validateAgainst(ev2->capabilities()).message();
    const auto run = runOptimization(p, ev2);
    ASSERT_TRUE(run.ok()) << run.message();
    ASSERT_TRUE(run.value().best.has_value());
    const Candidate& best = run.value().candidates[*run.value().best];
    EXPECT_NEAR(best.evaluation.quantities.at("gap.centre"), 9000.0, 45.0);
    EXPECT_NEAR(valueOf(p, best, "parameter/a"), expected, 0.01 * expected);
    // The relative width does not depend on the scale.
    EXPECT_NEAR(best.evaluation.quantities.at("gap.relativeWidth"), reference.quantities.at("gap.relativeWidth"), 0.01);
}

TEST(MetastructureOptimization, GapWidthAgainstMaterialUsageGivesAFrontNotOneAnswer)
{
    const auto project = crystalProject(false);
    const auto ev = evaluatorOf(*project);
    ASSERT_NE(ev, nullptr);
    OptimizationProblem p = problemOf(*ev, {"parameter/ratio"});
    optimization::Objective width;
    width.id = "gap";
    width.quantity = "gap.relativeWidth";
    width.sense = Sense::Maximize;
    optimization::Objective fill;
    fill.id = "fill";
    fill.quantity = "cell.fillFraction";
    fill.sense = Sense::Minimize;
    p.objectives = {width, fill};
    p.algorithm.algorithm = "sweep";
    p.algorithm.pointsPerVariable = 12;
    ASSERT_TRUE(p.validateAgainst(ev->capabilities()).ok()) << p.validateAgainst(ev->capabilities()).message();
    const auto run = runOptimization(p, ev);
    ASSERT_TRUE(run.ok()) << run.message();
    EXPECT_FALSE(run.value().best.has_value());  // two objectives: no single best is named
    ASSERT_GE(run.value().pareto.size(), 3u);
    std::vector<std::pair<double, double>> front;
    for (size_t i : run.value().pareto)
        front.emplace_back(run.value().candidates[i].evaluation.quantities.at("cell.fillFraction"),
                           run.value().candidates[i].evaluation.quantities.at("gap.relativeWidth"));
    std::sort(front.begin(), front.end());
    for (size_t i = 1; i < front.size(); ++i)
        EXPECT_GE(front[i].second, front[i - 1].second) << "on the front, a wider gap costs more material";
    EXPECT_GT(front.back().second, front.front().second);
}
