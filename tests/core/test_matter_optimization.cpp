// Inverse design of architectures (RES-FAM-014, -020, -023; RES-OPT-026): a thickness
// moves the frequency the expected way, a material choice changes the result, an
// architecture that cannot be made is identified (constrained or rejected), two
// competing objectives give a Pareto set whose trade-off is kept, the manufacturing
// constraint is required of every problem and never relaxed silently ('report'
// flags every violating design, 'ignore' is refused), a graded field's exponent is
// a design variable, and the processes' repeatability makes a robust run.
#include "MatterFixture.h"

#include "coupling/MatterAdapter.h"
#include "optimization/Engine.h"
#include "optimization/Persistence.h"
#include "optimization/Problem.h"

#include <gtest/gtest.h>

#include <algorithm>

using namespace matter_test;
using namespace resonant::optimization;

namespace {

std::shared_ptr<const DesignEvaluator> matterAdapter(const Project& p, const json& config)
{
    auto ev = resonant::coupling::bindMatterAdapter(designSnapshot(p), config);
    EXPECT_TRUE(ev.ok()) << ev.message();
    return ev ? ev.value() : nullptr;
}

}  // namespace

TEST(MatterOptimization, AThicknessVariableMovesTheFrequencyTheExpectedWay)
{
    auto p = example("b-energy-converter.resonant");
    auto ev = matterAdapter(*p, {{"architecture", "arch-bonded"}, {"stack", "st-beam"}, {"analyses", json::array({{{"analysis", "modes"}}})}});
    ASSERT_TRUE(ev);
    const std::string t = "matter/layer/st-beam/0/thickness";
    ASSERT_NE(ev->capabilities().variable(t), nullptr);
    ASSERT_NE(ev->capabilities().quantity("modes.f1"), nullptr);
    const Evaluation thin = ev->evaluate({{t, 4e-4}}, "matter.analyses");
    const Evaluation thick = ev->evaluate({{t, 8e-4}}, "matter.analyses");
    ASSERT_TRUE(thin.ok() && thick.ok()) << thin.message << thick.message;
    EXPECT_GT(thick.quantities.at("modes.f1"), thin.quantities.at("modes.f1"));
    EXPECT_NE(std::find(thin.warnings.begin(), thin.warnings.end(), "an optimized architecture is a prediction, not a validated design"), thin.warnings.end());
    const Evaluation bad = ev->evaluate({{"matter/layer/st-beam/9/thickness", 1e-4}}, "matter.analyses");
    EXPECT_EQ(bad.status, Evaluation::Status::InvalidDesign);
}

TEST(MatterOptimization, AMaterialChoiceChangesTheResult)
{
    auto p = example("b-energy-converter.resonant");
    auto ev = matterAdapter(*p, {{"architecture", "arch-bonded"},
                        {"stack", "st-beam"},
                        {"analyses", json::array({{{"analysis", "laminate"}}})},
                        {"materialChoices", {{"encapsulation", json::array({"mat-fam-parylene", "mat-fam-epoxy"})}}}});
    ASSERT_TRUE(ev);
    const std::string m = "matter/region/encapsulation/material";
    ASSERT_NE(ev->capabilities().variable(m), nullptr);
    EXPECT_EQ(ev->capabilities().variable(m)->kind, VariableKind::Categorical);
    const Evaluation parylene = ev->evaluate({{m, 0.0}}, "matter.analyses");
    const Evaluation epoxy = ev->evaluate({{m, 1.0}}, "matter.analyses");
    ASSERT_TRUE(parylene.ok() && epoxy.ok());
    EXPECT_NE(parylene.quantities.at("laminate.massPerArea"), epoxy.quantities.at("laminate.massPerArea"));
}

