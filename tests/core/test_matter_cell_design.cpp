// Architecture as a design variable (REQ-CHAT-20261128-105, RES-FAM-050): the optimizer's
// architecture adapter with the dimensions, the solid fraction and the topology of features as
// variables, cell quantities from the homogenization, manufacturing from the report of the
// internal geometry, an inverse design checked against a direct search, and tolerances.
#include "MatterFixture.h"

#include "coupling/MatterAdapter.h"
#include "matter/Families.h"
#include "optimization/Engine.h"
#include "optimization/Persistence.h"
#include "optimization/Problem.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace matter_test;
using namespace resonant::optimization;
using namespace resonant::matter;

namespace {

const double kPi = 3.14159265358979323846;

SourcedValue metres(double v)
{
    SourcedValue s;
    s.value = v;
    s.unit = "m";
    s.provenance = "assumed";
    return s;
}

// The multimaterial example with a cubic lattice in its core, and its powder-bed process described.
std::unique_ptr<Project> latticeProject(double strut = 6e-4)
{
    auto project = example("f-multimaterial-structure.resonant");
    Architecture a = architecture(*project, "arch-multi");
    Feature f;
    f.id = "cells";
    f.kind = "lattice";
    f.region = "core";
    f.materialId = "mat-fam-al6061";
    f.shape = "strut-network";
    f.family = "cubic";
    f.dimensions["cellSize"] = metres(4e-3);
    f.dimensions["strutDiameter"] = metres(strut);
    f.distribution = "periodic";
    a.features = {f};
    for (auto& p : a.processes)
        if (p.id == "proc-pbf-al") {
            p.parameters["buildDirection"] = {0.0, 0.0, 1.0};
            p.constraints = {{"minStrutDiameter", 4e-4},
                             {"minSelfSupportingAngle", 40.0 * kPi / 180.0},
                             {"maxBridgeLength", 5e-3},
                             {"featureKinds", {"lattice"}},
                             {"dimensionalTolerance", 5e-5},
                             {"materialClasses", {"metal"}},
                             {"source", "the machine's design guide (illustrative)"}};
        }
    put(*project, a);
    return project;
}

const json kConfig{{"architecture", "arch-multi"}, {"cells", json::array({{{"feature", "cells"}, {"properties", {"elastic"}}, {"voxels", 10}}})}};
const char* kStrut = "matter/feature/cells/dimension/strutDiameter";

std::shared_ptr<const DesignEvaluator> adapter(const Project& p, const json& config)
{
    auto ev = resonant::coupling::bindMatterAdapter(designSnapshot(p), config);
    EXPECT_TRUE(ev.ok()) << ev.message();
    return ev ? ev.value() : nullptr;
}

}  // namespace

TEST(MatterCellDesign, TheInternalGeometryIsADesignVariableAndItsCellAQuantity)
{
    auto p = latticeProject();
    auto ev = adapter(*p, kConfig);
    ASSERT_TRUE(ev);
    // The variables: the strut diameter and the cell size; the quantities of the cell.
    ASSERT_NE(ev->capabilities().variable(kStrut), nullptr);
    EXPECT_NE(ev->capabilities().variable("matter/feature/cells/dimension/cellSize"), nullptr);
    for (const char* q : {"cell.cells.relativeDensity", "cell.cells.E1", "cell.cells.G12", "cell.cells.density", "manufacturing.violations", "manufacturing.unassessed"})
        EXPECT_NE(ev->capabilities().quantity(q), nullptr) << q;
    const Evaluation thin = ev->evaluate({{kStrut, 5e-4}}, "matter.analyses");
    const Evaluation thick = ev->evaluate({{kStrut, 9e-4}}, "matter.analyses");
    ASSERT_TRUE(thin.ok() && thick.ok()) << thin.message << thick.message;
    // The solid fraction is the family's exact closed form, 3 pi rho^2 - 8 sqrt(2) rho^3 with rho = r / a.
    auto exact = [](double d) {
        const double rho = 0.5 * d / 4e-3;
        return 3.0 * kPi * rho * rho - 8.0 * std::sqrt(2.0) * rho * rho * rho;
    };
    EXPECT_NEAR(thin.quantities.at("cell.cells.relativeDensity"), exact(5e-4), 1e-12);
    EXPECT_NEAR(thick.quantities.at("cell.cells.relativeDensity"), exact(9e-4), 1e-12);
    // Thicker struts: stiffer and heavier, the two objectives that conflict.
    EXPECT_GT(thick.quantities.at("cell.cells.E1"), thin.quantities.at("cell.cells.E1"));
    EXPECT_GT(thick.quantities.at("cell.cells.density"), thin.quantities.at("cell.cells.density"));
    // The values of a coarse voxel model rank designs; the evaluation says that they are not converged.
    bool said = false;
    for (const auto& w : thin.warnings)
        said = said || w.find("not converged") != std::string::npos;
    EXPECT_TRUE(said);
    // A strut below the process minimum is a manufacturing violation of the internal geometry.
    const Evaluation fine = ev->evaluate({{kStrut, 3e-4}}, "matter.analyses");
    ASSERT_TRUE(fine.ok()) << fine.message;
    EXPECT_GE(fine.quantities.at("manufacturing.violations"), 1.0);
    EXPECT_DOUBLE_EQ(thin.quantities.at("manufacturing.violations"), 0.0);
    // Valid geometry is not thereby feasible: what the descriptions do not answer is counted.
    EXPECT_GE(thin.quantities.at("manufacturing.unassessed"), 1.0);
    EXPECT_DOUBLE_EQ(thin.quantities.at("manufacturing.feasible"), 0.0);
    // A strut too stout for the family's description is an invalid design, with the reason.
    const Evaluation stout = ev->evaluate({{kStrut, 1.2e-3}}, "matter.analyses");
    EXPECT_EQ(stout.status, Evaluation::Status::InvalidDesign);
}

