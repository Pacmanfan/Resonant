// The energy ledger in space and the junctions of an accounting result (REQ-CHAT-20261128-052, RES-ACC-017,
// Demonstration M): the microwave-heated food layer's energy density, converted power, temperature, Poynting
// vector, conducted heat flux and energy velocity on the plane through the slab, every junction space resolves
// closed within its tolerance, the energy velocity in the vacuum behind the slab the speed of light (an
// independent reference), the tracers' loop; the junctions of the accounting result; refusals.
#include "coupling/AccountingStudies.h"
#include "coupling/EnergyLedgerScene.h"
#include "project/ProjectSerializer.h"
#include "visualization/FieldSampling.h"

#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>

using namespace resonant;
using nlohmann::json;

namespace {

std::unique_ptr<Project> example(const char* file)
{
    auto loaded = loadProjectFile(std::filesystem::path(RESONANT_SOURCE_DIR) / "examples" / file);
    EXPECT_TRUE(loaded) << loaded.message();
    return loaded ? std::move(loaded.value().project) : nullptr;
}

const visualization::FieldDataset* field(const coupling::EnergyScene& s, const std::string& id)
{
    for (const auto& f : s.fields)
        if (f.id == id)
            return &f;
    return nullptr;
}

}  // namespace

TEST(EnergyLedgerScene, TheMicrowaveLayerInSpaceClosesAtEveryJunction)
{
    auto p = example("accounting/e-microwave-absorption.resonant");
    ASSERT_TRUE(p);
    auto scene = coupling::energyScene(*p, "sys-microwave-food");
    ASSERT_TRUE(scene) << scene.message();
    const coupling::EnergyScene& s = scene.value();
    for (const char* id : {"energy/em-density", "energy/converted-density", "energy/temperature", "energy/poynting", "energy/heat-flux", "energy/velocity"}) {
        const auto* f = field(s, id);
        ASSERT_NE(f, nullptr) << id;
        EXPECT_TRUE(f->validate()) << id;
    }
    // The powers: 10 kW/m^2 on 0.02 m^2; the accounting study's split.
    EXPECT_DOUBLE_EQ(s.powers["incident"].get<double>(), 200.0);
    EXPECT_NEAR(s.powers["reflected"].get<double>(), 140.27747720878375, 1e-6);
    EXPECT_NEAR(s.powers["transmitted"].get<double>(), 11.828606298865273, 1e-6);
    EXPECT_NEAR(s.powers["converted"].get<double>(), 47.89391649235099, 1e-6);
    EXPECT_NEAR(s.powers["convected"].get<double>(), 47.89391649235099, 1e-6);
    // Every junction closed within its tolerance.
    ASSERT_GE(s.checks.size(), 4u);
    for (const json& c : s.checks)
        EXPECT_EQ(c["status"], "within") << c.dump();
    EXPECT_TRUE(s.closed());
    // Behind the slab the wave only travels: w = S / c, the energy moves at the speed of light (independent reference).
    const auto* w = field(s, "energy/em-density");
    const auto* v = field(s, "energy/velocity");
    const auto* S = field(s, "energy/poynting");
    const std::size_t last = w->tupleCount() - 1;  // the far corner, in the vacuum behind
    EXPECT_NEAR(v->real(0, last, 2), 299792458.0, 299792458.0 * 1e-9);
    EXPECT_NEAR(S->real(0, S->tupleCount() - 1, 2), 11.828606298865273 / 0.02, 1e-6);  // the arrows' own grid, its last row behind
    // The arrows are scaled so that the largest is shorter than its row's spacing.
    EXPECT_GT(s.glyphScales.at("energy/poynting"), 0.0);
    EXPECT_GT(s.glyphScales.at("energy/heat-flux"), 0.0);
    // In front of the slab the incident and reflected waves stand, yet their total energy density is uniform (the electric
    // and magnetic energies exchange), and the energy moves at c (1 - R) / (1 + R): two closed forms.
    const double R = 140.27747720878375 / 200.0;
    EXPECT_LT(s.features["standingWaveContrast"].get<double>(), 1e-9);
    EXPECT_NEAR(s.features["meanEnergyVelocity"]["before"].get<double>(), 299792458.0 * (1 - R) / (1 + R), 1e-3);
    EXPECT_NEAR(s.features["meanEnergyDensity"]["before"].get<double>(), 10000.0 * (1 + R) / 299792458.0, 1e-15);
    // Nowhere faster than light; in front of the slab the net flux is what enters.
    for (std::size_t t = 0; t < v->tupleCount(); ++t)
        EXPECT_LE(v->real(0, t, 2), 299792458.0 * (1 + 1e-9));
    EXPECT_NEAR(S->real(0, 0, 2), (200.0 - 140.27747720878375) / 0.02, 1e-6);
    // The heat leaves the hot middle towards both faces.
    const auto* q = field(s, "energy/heat-flux");
    double down = 0.0, up = 0.0;
    for (std::size_t t = 0; t < q->tupleCount(); ++t)
        if (q->valid(t)) {
            down = std::min(down, q->real(0, t, 2));
            up = std::max(up, q->real(0, t, 2));
        }
    EXPECT_LT(down, 0.0);
    EXPECT_GT(up, 0.0);
    // The tracers loop once in the slowest crossing, which is slower than light over the same distance.
    EXPECT_EQ(s.tracers.frames.size(), 120u);
    EXPECT_TRUE(s.tracers.validate());
    const double height = s.placement["exitFace"].get<double>() - s.placement["origin"][2].get<double>();
    EXPECT_GT(s.loopSeconds, height / 299792458.0);
    EXPECT_LT(s.loopSeconds, 1e-6);
}

TEST(EnergyLedgerScene, TheJunctionsOfAnAccountingResultAreReadFromItsLedger)
{
    auto p = example("accounting/e-microwave-absorption.resonant");
    ASSERT_TRUE(p);
    auto r = coupling::runAccountingStudy(p->extensions["accounting"]["studies"][0], *p, nullptr);
    ASSERT_TRUE(r) << r.message();
    json junctions = coupling::accountingJunctions(r.value());
    int transfers = 0, participants = 0;
    for (const json& j : junctions) {
        EXPECT_EQ(j["status"], "within") << j.dump();
        transfers += j["kind"] == "transfer";
        participants += j["kind"] == "participant";
    }
    EXPECT_EQ(transfers, 1);
    EXPECT_EQ(participants, 2);
    // A transfer whose destination received one percent more than its source gave is reported.
    json doctored = r.value();
    for (json& x : doctored["ledger"]["exchanges"])
        if (x.value("id", std::string()) == "transfer:absorb") {
            x["sourceAmount"] = x["amount"].get<double>();
            x["amount"] = 1.01 * x["amount"].get<double>();
        }
    bool exceeded = false;
    for (const json& j : coupling::accountingJunctions(doctored))
        exceeded = exceeded || (j["kind"] == "transfer" && j["status"] == "exceeded");
    EXPECT_TRUE(exceeded);
}

TEST(EnergyLedgerScene, ASystemWithoutAPlaneWaveOrAnUnknownOneIsRefused)
{
    auto p = example("accounting/e-microwave-absorption.resonant");
    ASSERT_TRUE(p);
    EXPECT_FALSE(coupling::energyScene(*p, "no-such-system"));
    auto lab = example("laboratory/c-thermal-slab.resonant");
    ASSERT_TRUE(lab);
    auto r = coupling::energyScene(*lab, "sys-lab-slab");
    ASSERT_FALSE(r);
    EXPECT_NE(r.message().find("plane-wave"), std::string::npos) << r.message();
}