TEST(MatterOptimization, ArchitecturesThatCannotBeMadeAreIdentified)
{
    auto p = example("b-energy-converter.resonant");
    const json config{{"architecture", "arch-bonded"}, {"stack", "st-beam"}, {"analyses", json::array({{{"analysis", "modes"}}})}};
    const std::string t = "matter/layer/st-beam/0/thickness";
    auto constrained = matterAdapter(*p, config);
    ASSERT_TRUE(constrained);
    const Evaluation thin = constrained->evaluate({{t, 2e-4}}, "matter.analyses");  // below the printable 0.3 mm
    ASSERT_TRUE(thin.ok()) << thin.message;
    EXPECT_GE(thin.quantities.at("manufacturing.violations"), 1.0);
    EXPECT_DOUBLE_EQ(thin.quantities.at("manufacturing.feasible"), 0.0);
    json reject = config;
    reject["manufacturing"] = "reject";
    auto rejecting = matterAdapter(*p, reject);
    const Evaluation refused = rejecting->evaluate({{t, 2e-4}}, "matter.analyses");
    EXPECT_EQ(refused.status, Evaluation::Status::InvalidDesign);
    EXPECT_NE(refused.message.find("cannot be manufactured"), std::string::npos) << refused.message;
    EXPECT_TRUE(rejecting->evaluate({{t, 6e-4}}, "matter.analyses").ok());
}

TEST(MatterOptimization, CompetingObjectivesGiveAParetoSet)
{
    auto p = example("g-thickness-tradeoff.resonant");
    const OptimizationWorkspace w = resonant::optimization::workspaceOf(*p);
    ASSERT_EQ(w.problems.size(), 1u);
    OptimizationProblem problem = w.problems.front();
    problem.algorithm.maxEvaluations = 160;
    auto ev = matterAdapter(*p, problem.adapterConfig);
    ASSERT_TRUE(ev);
    ASSERT_TRUE(problem.validateAgainst(ev->capabilities()).ok()) << problem.validateAgainst(ev->capabilities()).message();
    auto run = runOptimization(problem, ev);
    ASSERT_TRUE(run.ok()) << run.message();
    const auto& r = run.value();
    ASSERT_GE(r.pareto.size(), 3u) << "the two objectives are not collapsed into one score";
    std::vector<std::pair<double, double>> front;
    for (size_t i : r.pareto)
        front.emplace_back(r.candidates[i].evaluation.quantities.at("laminate.bendingStiffness"), r.candidates[i].evaluation.quantities.at("harvester.power"));
    std::sort(front.begin(), front.end());
    for (size_t i = 1; i < front.size(); ++i)
        EXPECT_LE(front[i].second, front[i - 1].second) << "on the front, more stiffness costs power";
    EXPECT_LT(front.back().second, front.front().second);
    for (size_t i : r.pareto)
        EXPECT_DOUBLE_EQ(r.candidates[i].evaluation.quantities.at("manufacturing.violations"), 0.0);
}

namespace {

// The trade-off problem over the substrate and PZT thicknesses, with its space built from
// the adapter's offered variables and no constraint of its own.
OptimizationProblem tradeoff(const Project& p, const json& mode, const DesignEvaluator& ev, int evaluations)
{
    OptimizationProblem problem = resonant::optimization::workspaceOf(p).problems.front();
    problem.adapterConfig["manufacturing"] = mode;
    problem.constraints.clear();
    problem.space.variables.clear();
    for (const auto& v : ev.capabilities().variables)
        problem.space.variables.push_back(v);
    problem.algorithm.maxEvaluations = evaluations;
    return problem;
}

bool mentions(const std::vector<std::string>& lines, const std::string& text)
{
    return std::any_of(lines.begin(), lines.end(), [&](const std::string& l) { return l.find(text) != std::string::npos; });
}

}  // namespace

