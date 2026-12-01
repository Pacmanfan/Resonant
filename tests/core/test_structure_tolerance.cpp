// Sensitivity and uncertainty of engineered structures (RES-META-029): tolerances on geometry, material,
// lattice and frequency with their sources; local sensitivities against a scaling law; robust ranges over
// Latin-hypercube samples; invalid samples counted; material overrides said in the result; refusals.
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

FunctionalStructure crystal(double radius = 0.008)
{
    FunctionalStructure s;
    s.id = "fs-crystal";
    s.name = "Sonic crystal";
    s.domains = {"acoustic"};
    s.analysis.kind = coupling::kPeriodicBandsAnalysis;
    s.analysis.settings = {{"cell", circularInclusionCell(Lattice::square(0.02), radius, "mat-air", "mat-steel").toJson()},
                           {"harmonics", 4}, {"bands", 3}, {"pointsPerSegment", 6}, {"parameters", {{"region/inclusion/radius", "r"}}}};
    Parameter r;
    r.id = "r";
    r.name = "Rod radius";
    r.kind = ParameterKind::Free;
    r.value = radius;
    r.minimum = 0.002;
    r.maximum = 0.0099;
    r.unit = "m";
    s.parameters.push_back(r);
    return s;
}

const json* tolerance(const json& study, const std::string& target)
{
    for (const json& t : study["tolerances"])
        if (t["target"] == target)
            return &t;
    return nullptr;
}

}  // namespace

TEST(StructureTolerance, LocalSensitivitiesFollowTheScalingLawsAndRangesBracketTheNominal)
{
    // The crystal's bands use 81 plane waves (harmonics 4) and 16 samples: what is asserted here - the exact
    // scaling of every frequency with the air's sound speed, the signs of the sensitivities, ranges that
    // bracket the nominal value, reproducibility by seed - does not depend on the truncation or the sample
    // count. The accuracy of the bands themselves is checked against the plane-wave convergence in
    // test_acoustic_bloch.cpp.
    const auto project = Project::createNew("tolerance");
    const std::vector<coupling::StructureTolerance> tolerances{
        {"parameter:r", 1e-4, false, "uniform", "machining tolerance of the rods, +-0.1 mm"},
        {"material:mat-air/soundSpeed", 0.005, true, "normal", "air temperature within +-3 K (0.17 % per kelvin)"},
        {"structure:lattice.a", 5e-5, false, "uniform", "positioning tolerance of the rod plate"}};
    const auto study = coupling::engineeredToleranceStudy(crystal(), *project, tolerances, 16, 11, {"gap.lower", "gap.upper", "gap.centre", "gap.relativeWidth"});
    ASSERT_TRUE(study) << study.message();
    const json& d = study.value();
    EXPECT_EQ(d["invalidSamples"], 0);
    EXPECT_EQ(d["samples"], 16);
    // Every frequency of steel rods in air scales with the air's sound speed: 0.5 % more speed is 0.5 % more
    // gap centre, and the relative width does not move.
    const json* air = tolerance(d, "material:mat-air/soundSpeed");
    ASSERT_NE(air, nullptr);
    EXPECT_EQ((*air)["source"], "air temperature within +-3 K (0.17 % per kelvin)");
    EXPECT_NEAR((*air)["width"].get<double>(), 0.005 * 343.0, 1e-9);
    EXPECT_NEAR((*air)["metrics"]["gap.centre"]["relativeChange"].get<double>(), 0.005, 2e-5);
    EXPECT_NEAR((*air)["metrics"]["gap.relativeWidth"]["change"].get<double>(), 0.0, 1e-6);
    // Larger rods widen the gap; a larger lattice constant at fixed rods lowers its centre.
    const json* rod = tolerance(d, "parameter:r");
    ASSERT_NE(rod, nullptr);
    EXPECT_GT((*rod)["metrics"]["gap.relativeWidth"]["change"].get<double>(), 0.0);
    const json* lattice = tolerance(d, "structure:lattice.a");
    ASSERT_NE(lattice, nullptr);
    EXPECT_NEAR((*lattice)["nominal"].get<double>(), 0.02, 1e-12);
    EXPECT_LT((*lattice)["metrics"]["gap.centre"]["change"].get<double>(), 0.0);
    // The robust range of each metric brackets its nominal value and is not a single number.
    for (const char* key : {"gap.lower", "gap.upper", "gap.centre", "gap.relativeWidth"}) {
        const json& r = d["ranges"][key];
        EXPECT_EQ(r["samples"], 16);
        EXPECT_LT(r["minimum"].get<double>(), r["nominal"].get<double>()) << key;
        EXPECT_GT(r["maximum"].get<double>(), r["nominal"].get<double>()) << key;
        EXPECT_GT(r["standardDeviation"].get<double>(), 0.0) << key;
    }
    // The gap edges move by tens of hertz under these tolerances: a range, stated.
    EXPECT_GT(d["ranges"]["gap.centre"]["maximum"].get<double>() - d["ranges"]["gap.centre"]["minimum"].get<double>(), 30.0);
    EXPECT_LT(d["ranges"]["gap.centre"]["maximum"].get<double>() - d["ranges"]["gap.centre"]["minimum"].get<double>(), 600.0);
    // The same seed gives the same study; another seed other samples.
    const auto again = coupling::engineeredToleranceStudy(crystal(), *project, tolerances, 16, 11, {"gap.centre"});
    ASSERT_TRUE(again);
    EXPECT_EQ(again.value()["ranges"]["gap.centre"], d["ranges"]["gap.centre"]);
    const auto other = coupling::engineeredToleranceStudy(crystal(), *project, tolerances, 16, 12, {"gap.centre"});
    ASSERT_TRUE(other);
    EXPECT_NE(other.value()["ranges"]["gap.centre"]["mean"], d["ranges"]["gap.centre"]["mean"]);
}

