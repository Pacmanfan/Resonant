// The analysis `acoustic.structure-transmission` (RES-META-025): reflected, transmitted and remaining power
// of a finite structure through the analysis catalogue, with the energy of the pulse, its ledger and the
// accounting framework's balance; the full-wave model against the layered model on the same structure.
#include "accounting/Conservation.h"
#include "coupling/AccountingAdapters.h"
#include "coupling/EngineeredStructureAnalyses.h"
#include "functional/FunctionalStudy.h"
#include "project/Project.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::functional;
using namespace resonant::metastructure;
using nlohmann::json;

namespace {

double metric(const json& d, const std::string& key)
{
    for (const json& m : d["metrics"])
        if (m["key"] == key)
            return m["value"].get<double>();
    ADD_FAILURE() << "no metric " << key;
    return 0.0;
}

FunctionalStructure stackStructure(json extra = json::object())
{
    // Five cells of 30 mm air and 10 mm rubber (library values: 1100 kg/m^3, 1500 m/s is not used here:
    // acrylic is stiffer; water and air give a clean contrast): 30 mm of air and 10 mm of water.
    Assembly a;
    a.cell = layeredCell(0.03, 0.01, "mat-air", "mat-water");
    a.counts = {3, 1, 1};
    FunctionalStructure s;
    s.id = "fs-stack";
    s.name = "Layered stack";
    s.domains = {"acoustic"};
    s.frequencyLow = 500.0;
    s.frequencyHigh = 4000.0;
    s.analysis.kind = coupling::kStructureTransmissionAnalysis;
    s.analysis.settings = extra;
    s.analysis.settings["structure"] = a.toJson();
    return s;
}

}  // namespace

TEST(StructureTransmissionAnalysis, IsInTheCatalogueAndTheTwoModelsAgree)
{
    const AnalysisKind* kind = AnalysisRegistry::instance().find(coupling::kStructureTransmissionAnalysis);
    ASSERT_NE(kind, nullptr);
    ASSERT_EQ(kind->models.size(), 2u);
    EXPECT_EQ(kind->models[0].fidelity, "full-wave");
    EXPECT_EQ(kind->models[1].fidelity, "analytical");
    const auto project = Project::createNew("stack");
    // Thin water layers in air are nearly rigid walls: a mass-law barrier with narrow pass resonances.
    const FunctionalStructure s = stackStructure({{"frequenciesHz", {600.0, 1200.0, 2400.0, 3600.0}}, {"maxFrequencyHz", 4000.0}, {"cellSize", 0.0025}});
    auto fullWave = analyzeDocument(s, *project, AnalysisRegistry::instance(), coupling::kFullWaveTransmissionModel, nullptr);
    ASSERT_TRUE(fullWave) << fullWave.message();
    auto layered = analyzeDocument(s, *project, AnalysisRegistry::instance(), coupling::kLayeredTransmissionModel, nullptr);
    ASSERT_TRUE(layered) << layered.message();
    const json& a = fullWave.value();
    const json& b = layered.value();
    EXPECT_EQ(a["details"]["fidelity"], "transient spatial model");
    EXPECT_EQ(b["details"]["fidelity"], "analytical unit-cell model");
    ASSERT_EQ(a["curves"].size(), 3u);
    for (size_t n = 0; n < 4; ++n) {
        EXPECT_NEAR(a["curves"][0]["y"][n].get<double>(), b["curves"][0]["y"][n].get<double>(), 0.02) << n;
        EXPECT_NEAR(a["curves"][1]["y"][n].get<double>(), b["curves"][1]["y"][n].get<double>(), 0.02) << n;
    }
    EXPECT_NEAR(metric(a, "transmission.mean"), metric(b, "transmission.mean"), 0.02);
    EXPECT_GT(metric(a, "reflection.mean"), 0.9);  // three water walls in air reflect almost everything
    EXPECT_EQ(metric(a, "structure.cells"), 3.0);

    // The energy of the pulse and its ledger: verified by the accounting framework's own balance.
    EXPECT_GT(metric(a, "energy.incident"), 0.0);
    EXPECT_LT(std::abs(metric(a, "energy.residualFraction")), 1e-9);
    EXPECT_NEAR(metric(a, "energy.reflectedFraction") + metric(a, "energy.transmittedFraction") + metric(a, "energy.storedFraction"), 1.0, 1e-6);
    EXPECT_EQ(metric(a, "energy.absorbedFraction"), 0.0);
    EXPECT_EQ(metric(a, "energy.balanceVerified"), 1.0);
    const json& ledger = a["details"]["ledger"];
    ASSERT_TRUE(ledger.is_object());
    EXPECT_EQ(ledger["per"], "m");
    auto parsed = accounting::Ledger::fromJson(ledger);
    ASSERT_TRUE(parsed) << parsed.message();
    EXPECT_TRUE(parsed.value().validate().ok());
    EXPECT_NE(parsed.value().entity("wave.reflected"), nullptr);
    accounting::AccountingSystem system;
    system.id = "field";
    system.members = {"field"};
    const accounting::Check check = accounting::balance(parsed.value(), system, accounting::Family::Energy, accounting::Tolerances{});
    EXPECT_EQ(check.status, accounting::CheckStatus::Verified);
    EXPECT_EQ(a["details"]["balance"]["status"], "verified");
    // The layered model has no pulse: no energy table, and it says nothing about one.
    EXPECT_TRUE(b["details"]["energy"].is_null());
    EXPECT_TRUE(b["details"]["ledger"].is_null());
}

TEST(StructureTransmissionAnalysis, SettingsAreCheckedAndTheFrequencyRangeOfTheStructureIsUsed)
{
    const auto project = Project::createNew("stack");
    // No frequencies in the settings: the structure's own range, 40 points.
    FunctionalStructure s = stackStructure();
    auto d = analyzeDocument(s, *project, AnalysisRegistry::instance(), coupling::kLayeredTransmissionModel, nullptr);
    ASSERT_TRUE(d) << d.message();
    EXPECT_EQ(d.value()["curves"][0]["x"].size(), 40u);
    EXPECT_EQ(d.value()["curves"][0]["x"][0], 500.0);
    s.frequencyLow = 0.0;
    s.frequencyHigh = 0.0;
    EXPECT_FALSE(analyzeDocument(s, *project, AnalysisRegistry::instance(), coupling::kLayeredTransmissionModel, nullptr));
    s = stackStructure({{"background", "mat-unobtainium"}});
    EXPECT_FALSE(analyzeDocument(s, *project, AnalysisRegistry::instance(), coupling::kLayeredTransmissionModel, nullptr));
    // The layered model needs layers.
    Assembly rods;
    rods.cell = circularInclusionCell(Lattice::square(0.02), 0.006, "mat-air", "mat-water");
    rods.counts = {3, 1, 1};
    s = stackStructure();
    s.analysis.settings["structure"] = rods.toJson();
    auto refused = analyzeDocument(s, *project, AnalysisRegistry::instance(), coupling::kLayeredTransmissionModel, nullptr);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("one-dimensional"), std::string::npos);
    // The ledger adapter refuses an experiment without an audit.
    fdtd::PlaneWaveSpectrum empty;
    EXPECT_FALSE(coupling::fullWaveLedger(empty, "none"));
}