TEST(MatterCellDesign, TheSolidFractionAndTheTopologyAreVariablesToo)
{
    auto p = latticeProject();
    json config = kConfig;
    config["cells"][0]["properties"] = json::array();
    config["familyChoices"] = {{"cells", {"cubic", "octet-truss", "gyroid"}}};
    config["variables"] = {"matter/feature/cells/relativeDensity", "matter/feature/cells/family"};
    auto ev = adapter(*p, config);
    ASSERT_TRUE(ev);
    const std::string rho = "matter/feature/cells/relativeDensity", family = "matter/feature/cells/family";
    ASSERT_NE(ev->capabilities().variable(rho), nullptr);
    ASSERT_NE(ev->capabilities().variable(family), nullptr);
    EXPECT_EQ(ev->capabilities().variable(family)->kind, VariableKind::Categorical);
    // Asking for a solid fraction sets the strut through the family's geometry.
    const Evaluation fifth = ev->evaluate({{rho, 0.1}}, "matter.analyses");
    ASSERT_TRUE(fifth.ok()) << fifth.message;
    EXPECT_NEAR(fifth.quantities.at("cell.cells.relativeDensity"), 0.1, 1e-8);
    // Another topology with the same strut has another solid fraction; a sheet family takes it as a wall.
    const Evaluation cubic = ev->evaluate({{family, 0.0}}, "matter.analyses");
    const Evaluation octet = ev->evaluate({{family, 1.0}}, "matter.analyses");
    const Evaluation gyroid = ev->evaluate({{family, 2.0}}, "matter.analyses");
    ASSERT_TRUE(cubic.ok() && octet.ok() && gyroid.ok()) << octet.message << gyroid.message;
    EXPECT_GT(octet.quantities.at("cell.cells.relativeDensity"), 2.0 * cubic.quantities.at("cell.cells.relativeDensity"));
    // The gyroid's first-order form (3.0915 t / a) overestimates at this thickness; the count is used.
    EXPECT_LT(gyroid.quantities.at("cell.cells.relativeDensity"), 3.0915 * 6e-4 / 4e-3);
    EXPECT_GT(gyroid.quantities.at("cell.cells.relativeDensity"), 0.85 * 3.0915 * 6e-4 / 4e-3);
    // The octet truss along z has struts in the layer: with the process's bridge length they are bridged.
    EXPECT_DOUBLE_EQ(octet.quantities.at("manufacturing.violations"), 0.0);
    EXPECT_EQ(ev->evaluate({{family, 7.0}}, "matter.analyses").status, Evaluation::Status::InvalidDesign);
    EXPECT_EQ(ev->evaluate({{rho, 0.95}}, "matter.analyses").status, Evaluation::Status::InvalidDesign);  // beyond the family's description
}

