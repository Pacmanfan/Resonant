// Inverse design of a programmable plate (Prompt 36, REQ-CHAT-20261128-159, RES-FPCM-024..026): the
// optimization framework's adapter offers each cell's achievable shunts, solves the field of every
// candidate, finds the configuration that suppresses the wave behind the region (the same as an
// exhaustive search), promotes it as a commanded state, and reports each cell's sensitivity.
#include "coupling/FpcmOptimization.h"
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

constexpr double kFrequency = 3000.0;

std::unique_ptr<Project> plateProject()
{
    fpcm::FieldResponsiveMaterial m;
    m.id = "pzt5a-patch";
    m.material = {"piezoelectric-catalog", "PZT-5A", ""};
    m.mechanism = "piezoelectric.shunt-stiffness";
    m.controls = {{"shunt", "shunt-impedance", "-", ""}};
    m.state = {{"shunt", "Shunt (0 short, 1 open, 2 resistance, 3 capacitance)", "1", materialstate::VariableClass::Reversible, ""},
               {"shuntValue", "Shunt resistance or capacitance", "ohm or F", materialstate::VariableClass::Reversible, ""}};
    fpcm::Workspace w;
    w.materials = {m};
    fpcm::ProgrammableRegion r;
    r.id = "band";
    r.material = m.id;
    r.length = 0.04;
    r.width = 0.02;
    r.thickness = 0.5e-3;
    r.cellsX = 4;
    r.cellsY = 2;
    w.regions = {r};
    auto project = Project::createNew("fpcm");
    fpcm::storeWorkspace(*project, w);
    return project;
}

json configuration()
{
    return {{"region", "band"},
            {"frequency", kFrequency},
            {"plate",
             {{"length", 0.26}, {"width", 0.14}, {"regionX", 0.11}, {"regionY", 0.06}, {"youngsModulus", 70e9}, {"poissonRatio", 0.33},
              {"density", 2700.0}, {"thickness", 1e-3}, {"lossFactor", 0.002}, {"elementsPerCell", 2}, {"border", 0.05}, {"borderLoss", 2.0}}},
            {"source", {{"kind", "line"}, {"position", 0.07}, {"amplitude", 1.0}}},
            {"targets", {{{"id", "behind"}, {"x0", 0.16}, {"y0", 0.06}, {"x1", 0.19}, {"y1", 0.08}}}},
            {"search", {{"x0", 0.15}, {"y0", 0.05}, {"x1", 0.20}, {"y1", 0.09}}},
            {"choices", {"short", "open", "resistance"}}};
}

}  // namespace

TEST(FpcmOptimization, TheAdapterOffersTheCellsAchievableStatesAndSolvesEachCandidate)
{
    auto p = plateProject();
    auto ev = bindFpcmAdapter(designSnapshot(*p), configuration());
    ASSERT_TRUE(ev.ok()) << ev.message();
    const Capabilities& c = ev.value()->capabilities();
    EXPECT_EQ(c.adapterId, kFpcmAdapterId);
    ASSERT_EQ(c.variables.size(), 8u);
    EXPECT_EQ(c.variables[0].kind, VariableKind::Categorical);
    EXPECT_EQ(c.variables[0].choices, (std::vector<std::string>{"short", "open", "resistance"}));
    for (const char* q : {"target.behind.energy", "target.behind.ratio", "target.behind.suppression", "switchedCells", "inputPower", "dissipatedPower"})
        EXPECT_NE(c.quantity(q), nullptr) << q;
    // The baseline (every cell shorted) is its own reference.
    const Evaluation base = ev.value()->evaluate({}, "fpcm.plate-wave");
    ASSERT_TRUE(base.ok()) << base.message;
    EXPECT_NEAR(base.quantities.at("target.behind.ratio"), 1.0, 1e-12);
    EXPECT_EQ(base.quantities.at("switchedCells"), 0.0);
    EXPECT_NEAR(base.quantities.at("dissipatedPower") / base.quantities.at("inputPower"), 1.0, 1e-6);
    // A resistive cell changes the field; invalid choices and models are refused.
    const Evaluation one = ev.value()->evaluate({{"fpcm/cell/1,0", 2.0}}, "fpcm.plate-wave");
    ASSERT_TRUE(one.ok()) << one.message;
    EXPECT_EQ(one.quantities.at("switchedCells"), 1.0);
    EXPECT_NE(one.quantities.at("target.behind.energy"), base.quantities.at("target.behind.energy"));
    EXPECT_EQ(ev.value()->evaluate({{"fpcm/cell/1,0", 3.0}}, "fpcm.plate-wave").status, Evaluation::Status::InvalidDesign);
    EXPECT_EQ(ev.value()->evaluate({{"fpcm/cell/9,0", 1.0}}, "fpcm.plate-wave").status, Evaluation::Status::InvalidDesign);
    EXPECT_EQ(ev.value()->evaluate({}, "fpcm.voltage-to-stiffness").status, Evaluation::Status::Refused);
    // A mechanism that cannot be programmed this way is refused at binding.
    json other = configuration();
    other["choices"] = {"short", "negative-capacitance"};
    EXPECT_FALSE(bindFpcmAdapter(designSnapshot(*p), other).ok());
}

