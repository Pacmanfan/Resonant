// Demonstration K, Architected Matter (REQ-CHAT-20261128-050): the numbers its scenes state, computed
// on the example project it opens (examples/matter/k-architected-panel.resonant) through the services
// the demonstration calls. AP-1 is a sandwich panel: two brazed aluminium skins on a printed cubic
// lattice core graded through its thickness, with a PZT sensing skin bonded on top, and two
// alternatives of it (a uniform core of the same mass, a finer lattice).
//
// The flagship scenes (REQ-CHAT-20261128-112): the unit cell resolved, resolved blocks of cells against the
// homogenized material, the optimization over the skins and the grading of the core, and the witness
// coupon whose synthetic runs calibrate the lower brazed joint and validate it on an independent run.
#include "LaboratoryFixture.h"

#include "coupling/MatterAdapter.h"
#include "matter/MatterArchitecture.h"
#include "optimization/Engine.h"
#include "optimization/Persistence.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>

using namespace laboratory_test;

namespace {

const json kStatic = {{"analysis", "static"}, {"loads", {{"outerPressure", 50000.0}}}, {"supports", {{"clamped", json::array({"u0", "u1"})}}}};

json criterion(const json& report, const std::string& id)
{
    for (const json& c : report.value("criteria", json::array()))
        if (c.value("id", std::string()) == id)
            return c;
    return json();
}

json finding(const json& report, const std::string& question)
{
    for (const json& f : report.value("findings", json::array()))
        if (f.value("question", std::string()) == question)
            return f;
    return json();
}

}  // namespace

TEST(ArchitectedMatterDemo, TheExampleIsAValidPanelWithTwoAlternatives)
{
    Fixture f("k-architected-panel.resonant", "matter");
    auto list = f.s.matter.architectures(f.local());
    ASSERT_TRUE(list) << list.error().message;
    ASSERT_EQ(list.value().size(), 3u);
    for (const json& a : list.value())
        EXPECT_EQ(a["errors"], 0) << a.dump();
    for (const char* id : {"ap-uniform", "ap-fine"}) {
        auto history = f.s.matter.evaluate(f.local(), id, "history", json::object());
        ASSERT_TRUE(history) << history.error().message;
        EXPECT_NE(history.value().dump().find("ap-graded@"), std::string::npos) << id << " is derived from AP-1";
    }
}

// Scene 10: the alternatives side by side. The finer lattice cannot be printed (the comparison reads
// the full manufacturability report, not only the layers), the three have the same mass per area
// (a graded region is averaged through its thickness), and at that mass the uniform core is stiffer
// and conducts more heat.
TEST(ArchitectedMatterDemo, TheComparisonFindsTheFineLatticeUnbuildableAtEqualMass)
{
    Fixture f("k-architected-panel.resonant", "matter");
    const json analyses = json::array({{{"analysis", "layered-solid"}, {"options", kStatic}}, {{"analysis", "layered-solid-thermal"}, {"options", json::object()}}});
    auto cmp = f.s.matter.compare(f.local(), {{"architectures", json::array({"ap-graded", "ap-uniform", "ap-fine"})}, {"analyses", analyses}});
    ASSERT_TRUE(cmp) << cmp.error().message;
    const json& m = cmp.value().result["metrics"];
    EXPECT_EQ(m["manufacturing.status"]["ap-graded"], "feasible");
    EXPECT_EQ(m["manufacturing.status"]["ap-uniform"], "feasible");
    EXPECT_EQ(m["manufacturing.status"]["ap-fine"], "infeasible");
    EXPECT_EQ(m["manufacturing.violations"]["ap-fine"].get<double>(), 1.0);
    EXPECT_EQ(m["manufacturing.violations"]["ap-graded"].get<double>(), 0.0);
    // 2 x 1 mm x 2700 + 10 mm x 0.09 x 2700 + 0.2 mm x 7750 kg/m^3.
    EXPECT_NEAR(m["mass.perArea"]["ap-graded"].get<double>(), 9.38, 1e-9);
    EXPECT_NEAR(m["mass.perArea"]["ap-uniform"].get<double>(), 9.38, 1e-9);
    const double graded = m["layered-solid.maxDisplacement"]["ap-graded"].get<double>();
    const double uniform = m["layered-solid.maxDisplacement"]["ap-uniform"].get<double>();
    EXPECT_GT(graded, 1.36e-4);
    EXPECT_LT(uniform, 1.36e-4);
    EXPECT_LT(m["layered-solid-thermal.heatFluxIn"]["ap-graded"].get<double>(), m["layered-solid-thermal.heatFluxIn"]["ap-uniform"].get<double>());
    EXPECT_LT(m["layered-solid.maxFailureIndex"]["ap-graded"].get<double>(), 1.0);
    EXPECT_FALSE(cmp.value().result.contains("score"));
}