TEST(MatterCellDesign, AnInverseDesignMeetsItsTargetWithTheLeastMaterialAndIsCheckedByADirectSearch)
{
    // A target stiffness with minimum mass: E1 of the cell at least 2 GPa, the solid fraction as small as possible.
    auto p = latticeProject();
    auto ev = adapter(*p, kConfig);
    ASSERT_TRUE(ev);
    const double target = 2e9;
    auto problem = problemFromJson(
        {{"format", "resonant.optimization.problem"},
         {"version", 1},
         {"id", "inverse-cell"},
         {"name", "Lightest cell of a target stiffness"},
         {"adapter", "matter"},
         {"model", "matter.analyses"},
         {"adapterConfig", kConfig},
         {"designSpace",
          {{"derived", json::array()},
           {"variables",
            {{{"active", true}, {"binding", kStrut}, {"id", "cells.strutDiameter"}, {"initial", 6e-4}, {"kind", "continuous"}, {"label", "Strut diameter"},
              {"locked", false}, {"lower", 4e-4}, {"upper", 9.5e-4}, {"role", "dimension"}, {"unit", "m"}, {"group", "features"}}}}}},
         {"objectives", {{{"id", "mass"}, {"label", "Solid fraction"}, {"quantity", "cell.cells.relativeDensity"}, {"scale", 0.1}, {"sense", "minimize"}, {"weight", 1.0}}}},
         {"constraints",
          {{{"id", "stiff"}, {"label", "Stiff enough"}, {"quantity", "cell.cells.E1"}, {"relation", ">="}, {"limit", target}, {"hard", true}, {"scale", 1e9},
            {"category", "physical"}}}},
         {"algorithm", {{"algorithm", "nelder-mead"}, {"maxEvaluations", 28}, {"seed", 1}}}});
    ASSERT_TRUE(problem.ok()) << problem.message();
    OptimizationProblem inverse = problem.value();
    ASSERT_TRUE(inverse.validateAgainst(ev->capabilities()).ok()) << inverse.validateAgainst(ev->capabilities()).message();
    auto run = runOptimization(inverse, ev);
    ASSERT_TRUE(run.ok()) << run.message();
    ASSERT_TRUE(run.value().best);
    const Evaluation& best = run.value().candidates[*run.value().best].evaluation;
    EXPECT_GE(best.quantities.at("cell.cells.E1"), target * (1.0 - 1e-6));
    // A direct search on the same model: E1 grows with the strut, so the lightest feasible design is
    // the thinnest strut that reaches the target. Bisection on the adapter's own evaluation.
    double lo = 4e-4, hi = 9.5e-4;
    ASSERT_LT(ev->evaluate({{kStrut, lo}}, "matter.analyses").quantities.at("cell.cells.E1"), target);
    ASSERT_GT(ev->evaluate({{kStrut, hi}}, "matter.analyses").quantities.at("cell.cells.E1"), target);
    for (int i = 0; i < 8; ++i) {
        const double mid = 0.5 * (lo + hi);
        (ev->evaluate({{kStrut, mid}}, "matter.analyses").quantities.at("cell.cells.E1") < target ? lo : hi) = mid;
    }
    const double least = ev->evaluate({{kStrut, hi}}, "matter.analyses").quantities.at("cell.cells.relativeDensity");
    // The optimizer's design is within 5 % of that least solid fraction, and not below it.
    EXPECT_GE(best.quantities.at("cell.cells.relativeDensity"), least * (1.0 - 0.02));
    EXPECT_LE(best.quantities.at("cell.cells.relativeDensity"), least * 1.05);
    // The manufacturing constraint was required of the problem without being listed in it.
    bool required = false;
    for (const auto& k : ev->capabilities().requiredConstraints)
        required = required || k.constraint.quantity == "manufacturing.violations";
    EXPECT_TRUE(required);
    EXPECT_DOUBLE_EQ(best.quantities.at("manufacturing.violations"), 0.0);
    // The result is a prediction of a local search, and the evaluation says what it is not.
    bool prediction = false;
    for (const auto& w : best.warnings)
        prediction = prediction || w.find("not a validated design") != std::string::npos;
    EXPECT_TRUE(prediction);
}

TEST(MatterCellDesign, TheProcessToleranceGivesTheUncertainDimensionsOfARobustRun)
{
    auto p = latticeProject();
    const Architecture a = architecture(*p, "arch-multi");
    const auto tolerances = resonant::coupling::featureTolerances(a);
    ASSERT_EQ(tolerances.size(), 1u);
    EXPECT_EQ(tolerances[0].binding, kStrut);
    EXPECT_EQ(tolerances[0].distribution, Distribution::Uniform);
    EXPECT_NEAR(tolerances[0].width, 5e-5, 1e-18);  // plus or minus the stated dimensional tolerance
    EXPECT_FALSE(tolerances[0].relative);
    EXPECT_NE(tolerances[0].source.find("dimensional tolerance"), std::string::npos);
    // The bounds of the performance over that band, evaluated at its ends: E1 is monotonic in the strut.
    auto ev = adapter(*p, kConfig);
    ASSERT_TRUE(ev);
    const double low = ev->evaluate({{kStrut, 6e-4 - 5e-5}}, "matter.analyses").quantities.at("cell.cells.E1");
    const double nominal = ev->evaluate({{kStrut, 6e-4}}, "matter.analyses").quantities.at("cell.cells.E1");
    const double high = ev->evaluate({{kStrut, 6e-4 + 5e-5}}, "matter.analyses").quantities.at("cell.cells.E1");
    EXPECT_LT(low, nominal);
    EXPECT_LT(nominal, high);
    EXPECT_GT((high - low) / nominal, 0.2);  // 8 % on the diameter is far more on the stiffness
    // No tolerance is invented: a process that states none gives no uncertain parameter.
    Architecture bare = a;
    for (auto& process : bare.processes)
        process.constraints = json::object();
    EXPECT_TRUE(resonant::coupling::featureTolerances(bare).empty());
}
