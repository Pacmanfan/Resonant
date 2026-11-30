// Interfaces as physical objects in a stack (REQ-CHAT-20261128-099, RES-FAM-042): the
// through-thickness response of the thermal-barrier example with its interfaces made
// compliant, lossy, frictional or cohesive - against the same stack perfectly bonded and
// against hand calculations from the interface parameters alone.
#include "MatterFixture.h"

#include "coupling/MatterAnalyses.h"
#include "matter/SolverCapability.h"

#include <gtest/gtest.h>

#include <cmath>
#include <complex>

using namespace matter_test;
using namespace resonant::matter;

namespace {

SourcedValue sourced(double v, const std::string& unit, std::optional<double> uncertainty = std::nullopt)
{
    SourcedValue s;
    s.value = v;
    s.unit = unit;
    s.provenance = "illustrative";
    s.source = "illustrative";
    s.uncertainty = uncertainty;
    return s;
}

struct Barrier {
    std::unique_ptr<Project> project = example("c-thermal-barrier.resonant");
    Architecture a = architecture(*project, "arch-tbc");

    Interface& wallBond() { return *a.interfaceById("i-wall-bond"); }
    Interface& bondTop() { return *a.interfaceById("i-bond-top"); }
    Result<json> run(const json& options) const { return coupling::analyzeStack(a, "st-wall", "interface-response", options, project->materials); }
};

}  // namespace

TEST(MatterInterfaceResponse, ACompliantInterfaceSoftensTheStackAndIsSaidNotToBeAPerfectBond)
{
    Barrier b;
    ASSERT_TRUE(b.project);
    // As the example has it: one perfect interface, one cohesive (bonded below its strength).
    auto bonded = b.run({{"normalStress", 1e6}});
    ASSERT_TRUE(bonded) << bonded.message();
    const double perfect = bonded.value()["metrics"]["normalStiffnessPerfect"].get<double>();
    EXPECT_NEAR(bonded.value()["metrics"]["normalStiffness"].get<double>(), perfect, 1e-9 * perfect);
    EXPECT_NEAR(bonded.value()["metrics"]["normalStiffnessRatio"].get<double>(), 1.0, 1e-9);

    // The wall-to-bond-coat interface as a spring layer of 2e13 N/m^3 (+- 2e12).
    InterfaceModel spring;
    spring.kind = "finite-stiffness";
    spring.parameters["normalStiffness"] = sourced(2e13, "N/m^3", 2e12);
    spring.parameters["shearStiffness"] = sourced(8e12, "N/m^3");
    b.wallBond().models = {spring};
    auto soft = b.run({{"normalStress", 1e6}, {"shearStress", 2e5}});
    ASSERT_TRUE(soft) << soft.message();
    const json m = soft.value()["metrics"];
    // In series with the layers: 1 / K = 1 / K_perfect + 1 / k_n, whatever the layers are.
    const double expected = 1.0 / (1.0 / perfect + 1.0 / 2e13);
    EXPECT_NEAR(m["normalStiffness"].get<double>(), expected, 1e-9 * expected);
    EXPECT_LT(m["normalStiffnessRatio"].get<double>(), 1.0);
    EXPECT_NEAR(m["maxNormalJump"].get<double>(), 1e6 / 2e13, 1e-18);
    const double shearPerfect = m["shearStiffnessPerfect"].get<double>();
    EXPECT_NEAR(m["shearStiffness"].get<double>(), 1.0 / (1.0 / shearPerfect + 1.0 / 8e12), 1e-9 * shearPerfect);
    // It is said, in words, and the parameters keep their provenance and uncertainty.
    bool said = false;
    for (const json& w : soft.value()["warnings"])
        said = said || w.get<std::string>().find("not perfect bonds") != std::string::npos;
    EXPECT_TRUE(said);
    bool kept = false;
    for (const json& p : soft.value()["result"]["parameters"])
        if (p["key"] == "normalStiffness") {
            kept = true;
            EXPECT_EQ(p["provenance"], "illustrative");
            EXPECT_NEAR(p["uncertainty"].get<double>(), 2e12, 1.0);
        }
    EXPECT_TRUE(kept);
    // The stiffness's uncertainty from the interface's: dK = K^2 dk / k^2.
    EXPECT_NEAR(soft.value()["result"]["normalStiffnessUncertainty"].get<double>(), expected * expected * 2e12 / (2e13 * 2e13), 1e-6 * expected);
    // The interface's share of the stored energy: (sigma^2 / 2 k_n + tau^2 / 2 k_s) of the total.
    const json row = soft.value()["result"]["interfaces"][0];
    EXPECT_EQ(row["interface"], "i-wall-bond");
    EXPECT_NEAR(row["storedEnergy"].get<double>(), 0.5 * 1e12 / 2e13 + 0.5 * 4e10 / 8e12, 1e-12);
    EXPECT_NEAR(row["energyShare"].get<double>(), row["storedEnergy"].get<double>() / m["storedEnergy"].get<double>(), 1e-12);
}