// The graded core's effective properties are its mean through the thickness: read at the mid-plane
// alone, the core would have the solid fraction 0.06 instead of 0.09.
TEST(ArchitectedMatterDemo, TheGradedCoreIsAveragedThroughItsThickness)
{
    Fixture f("k-architected-panel.resonant", "matter");
    auto cmp = f.s.matter.compare(f.local(), {{"architectures", json::array({"ap-graded", "ap-uniform"})}});
    ASSERT_TRUE(cmp) << cmp.error().message;
    const json& m = cmp.value().result["metrics"];
    const double graded = m["effective.core.mechanical.density"]["ap-graded"].get<double>();
    EXPECT_NEAR(graded, m["effective.core.mechanical.density"]["ap-uniform"].get<double>(), 1e-6 * graded);
    EXPECT_NEAR(graded, 0.09 * 2700.0, 1e-3);
}

// Scene 7: each brazed joint takes the heat flux times its contact resistance (1e-4 m^2 K/W).
TEST(ArchitectedMatterDemo, TheBrazedJointsJumpIsTheHeatFluxTimesTheirResistance)
{
    Fixture f("k-architected-panel.resonant", "matter");
    auto r = f.s.matter.analyze(f.local(), "ap-graded", "st-panel", "layered-solid-thermal", json::object());
    ASSERT_TRUE(r) << r.error().message;
    const json& m = r.value()["metrics"];
    const double q = m["heatFluxIn"].get<double>();
    EXPECT_GT(q, 1e4);
    EXPECT_NEAR(m["maxInterfaceJump"].get<double>(), q * 1e-4, 1e-6 * q * 1e-4);
}

// Scenes 6 and 8: the static solution and the joints' initiation index, with the lower braze the most
// loaded joint.
TEST(ArchitectedMatterDemo, TheStaticSolutionAndTheMostLoadedJoint)
{
    Fixture f("k-architected-panel.resonant", "matter");
    auto r = f.s.matter.analyze(f.local(), "ap-graded", "st-panel", "layered-solid", kStatic);
    ASSERT_TRUE(r) << r.error().message;
    const json& m = r.value()["metrics"];
    EXPECT_GT(m["maxDisplacement"].get<double>(), 1e-4);
    EXPECT_LT(m["maxDisplacement"].get<double>(), 2e-4);
    EXPECT_GT(m["maxVonMises"].get<double>(), 1e6);
    EXPECT_LT(m["maxVonMises"].get<double>(), 1e8);
    std::string most;
    double worst = -1.0;
    for (const json& i : r.value()["result"]["interfaces"])
        if (i.contains("maxFailureIndex") && i["maxFailureIndex"].get<double>() > worst) {
            worst = i["maxFailureIndex"].get<double>();
            most = i.value("interface", std::string());
        }
    EXPECT_EQ(most, "i-lower-core");
    EXPECT_NEAR(worst, m["maxFailureIndex"].get<double>(), 1e-12);
    EXPECT_GT(worst, 0.25);
    EXPECT_LT(worst, 0.3);
}

