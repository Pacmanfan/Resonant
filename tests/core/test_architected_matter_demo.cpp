// Demonstration K, Architected Matter (REQ-CHAT-20261128-050): the numbers its scenes state, computed
// on the example project it opens (examples/matter/k-architected-panel.resonant) through the services
// the demonstration calls. AP-1 is a sandwich panel: two brazed aluminium skins on a printed cubic
// lattice core graded through its thickness, with a PZT sensing skin bonded on top, and two
// alternatives of it (a uniform core of the same mass, a finer lattice).
#include "LaboratoryFixture.h"

#include <gtest/gtest.h>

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