TEST(MatterInterfaceResponse, InterfacialDampingCohesiveInitiationAndContact)
{
    Barrier b;
    ASSERT_TRUE(b.project);
    const double perfect = b.run({{"normalStress", 1e6}}).value()["metrics"]["normalStiffnessPerfect"].get<double>();
    const double layerLoss = b.run({{"normalStress", 1e6}}).value()["metrics"]["lossFactor"].get<double>();

    // A lossy bond: k (1 + i eta) in series with the layers.
    InterfaceModel spring, damping;
    spring.kind = "finite-stiffness";
    spring.parameters["normalStiffness"] = sourced(2e13, "N/m^3");
    spring.parameters["shearStiffness"] = sourced(8e12, "N/m^3");
    damping.kind = "interfacial-damping";
    damping.parameters["lossFactor"] = sourced(0.25, "1");
    b.wallBond().models = {spring, damping};
    auto lossy = b.run({{"normalStress", 1e6}});
    ASSERT_TRUE(lossy) << lossy.message();
    if (layerLoss == 0.0) {
        // Lossless layers: the complex series stiffness by hand.
        const std::complex<double> k = 1.0 / (1.0 / perfect + 1.0 / (2e13 * std::complex<double>(1.0, 0.25)));
        EXPECT_NEAR(lossy.value()["metrics"]["lossFactor"].get<double>(), k.imag() / k.real(), 1e-12);
    }
    EXPECT_GT(lossy.value()["metrics"]["lossFactor"].get<double>(), layerLoss);
    EXPECT_NEAR(lossy.value()["result"]["interfaces"][0]["dissipatedPerCycle"].get<double>(), 3.14159265358979 * 0.25 * 1e12 / 2e13, 1e-9);
    // Damping without a stiffness to be the loss of: refused.
    b.wallBond().models = {InterfaceModel{"perfect", {}}, damping};
    auto alone = b.run({{"normalStress", 1e6}});
    ASSERT_FALSE(alone);
    EXPECT_NE(alone.message().find("finite-stiffness"), std::string::npos);
    // An analysis that does not represent the damping says so.
    b.wallBond().models = {spring, damping};
    const SolverCapability* thermal = coupling::findMatterCapability("thermal");
    ASSERT_NE(thermal, nullptr);
    const SolverCapability* modes = coupling::findMatterCapability("modes");
    ASSERT_NE(modes, nullptr);
    bool said = false;
    const Compatibility modal = checkStack(b.a, *b.a.stack("st-wall"), *modes, b.project->materials);  // bound first: its issues are read below
    for (const auto& i : modal.issues)
        said = said || i.code == "interface-model-not-used" || (i.code == "interface-not-supported" && i.message.find("finite-stiffness") != std::string::npos);
    EXPECT_TRUE(said);

    // The cohesive interface of the example (strength 30 MPa): the initiation index under 15 MPa
    // of tension is (15 / 30)^2; nothing evolves, and that is among the assumptions.
    Barrier c;
    auto pulled = c.run({{"normalStress", 15e6}});
    ASSERT_TRUE(pulled) << pulled.message();
    EXPECT_NEAR(pulled.value()["metrics"]["maxFailureIndex"].get<double>(), 0.25, 1e-12);
    bool stated = false;
    for (const json& s : pulled.value()["assumptions"])
        stated = stated || s.get<std::string>().find("initiation index") != std::string::npos;
    EXPECT_TRUE(stated);

    // A frictional contact carries no tension, and shear only up to mu p.
    InterfaceModel contact;
    contact.kind = "frictional-contact";
    contact.parameters["frictionCoefficient"] = sourced(0.4, "1");
    c.wallBond().models = {contact};
    auto open = c.run({{"normalStress", 1e5}});
    ASSERT_TRUE(open) << open.message();
    EXPECT_FALSE(open.value()["result"]["carriesNormal"].get<bool>());
    EXPECT_EQ(open.value()["result"]["interfaces"][0]["state"], "open");
    auto stick = c.run({{"normalStress", -1e6}, {"shearStress", 3e5}});
    ASSERT_TRUE(stick);
    EXPECT_EQ(stick.value()["result"]["interfaces"][0]["state"], "sticking");
    auto slip = c.run({{"normalStress", -1e6}, {"shearStress", 5e5}});
    ASSERT_TRUE(slip);
    EXPECT_EQ(slip.value()["result"]["interfaces"][0]["state"], "slipping");
    EXPECT_EQ(slip.value()["metrics"]["shearStiffness"].get<double>(), 0.0);

    // No interface record between two layers: nothing is assumed, the analysis is refused.
    Barrier d;
    std::erase_if(d.a.interfaces, [](const Interface& i) { return i.id == "i-wall-bond"; });
    EXPECT_FALSE(d.run({{"normalStress", 1e6}}));
}