// Scene 5: four cells of AP-1 across the core is marginal for an effective material; ten of the finer
// lattice satisfy the criterion.
TEST(ArchitectedMatterDemo, TheCellsAcrossTheCoreDecideTheScaleSeparation)
{
    Fixture f("k-architected-panel.resonant", "matter");
    auto graded = f.s.matter.evaluate(f.local(), "ap-graded", "scale-separation", {{"feature", "core-lattice"}});
    ASSERT_TRUE(graded) << graded.error().message;
    EXPECT_EQ(criterion(graded.value(), "component")["status"], "marginal");
    EXPECT_NEAR(criterion(graded.value(), "component")["value"].get<double>(), 4.0, 1e-9);
    auto fine = f.s.matter.evaluate(f.local(), "ap-fine", "scale-separation", {{"feature", "core-lattice"}});
    ASSERT_TRUE(fine) << fine.error().message;
    EXPECT_EQ(criterion(fine.value(), "component")["status"], "satisfied");
    EXPECT_NEAR(criterion(fine.value(), "component")["value"].get<double>(), 10.0, 1e-9);
}

// Scene 9: the full report answers for the lattice: AP-1's thinnest strut (422 um) is above the
// printer's 400 um, the finer lattice's (169 um) is below it.
TEST(ArchitectedMatterDemo, TheManufacturabilityReportJudgesTheLattice)
{
    Fixture f("k-architected-panel.resonant", "matter");
    auto graded = f.s.matter.evaluate(f.local(), "ap-graded", "manufacturability", json::object());
    ASSERT_TRUE(graded) << graded.error().message;
    EXPECT_EQ(graded.value()["status"], "feasible");
    EXPECT_EQ(finding(graded.value(), "feature-size")["status"], "satisfied");
    auto fine = f.s.matter.evaluate(f.local(), "ap-fine", "manufacturability", json::object());
    ASSERT_TRUE(fine) << fine.error().message;
    EXPECT_EQ(fine.value()["status"], "infeasible");
    const json size = finding(fine.value(), "feature-size");
    EXPECT_EQ(size["status"], "violated");
    EXPECT_NEAR(size["values"]["size"].get<double>(), 1.69e-4, 1e-9);
    EXPECT_NEAR(size["values"]["limit"].get<double>(), 4e-4, 1e-12);
}

// Scene 3: one cell, resolved. Its nominal strut spans at least the four voxels the model requires, and
// the solid fills the mid-plane's fraction of it.
TEST(ArchitectedMatterDemo, TheUnitCellIsResolvedAndHoldsTheMidPlanesFraction)
{
    Fixture f("k-architected-panel.resonant", "matter");
    auto r = f.s.matter.evaluate(f.local(), "ap-graded", "microstructure", {{"feature", "core-lattice"}, {"voxels", 24}});
    ASSERT_TRUE(r) << r.error().message;
    const json report = r.value();
    EXPECT_GE(report["nominalFeature"]["voxelsAcross"].get<double>(), 4.0);
    EXPECT_TRUE(report["nominalFeature"]["resolved"].get<bool>());
    double solid = 0.0;
    for (const json& phase : report["resolution"]["phases"])
        if (phase["phase"] == "mat-fam-al6061")
            solid = phase["fraction"].get<double>();
    EXPECT_NEAR(solid, 0.06, 0.01) << "the cell's nominal strut is the mid-plane's";
    EXPECT_FALSE(report["resolution"]["interfaces"].empty()) << "the strut surface, between the solid and the void";
}