TEST(MatterOptimization, TheManufacturingConstraintIsRequiredAndInfeasibleDesignsStayVisible)
{
    auto p = example("g-thickness-tradeoff.resonant");
    json config = resonant::optimization::workspaceOf(*p).problems.front().adapterConfig;
    auto ev = matterAdapter(*p, config);
    ASSERT_TRUE(ev);
    const auto& required = ev->capabilities().requiredConstraints;
    ASSERT_EQ(required.size(), 1u);
    EXPECT_EQ(required.front().constraint.quantity, "manufacturing.violations");
    EXPECT_TRUE(required.front().constraint.hard);
    // A problem without the constraint gets it, and says so.
    OptimizationProblem problem = tradeoff(*p, "constrain", *ev, 96);
    auto run = runOptimization(problem, ev);
    ASSERT_TRUE(run.ok()) << run.message();
    const RunRecord& r = run.value();
    EXPECT_TRUE(mentions(r.notes, "the adapter requires the constraint")) << "the added constraint is stated";
    bool listed = false;
    for (const auto& k : r.problem["constraints"])
        listed = listed || k.value("quantity", std::string()) == "manufacturing.violations";
    EXPECT_TRUE(listed) << "the run's problem records the constraint it was run with";
    int infeasible = 0;
    for (const auto& c : r.candidates)
        if (c.evaluation.ok() && c.evaluation.quantities.at("manufacturing.violations") > 0.0) {
            ++infeasible;
            EXPECT_FALSE(c.feasible) << "a design that cannot be made is never feasible";
        }
    EXPECT_GT(infeasible, 0) << "the space reaches below the printable 0.3 mm: such designs are evaluated and kept, marked infeasible";
    ASSERT_FALSE(r.pareto.empty());
    for (size_t i : r.pareto)
        EXPECT_DOUBLE_EQ(r.candidates[i].evaluation.quantities.at("manufacturing.violations"), 0.0);
    // A problem that already holds an equivalent constraint is not given a second one.
    OptimizationProblem own = resonant::optimization::workspaceOf(*p).problems.front();
    own.algorithm.maxEvaluations = 24;
    auto ownRun = runOptimization(own, ev);
    ASSERT_TRUE(ownRun.ok()) << ownRun.message();
    EXPECT_FALSE(mentions(ownRun.value().notes, "the adapter requires the constraint"));
    // The record, saved and reloaded, keeps the front and the infeasible candidates.
    auto back = runRecordFromJson(toJson(r));
    ASSERT_TRUE(back.ok()) << back.message();
    EXPECT_EQ(back.value().pareto, r.pareto);
    EXPECT_EQ(back.value().candidates.size(), r.candidates.size());
}

TEST(MatterOptimization, ReportModeFlagsEveryViolatingDesignAndIgnoreIsRefused)
{
    auto p = example("g-thickness-tradeoff.resonant");
    json config = resonant::optimization::workspaceOf(*p).problems.front().adapterConfig;
    config["manufacturing"] = "report";
    auto ev = matterAdapter(*p, config);
    ASSERT_TRUE(ev);
    EXPECT_TRUE(ev->capabilities().requiredConstraints.empty());
    EXPECT_TRUE(mentions(ev->capabilities().limitations, "reported, not enforced"));
    auto run = runOptimization(tradeoff(*p, "report", *ev, 96), ev);
    ASSERT_TRUE(run.ok()) << run.message();
    int violating = 0;
    for (const auto& c : run.value().candidates)
        if (c.evaluation.ok() && c.evaluation.quantities.at("manufacturing.violations") > 0.0) {
            ++violating;
            EXPECT_TRUE(mentions(c.evaluation.warnings, "reported, not enforced")) << "every violating evaluation says so";
        }
    EXPECT_GT(violating, 0);
    config["manufacturing"] = "ignore";
    auto ignored = resonant::coupling::bindMatterAdapter(designSnapshot(*p), config);
    ASSERT_FALSE(ignored.ok());
    EXPECT_NE(ignored.message().find("silently"), std::string::npos) << ignored.message();
    config["manufacturing"] = "sometimes";
    EXPECT_FALSE(resonant::coupling::bindMatterAdapter(designSnapshot(*p), config).ok());
}

