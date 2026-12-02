// PWS-1, the Programmable Acoustic Wave Structure (REQ-CHAT-20261128-141, RES-PGM-041..043): the
// reference design and its reproducible reconfiguration study, checked against closed forms where
// they exist.
#include "coupling/ProgrammableNetworks.h"
#include "coupling/Pws1.h"
#include "materials/Material.h"
#include "programmable/StructureDesign.h"
#include "project/Project.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using nlohmann::json;

namespace {

const json& configuration(const json& study, const std::string& id)
{
    for (const json& c : study["configurations"])
        if (c["id"] == id)
            return c;
    static const json none;
    return none;
}

}  // namespace

TEST(Pws1, TheReferenceDesignIsAValidStructureInItsThreeConfigurations)
{
    const programmable::Structure s = coupling::pws1Structure();
    ASSERT_TRUE(programmable::validateDesign(s).valid()) << programmable::validateDesign(s).summary() << " " << s.description;
    ASSERT_EQ(s.configurations.size(), 3u);
    EXPECT_TRUE(programmable::staleConfigurations(s).empty());
    EXPECT_EQ(s.currentConfiguration, "direct");
    // The frame on its mounts carries the channels and a gate: the lumped network along the
    // through gate's axis leaves the apertures and resonators out (massless, joined to nothing).
    auto net = coupling::lumpedNetwork(s, s.current, Vec3::UnitY());
    ASSERT_TRUE(net.ok()) << net.message();
    EXPECT_EQ(net.value().coordinates.size(), 2u);  // the frame with what is bolted to it; the through gate's plate
    auto project = coupling::pws1Project();
    EXPECT_GT(project->scene.objectCount(), 10u);
}

TEST(Pws1, TheStudyComputesWhatEachConfigurationDoesAndWhetherItCanBeReached)
{
    auto project = coupling::pws1Project();
    const programmable::Structure s = coupling::pws1Structure();
    auto study = coupling::pws1Study(s, project->materials);
    ASSERT_TRUE(study.ok()) << study.message();
    const json& r = study.value();
    const json& a = configuration(r, "direct");
    const json& b = configuration(r, "attenuate");
    const json& c = configuration(r, "redirect");
    // A sends the sound through, C to the side: the routing is the network's own result.
    EXPECT_GT(a["wave"]["bandTransmission"]["through"].get<double>(), 0.5);
    EXPECT_LT(a["wave"]["bandTransmission"]["side"].get<double>(), 1e-12);
    EXPECT_GT(c["wave"]["bandTransmission"]["side"].get<double>(), 0.5);
    EXPECT_LT(c["wave"]["bandTransmission"]["through"].get<double>(), 1e-12);
    // B: at the resonators' resonance the through transmission falls below a tenth of A's.
    EXPECT_LT(b["wave"]["transmissionAtResonance"]["through"].get<double>(), 0.1 * a["wave"]["transmissionAtResonance"]["through"].get<double>());
    EXPECT_FALSE(b["cellStopBands"]["gaps"].empty());
    for (const json* x : {&a, &b, &c}) {
        EXPECT_LT((*x)["wave"]["largestResidual"].get<double>(), 1e-10);
        EXPECT_EQ((*x)["energy"]["firstLaw"], "verified");
    }
    // The closed gate's plate: a simply supported steel strip, 40 mm by 2 mm, under the peak
    // pressure difference across it. Deflection 5 F L^3 / (384 E I) with F = dp W^2; first bending
    // frequency (pi / 2 L^2) sqrt(E I / (rho A)).
    const json& plate = a["structure"]["closedGatePlates"][0];
    ASSERT_EQ(plate["gate"], "side-gate");
    const double L = 0.04, t = 0.002, E = 200e9, rho = 7850, I = L * t * t * t / 12, A = L * t;
    const double F = plate["peakPressureDifference"].get<double>() * L * L;
    EXPECT_GT(F, 0.0);
    EXPECT_NEAR(plate["deflection"].get<double>(), 5 * F * L * L * L / (384 * E * I), 0.02 * 5 * F * L * L * L / (384 * E * I));
    const double f1 = std::numbers::pi / (2 * L * L) * std::sqrt(E * I / (rho * A));
    EXPECT_NEAR(plate["firstBendingHz"].get<double>(), f1, 0.01 * f1);
    // Every configuration is reachable from the one before it under the modelled constraints.
    EXPECT_TRUE(r["reachable"].get<bool>());
    ASSERT_EQ(r["transitions"].size(), 3u);
    for (const json& tr : r["transitions"]) {
        EXPECT_TRUE(tr["feasible"].get<bool>()) << tr.dump();
        EXPECT_GT(tr["duration"].get<double>(), 0.0);
        EXPECT_GE(tr["energy"].get<double>(), tr["switchingEnergy"].get<double>());
    }
    // Moving the gates rings the mounted frame; switching only the covers does not move anything.
    EXPECT_TRUE(r["transitions"][1]["mount"]["computed"].get<bool>());
    EXPECT_GT(r["transitions"][1]["mount"]["peakDisplacement"].get<double>(), 0.0);
    EXPECT_NEAR(r["transitions"][0]["actuatorWork"].get<double>(), 0.0, 1e-12);
    // Reproducible: the same inputs give the same study, and its manifest names them.
    auto again = coupling::pws1Study(s, project->materials);
    ASSERT_TRUE(again.ok());
    EXPECT_EQ(again.value(), r);
    EXPECT_EQ(r["manifest"]["designKey"].get<std::string>().size(), 16u);
}