// Scene 5: resolved blocks of one and two cells conduct between their uniform-flux and uniform-gradient
// values, the homogenized (periodic) value lies between, and the spread narrows as cells are added.
TEST(ArchitectedMatterDemo, ResolvedBlocksOfCellsBracketTheHomogenizedValue)
{
    Fixture f("k-architected-panel.resonant", "matter");
    auto r = f.s.matter.evaluate(f.local(), "ap-graded", "finite-cells",
                                 {{"feature", "core-lattice"}, {"voxels", 24}, {"counts", json::array({1, 2})}, {"voidConductivity", 0.026}});
    ASSERT_TRUE(r) << r.error().message;
    const json report = r.value();
    const double periodic = report["periodic"].get<double>();
    // An open cubic lattice conducts about a third of its solid fraction times the alloy's conductivity.
    EXPECT_GT(periodic, 2.0);
    EXPECT_LT(periodic, 6.0);
    ASSERT_EQ(report["finite"].size(), 2u);
    for (const json& row : report["finite"]) {
        EXPECT_LT(row["uniformFlux"].get<double>(), periodic) << row.dump();
        EXPECT_GT(row["uniformGradient"].get<double>(), periodic) << row.dump();
    }
    EXPECT_LT(report["finite"][1]["relativeGap"].get<double>(), report["finite"][0]["relativeGap"].get<double>());
}

// Scene 8: the grading exponent of the core is a design variable of the optimization (the architecture's
// own field over a region), a core kept dense over more of its thickness is heavier and stiffer, and the
// example's problem gives a set of designs that trade mass for stiffness, every one of them printable.
TEST(ArchitectedMatterDemo, TheOptimizationTradesMassForStiffnessOverTheSkinsAndTheGrading)
{
    Fixture f("k-architected-panel.resonant", "matter");
    const resonant::optimization::OptimizationWorkspace w = resonant::optimization::workspaceOf(f.host.project());
    ASSERT_EQ(w.problems.size(), 1u);
    resonant::optimization::OptimizationProblem problem = w.problems.front();
    auto bound = resonant::coupling::bindMatterAdapter(resonant::optimization::designSnapshot(f.host.project()), problem.adapterConfig);
    ASSERT_TRUE(bound.ok()) << bound.message();
    auto ev = bound.value();
    const std::string grading = "matter/field/fld-core-solid/exponent";
    ASSERT_NE(ev->capabilities().variable(grading), nullptr);
    const auto linear = ev->evaluate({{grading, 1.0}}, "matter.analyses");
    const auto steep = ev->evaluate({{grading, 3.0}}, "matter.analyses");
    ASSERT_TRUE(linear.ok() && steep.ok()) << linear.message << steep.message;
    EXPECT_GT(steep.quantities.at("laminate.massPerArea"), linear.quantities.at("laminate.massPerArea"));
    EXPECT_GT(steep.quantities.at("laminate.bendingStiffness"), linear.quantities.at("laminate.bendingStiffness"));
    EXPECT_FALSE(ev->evaluate({{grading, -1.0}}, "matter.analyses").ok());
    ASSERT_TRUE(problem.validateAgainst(ev->capabilities()).ok()) << problem.validateAgainst(ev->capabilities()).message();
    auto run = resonant::optimization::runOptimization(problem, ev);
    ASSERT_TRUE(run.ok()) << run.message();
    const auto& result = run.value();
    ASSERT_GE(result.pareto.size(), 3u) << "the two objectives are not collapsed into one score";
    std::vector<std::pair<double, double>> front;
    for (size_t i : result.pareto) {
        const auto& q = result.candidates[i].evaluation.quantities;
        front.emplace_back(q.at("laminate.massPerArea"), q.at("laminate.bendingStiffness"));
        EXPECT_DOUBLE_EQ(q.at("manufacturing.violations"), 0.0);
    }
    std::sort(front.begin(), front.end());
    for (size_t i = 1; i < front.size(); ++i)
        EXPECT_GE(front[i].second, front[i - 1].second) << "on the front, more stiffness costs mass";
}