TEST(StructureTolerance, InvalidSamplesAreCountedAndTolerancesWithoutASourceAreRefused)
{
    const auto project = Project::createNew("tolerance");
    // Rods of 9.8 mm in a 20 mm cell with a tolerance of 0.4 mm: some samples make the rods touch.
    const auto onParameter = coupling::engineeredToleranceStudy(crystal(0.0098), *project, {{"parameter:r", 4e-4, false, "uniform", "casting tolerance"}}, 10, 3,
                                                                {"cell.fillFraction"});
    ASSERT_TRUE(onParameter) << onParameter.message();
    EXPECT_GT(onParameter.value()["invalidSamples"].get<int>(), 0);
    EXPECT_LT(onParameter.value()["invalidSamples"].get<int>(), 10);
    EXPECT_FALSE(onParameter.value()["tolerances"][0]["valid"].get<bool>());  // the upper end of the band is not a design
    bool said = false;
    for (const json& n : onParameter.value()["notes"])
        said = said || n.get<std::string>().find("gave no valid design") != std::string::npos;
    EXPECT_TRUE(said);

    EXPECT_FALSE(coupling::engineeredToleranceStudy(crystal(), *project, {{"parameter:r", 1e-4, false, "uniform", ""}}, 8, 1));
    EXPECT_FALSE(coupling::engineeredToleranceStudy(crystal(), *project, {{"parameter:none", 1e-4, false, "uniform", "x"}}, 8, 1));
    EXPECT_FALSE(coupling::engineeredToleranceStudy(crystal(), *project, {{"colour:red", 1e-4, false, "uniform", "x"}}, 8, 1));
    EXPECT_FALSE(coupling::engineeredToleranceStudy(crystal(), *project, {{"parameter:r", 0.0, false, "uniform", "x"}}, 8, 1));
    EXPECT_FALSE(coupling::engineeredToleranceStudy(crystal(), *project, {{"parameter:r", 1e-4, false, "triangular", "x"}}, 8, 1));
    EXPECT_FALSE(coupling::engineeredToleranceStudy(crystal(), *project, {{"material:mat-water/density", 1.0, false, "uniform", "x"}}, 8, 1));
    EXPECT_FALSE(coupling::engineeredToleranceStudy(crystal(), *project, {{"material:mat-air/colour", 1.0, false, "uniform", "x"}}, 8, 1));
    EXPECT_FALSE(coupling::engineeredToleranceStudy(crystal(), *project, {{"setting:harmonicsOfTheSpheres", 1.0, false, "uniform", "x"}}, 8, 1));
    EXPECT_FALSE(coupling::engineeredToleranceStudy(crystal(), *project, {{"parameter:r", 1e-4, false, "uniform", "x"}}, 1, 1));
    EXPECT_FALSE(coupling::engineeredToleranceStudy(crystal(), *project, {{"parameter:r", 1e-4, false, "uniform", "x"}}, 8, 1, {"gap.colour"}));
    EXPECT_FALSE(coupling::engineeredToleranceStudy(crystal(), *project, {}, 8, 1));
}

TEST(StructureTolerance, MaterialOverridesAreSaidInTheResultAndFrequencyIsATolerableSetting)
{
    const auto project = Project::createNew("tolerance");
    FunctionalStructure s = crystal();
    s.analysis.settings["materialOverrides"] = {{"mat-air", {{"soundSpeed", 350.0}}}};
    auto d = analyzeDocument(s, *project, AnalysisRegistry::instance(), "", nullptr);
    ASSERT_TRUE(d) << d.message();
    bool said = false;
    for (const json& n : d.value()["details"]["materials"]["notes"])
        said = said || n.get<std::string>().find("overridden by the analysis settings") != std::string::npos;
    EXPECT_TRUE(said);
    s.analysis.settings["materialOverrides"] = {{"mat-water", {{"soundSpeed", 1500.0}}}};  // not used by the structure
    EXPECT_FALSE(analyzeDocument(s, *project, AnalysisRegistry::instance(), "", nullptr));
    s.analysis.settings["materialOverrides"] = {{"mat-air", {{"soundSpeed", -1.0}}}};
    EXPECT_FALSE(analyzeDocument(s, *project, AnalysisRegistry::instance(), "", nullptr));
    // A numeric setting can carry a tolerance: here the long-wave validity ratio of the effective-property analysis.
    FunctionalStructure e = crystal(0.006);
    e.analysis.kind = coupling::kEffectivePropertiesAnalysis;
    e.analysis.settings["maxScaleRatio"] = 0.1;
    const auto study = coupling::engineeredToleranceStudy(e, *project, {{"setting:maxScaleRatio", 0.02, false, "uniform", "the analyst's choice of the limit"}}, 6, 2,
                                                          {"effective.validTo", "effective.density"}, coupling::kLongWaveEffectiveModel);
    ASSERT_TRUE(study) << study.message();
    EXPECT_GT(study.value()["tolerances"][0]["metrics"]["effective.validTo"]["change"].get<double>(), 0.0);
    EXPECT_NEAR(study.value()["tolerances"][0]["metrics"]["effective.density"]["change"].get<double>(), 0.0, 1e-9);
}