TEST(FpcmOptimization, TheEngineFindsTheBestConfigurationAndPromotesItAsACommandedState)
{
    auto p = plateProject();
    auto bound = bindFpcmAdapter(designSnapshot(*p), configuration());
    ASSERT_TRUE(bound.ok()) << bound.message();
    auto ev = bound.value();
    // Two free cells (the rest shorted): an exhaustive sweep of their 3 x 3 states.
    OptimizationProblem prob;
    prob.id = "suppress-behind";
    prob.name = "Suppress the wave behind the band";
    prob.adapterId = kFpcmAdapterId;
    prob.adapterConfig = configuration();
    prob.modelId = "fpcm.plate-wave";
    for (const char* b : {"fpcm/cell/1,0", "fpcm/cell/2,1"})
        prob.space.variables.push_back(*ev->capabilities().variable(b));
    Objective o;
    o.id = "suppression";
    o.label = "suppression behind";
    o.quantity = "target.behind.suppression";
    o.sense = Sense::Maximize;
    o.scale = 1.0;
    prob.objectives = {o};
    prob.algorithm.algorithm = "sweep";
    prob.algorithm.pointsPerVariable = 3;
    prob.algorithm.maxEvaluations = 9;
    ASSERT_TRUE(prob.validateAgainst(ev->capabilities()).ok()) << prob.validateAgainst(ev->capabilities()).message();
    auto run = runOptimization(prob, ev);
    ASSERT_TRUE(run.ok()) << run.message();
    ASSERT_TRUE(run.value().best.has_value());
    const Candidate& best = run.value().candidates[*run.value().best];
    // The same as solving every combination directly.
    double bestDirect = -1e300;
    for (int a = 0; a < 3; ++a)
        for (int b = 0; b < 3; ++b) {
            const Evaluation e = ev->evaluate({{"fpcm/cell/1,0", double(a)}, {"fpcm/cell/2,1", double(b)}}, "fpcm.plate-wave");
            ASSERT_TRUE(e.ok()) << e.message;
            bestDirect = std::max(bestDirect, e.quantities.at("target.behind.suppression"));
        }
    EXPECT_NEAR(best.evaluation.quantities.at("target.behind.suppression"), bestDirect, 1e-12);
    EXPECT_GT(bestDirect, 0.0);
    // Promoted: a commanded snapshot of the region, valid, holding the chosen shunts.
    std::map<std::string, double, std::less<>> bindings;
    for (const auto& [k, v] : best.point.values)
        bindings["fpcm/cell/" + k.substr(std::string("fpcm/cell/").size())] = v;
    ASSERT_TRUE(ev->apply(bindings, *p).ok());
    auto w = fpcm::workspaceOf(*p);
    ASSERT_TRUE(w.ok());
    ASSERT_TRUE(w.value().validate().ok()) << w.value().validate().message();
    ASSERT_EQ(w.value().history.size(), 1u);
    EXPECT_EQ(w.value().history[0].kind, "commanded");
    auto cfg = configurationFromSnapshot(w.value(), w.value().history[0], kFrequency);
    ASSERT_TRUE(cfg.ok()) << cfg.message();
    // Each cell's sensitivity: how much the target's energy moves when that cell alone changes.
    auto plate = plateFromJson(configuration()["plate"]).value();
    auto source = sourceFromJson(configuration()["source"]).value();
    auto target = targetsFromJson(configuration()["targets"]).value().front();
    auto s = cellSensitivity(w.value(), cfg.value(), plate, source, target, kFrequency, {{"short", 0, 0}, {"open", 0, 0}});
    ASSERT_TRUE(s.ok()) << s.message();
    EXPECT_GE(s.value().size(), 8u);
    for (const auto& x : s.value())
        EXPECT_TRUE(std::isfinite(x.relativeChange));
}