// Scene 9: the witness coupon (one brazed joint) and its two synthetic runs. With the recorded contact
// resistance the model does not explain the calibration run; calibration identifies the resistance the
// runs were generated with; the independent run validates it; applying it derives a calibrated revision
// of AP-1 and leaves AP-1 as it was.
TEST(ArchitectedMatterDemo, TheWitnessCouponCalibratesTheLowerJointAndAnIndependentRunValidatesIt)
{
    Fixture f("k-architected-panel.resonant", "matter");
    const std::string joint = "interface.i-lower-core.thermal-contact-resistance.resistance";
    const json coupon{{"architecture", "ap-graded"}, {"stack", "st-coupon"}, {"analysis", "thermal"}, {"metric", "temperatureDrop"}, {"axisOption", "heatFlux"}};
    const std::string run1 = Fixture::datasetOf(f.import("data/k-joint-run1.csv", "st-joint", "calibration"), "temperature");
    const std::string run2 = Fixture::datasetOf(f.import("data/k-joint-run2.csv", "st-joint", "validation"), "temperature");
    auto before = f.s.laboratory.compare(f.local(), {{"id", "cmp-nominal"}, {"study", "st-joint"}, {"kind", "sweep"}, {"measured", run1},
                                                     {"predicted", {{"model", "matter.stack-metric"}, {"configuration", coupon}}}});
    ASSERT_TRUE(before) << before.error().message;
    EXPECT_NE(before.value().result["verdict"].get<std::string>().find("inconsistent"), std::string::npos) << before.value().result.dump().substr(0, 600);
    const json cal = f.calibrate({{"id", "cal-joint"}, {"study", "st-joint"}, {"model", "matter.stack-metric"}, {"configuration", coupon},
                                  {"parameters", {{{"id", joint}}}}, {"datasets", {run1}}});
    ASSERT_EQ(cal["status"], "calibrated") << cal.dump().substr(0, 800);
    const json* r = parameter(cal, joint);
    ASSERT_NE(r, nullptr);
    EXPECT_NEAR((*r)["estimate"].get<double>(), 1.7e-4, 0.1e-4) << "the resistance the synthetic runs were generated with";
    EXPECT_EQ((*r)["identifiability"], "identified");
    auto val = f.s.laboratory.validate(f.local(), "cal-joint", {run2}, "val-joint");
    ASSERT_TRUE(val) << val.error().message;
    EXPECT_EQ(val.value().result["status"], "validated within uncertainty") << val.value().result.dump().substr(0, 600);
    // The architecture workspace counts that record as a passed validation (it read only "validated" before).
    auto ws = f.s.matter.evaluate(f.local(), "ap-graded", "workspace", json::object());
    ASSERT_TRUE(ws) << ws.error().message;
    std::string validation;
    for (const json& item : ws.value()["items"])
        if (item.value("id", std::string()) == "validation")
            validation = item.value("status", std::string());
    EXPECT_EQ(validation, "done") << ws.value()["items"].dump().substr(0, 600);
    auto applied = f.s.laboratory.applyCalibration(f.local(), "cal-joint", json::object());
    ASSERT_TRUE(applied) << applied.error().message;
    EXPECT_NE(applied.value().result.dump().find("matter-architecture"), std::string::npos) << applied.value().result.dump().substr(0, 600);
    auto list = f.s.matter.architectures(f.local());
    ASSERT_TRUE(list);
    EXPECT_EQ(list.value().size(), 4u) << "AP-1, its two alternatives and the calibrated revision";
    // AP-1 keeps its recorded resistance; the revision carries the calibrated one.
    const auto resistanceOf = [&](const std::string& id) {
        const resonant::matter::Architecture* a = nullptr;
        auto ws = resonant::matter::workspaceOf(f.host.project());
        double value = 0.0;
        if (ws && (a = ws.value().find(id)))
            for (const auto& in : a->interfaces)
                if (in.id == "i-lower-core")
                    for (const auto& m : in.models)
                        if (m.kind == "thermal-contact-resistance")
                            value = m.parameters.at("resistance").value;
        return value;
    };
    EXPECT_DOUBLE_EQ(resistanceOf("ap-graded"), 1e-4);
    std::string revision;
    for (const json& a : list.value())
        if (a.value("id", std::string()) != "ap-graded" && a.value("id", std::string()) != "ap-uniform" && a.value("id", std::string()) != "ap-fine")
            revision = a.value("id", std::string());
    ASSERT_FALSE(revision.empty()) << list.value().dump().substr(0, 600);
    EXPECT_NEAR(resistanceOf(revision), 1.7e-4, 0.1e-4);
}