TEST(MatterOptimization, AGradedFieldsExponentIsADesignVariable)
{
    auto p = example("d-graded-metal-ceramic.resonant");
    resonant::matter::Architecture a = architecture(*p, "arch-step");
    // A density graded through the alumina layer by a power law.
    resonant::materials::MaterialField rho;
    rho.id = "rho-alumina";
    rho.region = "alumina";
    rho.property = "mechanical.density";
    rho.value0 = {3950.0};
    rho.value1 = {1500.0};
    rho.profile = "power-law";
    rho.exponent = 1.0;
    rho.coordinate = 2;
    rho.q0 = 0.0;
    rho.q1 = 0.1;
    a.materialFields = {rho};
    put(*p, a);
    const json options{{"mesh", {{"elementsU", 6}, {"elementsV", 1}}}, {"modes", 1}};
    const json analysis{{"analysis", "layered-solid"}, {"options", options}};
    auto ev = matterAdapter(*p, {{"architecture", "arch-step"}, {"stack", "st-fgm"}, {"analyses", json::array({analysis})}});
    ASSERT_TRUE(ev);
    const std::string g = "matter/field/rho-alumina/exponent";
    ASSERT_NE(ev->capabilities().variable(g), nullptr);
    const Evaluation linear = ev->evaluate({{g, 1.0}}, "matter.analyses");
    const Evaluation steep = ev->evaluate({{g, 3.0}}, "matter.analyses");
    ASSERT_TRUE(linear.ok() && steep.ok()) << linear.message << steep.message;
    // s^3 stays near the dense value over more of the range: more mass.
    EXPECT_GT(steep.quantities.at("layered-solid.mass"), linear.quantities.at("layered-solid.mass"));
    EXPECT_EQ(ev->evaluate({{g, -1.0}}, "matter.analyses").status, Evaluation::Status::InvalidDesign);
}

TEST(MatterOptimization, TheProcessesRepeatabilityMakesARobustRun)
{
    auto p = example("g-thickness-tradeoff.resonant");
    const resonant::matter::Architecture a = architecture(*p, "arch-bonded");
    const auto tolerances = resonant::coupling::manufacturingTolerances(a, "st-beam");
    ASSERT_EQ(tolerances.size(), 2u);
    EXPECT_EQ(tolerances.front().binding, "matter/layer/st-beam/0/thickness");
    EXPECT_EQ(tolerances.front().distribution, Distribution::Normal);
    EXPECT_TRUE(tolerances.front().relative);
    EXPECT_DOUBLE_EQ(tolerances.front().width, 0.05);
    EXPECT_NE(tolerances.front().source.find("repeatability"), std::string::npos);
    json config = resonant::optimization::workspaceOf(*p).problems.front().adapterConfig;
    config["variables"] = json::array({"matter/layer/st-beam/0/thickness"});
    auto ev = matterAdapter(*p, config);
    ASSERT_TRUE(ev);
    OptimizationProblem problem = tradeoff(*p, "constrain", *ev, 4);
    problem.objectives.resize(1);  // the stiffness only
    problem.objectives[0] = resonant::optimization::workspaceOf(*p).problems.front().objectives[1];
    problem.space.variables.front().lower = 3.1e-4;  // just above the printable 0.3 mm
    problem.space.variables.front().upper = 4.0e-4;
    problem.space.variables.front().initial = 4.0e-4;
    problem.algorithm.algorithm = "sweep";
    problem.algorithm.pointsPerVariable = 2;
    problem.robust.enabled = true;
    problem.robust.parameters = {tolerances.front()};
    problem.robust.samples = 32;
    problem.robust.requiredProbability = 0.95;
    auto run = runOptimization(problem, ev);
    ASSERT_TRUE(run.ok()) << run.message();
    std::map<long, const Candidate*> byMicrons;
    for (const auto& c : run.value().candidates)
        byMicrons[std::lround(c.point.values.begin()->second * 1e6)] = &c;
    ASSERT_TRUE(byMicrons.count(310) && byMicrons.count(400));
    // 0.31 mm: nominally makeable, but 5 % repeatability takes about a quarter of the parts below 0.3 mm.
    EXPECT_DOUBLE_EQ(byMicrons[310]->evaluation.quantities.at("manufacturing.violations"), 0.0);
    EXPECT_FALSE(byMicrons[310]->feasible);
    // 0.40 mm: five standard deviations from the limit.
    EXPECT_TRUE(byMicrons[400]->feasible);
}

