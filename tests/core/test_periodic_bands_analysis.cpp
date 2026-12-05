// Dispersion curves, band display data and mode inspection as an analysis of a functional structure
// (RES-META-021): `acoustic.periodic-bands` in the catalogue with its two models (the plane-wave expansion
// and the closed-form layered relation) agreeing on a layered cell; curves, gaps and their extent in the
// result; a design parameter of the structure driving the cell; one mode inspected with its field, where its
// pressure sits, its group velocity, its symmetry and a classification that claims only what these support.
#include "acoustics/BlochModes.h"
#include "coupling/EngineeredStructureAnalyses.h"
#include "functional/FunctionalStudy.h"
#include "project/Project.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::functional;
using namespace resonant::metastructure;
using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

FunctionalStructure structureOf(const UnitCell& cell, json extra = json::object())
{
    FunctionalStructure s;
    s.id = "fs-crystal";
    s.name = "Periodic structure";
    s.domains = {"acoustic"};
    s.analysis.kind = coupling::kPeriodicBandsAnalysis;
    s.analysis.settings = extra;
    s.analysis.settings["cell"] = cell.toJson();
    return s;
}

double metric(const json& d, const std::string& key)
{
    for (const json& m : d["metrics"])
        if (m["key"] == key)
            return m["value"].get<double>();
    ADD_FAILURE() << "no metric " << key;
    return 0.0;
}

json analyze(const FunctionalStructure& s, const Project& p, const std::string& model = "")
{
    auto d = analyzeDocument(s, p, AnalysisRegistry::instance(), model, nullptr);
    EXPECT_TRUE(d) << d.message();
    return d ? d.value() : json::object();
}

acoustics::StructureMaterials fluids()
{
    acoustics::StructureMaterials m;
    const auto add = [&](const char* id, double rho, double c) {
        acoustics::StructureMaterial s;
        s.id = id;
        s.name = id;
        s.density = rho;
        s.soundSpeed = c;
        m.byId.emplace(id, s);
    };
    add("air", 1.2, 343.0);
    add("steel", 7800.0, 5900.0);
    return m;
}

}  // namespace

TEST(PeriodicBandsAnalysis, IsInTheCatalogueWithTwoModelsAndStatedFidelity)
{
    const AnalysisKind* kind = AnalysisRegistry::instance().find(coupling::kPeriodicBandsAnalysis);
    ASSERT_NE(kind, nullptr);
    ASSERT_EQ(kind->models.size(), 2u);
    EXPECT_EQ(kind->models[0].id, coupling::kPlaneWaveBlochModel);
    EXPECT_EQ(kind->models[0].fidelity, "modal");
    EXPECT_EQ(kind->models[1].id, coupling::kLayeredBlochModel);
    EXPECT_EQ(kind->models[1].fidelity, "analytical");
    EXPECT_NE(kind->metric("gap.relativeWidth"), nullptr);
    EXPECT_NE(kind->metric("longWave.speed"), nullptr);
}

TEST(PeriodicBandsAnalysis, SonicCrystalBandsGapsAndCurvesFromTheProjectsMaterials)
{
    const auto project = Project::createNew("crystal");
    // Steel rods of radius 0.4 a in air, from the library (illustrative values: 7850 kg/m^3, 5900 m/s; air 1.204, 343).
    const UnitCell cell = circularInclusionCell(Lattice::square(0.02), 0.008, "mat-air", "mat-steel");
    const json d = analyze(structureOf(cell, {{"harmonics", 6}, {"bands", 5}, {"pointsPerSegment", 12}}), *project);
    ASSERT_TRUE(d.contains("details"));
    EXPECT_EQ(d["details"]["fidelity"], "modal model");
    // The complete gap between the first two bands: 8588 to 11051 Hz (reference values, another program).
    EXPECT_EQ(metric(d, "gap.count"), 1.0);
    EXPECT_NEAR(metric(d, "gap.lower"), 8588.0, 0.004 * 8588.0);
    EXPECT_NEAR(metric(d, "gap.upper"), 11051.0, 0.004 * 11051.0);
    EXPECT_NEAR(metric(d, "gap.relativeWidth"), (11051.0 - 8588.0) / (0.5 * (11051.0 + 8588.0)), 0.01);
    EXPECT_NEAR(metric(d, "gap.centre"), 0.5 * (metric(d, "gap.lower") + metric(d, "gap.upper")), 1e-9);
    // Along G-X alone the gap starts lower.
    EXPECT_NEAR(metric(d, "gap.directional.lower"), 5172.0, 0.004 * 5172.0);
    EXPECT_NEAR(metric(d, "cell.fillFraction"), kPi * 0.16, 1e-9);
    EXPECT_LT(metric(d, "bands.convergence"), 0.01);
    EXPECT_GT(metric(d, "longWave.speed"), 250.0);
    EXPECT_LT(metric(d, "longWave.speed"), 343.0);
    const json& gap = d["details"]["gaps"][0];
    EXPECT_EQ(gap["extent"], "complete on the path");
    EXPECT_EQ(gap["lowerEdgeAt"], "M");
    EXPECT_TRUE(d["details"]["pathBoundsIrreducibleZone"].get<bool>());
    // One curve per band over the path G-X-M-G: 37 points, the same abscissa, frequencies ascending in band.
    ASSERT_EQ(d["curves"].size(), 5u);
    ASSERT_EQ(d["curves"][0]["x"].size(), 37u);
    EXPECT_EQ(d["curves"][0]["xUnit"], "1/m");
    EXPECT_EQ(d["curves"][0]["yUnit"], "Hz");
    EXPECT_EQ(d["curves"][0]["y"][0], 0.0);
    for (size_t p = 0; p < 37; ++p)
        EXPECT_LE(d["curves"][0]["y"][p].get<double>(), d["curves"][1]["y"][p].get<double>() * (1.0 + 1e-12));
    // The modes listed are the bands at X; the inspected one is the first.
    ASSERT_EQ(d["modes"].size(), 5u);
    EXPECT_NEAR(d["modes"][0]["frequencyHz"].get<double>(), 5172.0, 0.004 * 5172.0);
    EXPECT_EQ(d["details"]["mode"]["at"], "X");
    EXPECT_EQ(d["details"]["mode"]["field"]["real"].size(), 40u * 40u);
    // The representations are kept apart: constituents with their provenance, the cell, the periodic statement.
    EXPECT_EQ(d["details"]["representations"]["periodic"]["periodicity"], "infinite-approximation");
    EXPECT_EQ(d["details"]["materials"]["materials"].size(), 2u);
    EXPECT_EQ(d["details"]["materials"]["materials"][0]["provenance"], "illustrative");

    // A design parameter of the functional structure drives the cell: thinner rods close the complete gap.
    FunctionalStructure s = structureOf(cell, {{"harmonics", 6}, {"bands", 5}, {"pointsPerSegment", 12}, {"parameters", {{"region/inclusion/radius", "r"}}}});
    Parameter r;
    r.id = "r";
    r.name = "Rod radius";
    r.kind = ParameterKind::Free;
    r.value = 0.006;
    r.minimum = 0.002;
    r.maximum = 0.0095;
    r.unit = "m";
    s.parameters.push_back(r);
    const json thin = analyze(s, *project);
    EXPECT_EQ(metric(thin, "gap.count"), 0.0);
    EXPECT_EQ(metric(thin, "gap.relativeWidth"), 0.0);
    EXPECT_NEAR(metric(thin, "cell.fillFraction"), kPi * 0.09, 1e-9);
    EXPECT_GT(metric(thin, "gap.directional.relativeWidth"), 0.3);  // still stopped along G-X
    ASSERT_FALSE(thin["details"]["directionalGaps"].empty());
    EXPECT_EQ(thin["details"]["directionalGaps"][0]["extent"], "directional");
}

TEST(PeriodicBandsAnalysis, TheTwoModelsAgreeOnALayeredCell)
{
    const auto project = Project::createNew("layers");
    // 3 mm of water and 1 mm of acrylic (library values).
    const UnitCell cell = layeredCell(0.003, 0.001, "mat-water", "mat-acrylic");
    const FunctionalStructure s = structureOf(cell, {{"bands", 4}, {"pointsPerSegment", 16}, {"harmonics", 30}});
    const json modal = analyze(s, *project, coupling::kPlaneWaveBlochModel);
    const json analytical = analyze(s, *project, coupling::kLayeredBlochModel);
    EXPECT_EQ(analytical["details"]["fidelity"], "analytical unit-cell model");
    EXPECT_EQ(modal["details"]["fidelity"], "modal model");
    ASSERT_EQ(analytical["curves"].size(), 4u);
    for (size_t b = 0; b < 4; ++b)
        for (size_t p = 0; p < 17; ++p) {
            const double fa = analytical["curves"][b]["y"][p].get<double>(), fm = modal["curves"][b]["y"][p].get<double>();
            EXPECT_NEAR(fm, fa, 2e-3 * (fa + 1.0)) << b << " " << p;
        }
    for (const char* key : {"gap.lower", "gap.upper", "longWave.speed"})
        EXPECT_NEAR(metric(modal, key), metric(analytical, key), 2e-3 * metric(analytical, key)) << key;
    EXPECT_GE(metric(analytical, "gap.count"), 2.0);
    EXPECT_EQ(metric(analytical, "bands.convergence"), 0.0);
    // The layered model is refused for a two-dimensional cell, with the reason.
    const UnitCell rods = circularInclusionCell(Lattice::square(0.02), 0.006, "mat-air", "mat-steel");
    auto refused = analyzeDocument(structureOf(rods), *project, AnalysisRegistry::instance(), coupling::kLayeredBlochModel, nullptr);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("one-dimensional"), std::string::npos);
}

TEST(PeriodicBandsAnalysis, AnExactQuarterWaveCellHasItsClosedFormBandsAndTheyMeetWhereItsGapsClose)
{
    // REQ-CHAT-20261204-006: the layered band search missed the bands that meet where a gap closes. Two layers, each a
    // quarter wavelength thick at f0 = 100 kHz (1000 kg/m^3 at 1500 m/s, 1200 kg/m^3 at 2700 m/s: the materials'
    // values overridden, so the cell is exactly quarter-wave). With p = pi f / (2 f0) in both layers the relation is
    // cos(q a) = 1 - sin^2(p) (1 + r)^2 / (2 r), r = Z1 / Z2, so every band is closed form:
    // p = m pi -+ asin(sqrt(2 r (1 - cos(q a))) / (1 + r)). At the zone centre the gaps close at f = 2 m f0 (double roots).
    const auto project = Project::createNew("quarter-wave");
    const double f0 = 100e3, c1 = 1500.0, c2 = 2700.0, r = (1000.0 * c1) / (1200.0 * c2);
    const UnitCell cell = layeredCell(c1 / (4.0 * f0), c2 / (4.0 * f0), "mat-water", "mat-acrylic");
    const json overrides = {{"mat-water", {{"density", 1000.0}, {"soundSpeed", c1}}}, {"mat-acrylic", {{"density", 1200.0}, {"soundSpeed", c2}}}};
    const FunctionalStructure s = structureOf(cell, {{"bands", 6}, {"pointsPerSegment", 16}, {"harmonics", 40}, {"materialOverrides", overrides}});
    const json analytical = analyze(s, *project, coupling::kLayeredBlochModel);
    ASSERT_EQ(analytical["curves"].size(), 6u);
    const auto closedForm = [&](double cosQa) {
        const double beta = std::asin(std::sqrt(2.0 * r * (1.0 - cosQa)) / (1.0 + r));
        std::vector<double> f{2.0 * f0 * beta / kPi};
        for (int m = 1; m < 6; ++m)
            for (const double p : {m * kPi - beta, m * kPi + beta})
                f.push_back(2.0 * f0 * p / kPi);
        std::sort(f.begin(), f.end());
        return f;
    };
    for (size_t p = 0; p <= 16; ++p) {
        const std::vector<double> expected = closedForm(std::cos(kPi * static_cast<double>(p) / 16.0));
        for (size_t b = 0; b < 6; ++b)
            EXPECT_NEAR(analytical["curves"][b]["y"][p].get<double>(), expected[b], 1e-9 * expected[b] + 1e-6) << b << " " << p;
    }
    // At the zone centre bands 2 and 3, and 4 and 5, meet at 2 f0 and 4 f0.
    for (size_t b : {1u, 3u})
        EXPECT_EQ(analytical["curves"][b]["y"][0].get<double>(), analytical["curves"][b + 1]["y"][0].get<double>()) << b;
    EXPECT_NEAR(analytical["curves"][1]["y"][0].get<double>(), 2.0 * f0, 1e-9 * f0);
    EXPECT_NEAR(analytical["curves"][3]["y"][0].get<double>(), 4.0 * f0, 1e-9 * f0);
    // The gaps are those at the zone edge only, between f0 (2m + 1 -+ 2 theta / pi), theta = asin(|1 - r| / (1 + r)).
    const double theta = std::asin(std::abs(1.0 - r) / (1.0 + r));
    EXPECT_EQ(metric(analytical, "gap.count"), 3.0);
    EXPECT_NEAR(metric(analytical, "gap.lower"), f0 * (1.0 - 2.0 * theta / kPi), 1e-9 * f0);
    EXPECT_NEAR(metric(analytical, "gap.upper"), f0 * (1.0 + 2.0 * theta / kPi), 1e-9 * f0);
    // The plane-wave expansion, a second model, shows the same pairs meeting at the zone centre.
    const json modal = analyze(s, *project, coupling::kPlaneWaveBlochModel);
    ASSERT_EQ(modal["curves"].size(), 6u);
    for (size_t b = 0; b < 6; ++b) {
        const double fa = analytical["curves"][b]["y"][0].get<double>(), fm = modal["curves"][b]["y"][0].get<double>();
        EXPECT_NEAR(fm, fa, 3e-3 * fa + 1.0) << b;
    }
    EXPECT_EQ(metric(modal, "gap.count"), 3.0);
}

TEST(PeriodicBandsAnalysis, SettingsThatMakeNoSenseAreRefused)
{
    const auto project = Project::createNew("bad");
    const UnitCell cell = circularInclusionCell(Lattice::square(0.02), 0.006, "mat-air", "mat-steel");
    FunctionalStructure s = structureOf(cell);
    s.analysis.settings.erase("cell");
    EXPECT_FALSE(analyzeDocument(s, *project, AnalysisRegistry::instance(), "", nullptr));
    s = structureOf(cell, {{"parameters", {{"region/inclusion/radius", "missing"}}}});
    EXPECT_FALSE(analyzeDocument(s, *project, AnalysisRegistry::instance(), "", nullptr));
    s = structureOf(cell, {{"parameters", {{"region/inclusion/radius", 0.05}}}});  // wider than the cell
    auto r = analyzeDocument(s, *project, AnalysisRegistry::instance(), "", nullptr);
    ASSERT_FALSE(r);
    EXPECT_NE(r.message().find("not valid"), std::string::npos);
    s = structureOf(cell, {{"mode", {{"point", "Z"}}}});
    EXPECT_FALSE(analyzeDocument(s, *project, AnalysisRegistry::instance(), "", nullptr));
    UnitCell unknown = cell;
    unknown.regions[0].materialId = "mat-unobtainium";
    r = analyzeDocument(structureOf(unknown), *project, AnalysisRegistry::instance(), "", nullptr);
    ASSERT_FALSE(r);
    EXPECT_NE(r.message().find("mat-unobtainium"), std::string::npos);
    // A custom path through the settings.
    s = structureOf(cell, {{"harmonics", 4}, {"bands", 3}, {"path", {{"pointsPerSegment", 4}, {"nodes", {{{"label", "G"}, {"reduced", {0.0, 0.0}}}, {{"label", "Q"}, {"reduced", {0.5, 0.25}}}}}}}});
    const json d = analyze(s, *project);
    EXPECT_EQ(d["curves"][0]["x"].size(), 5u);
    EXPECT_FALSE(d["details"]["pathBoundsIrreducibleZone"].get<bool>());
    // An assembly's gradings are not part of a Bloch analysis: said.
    Assembly a;
    a.cell = cell;
    a.counts = {5, 3, 1};
    Grading g;
    g.parameter = "region/inclusion/radius";
    g.start = 0.004;
    g.end = 0.008;
    a.gradings.push_back(g);
    FunctionalStructure graded = structureOf(cell, {{"harmonics", 4}, {"bands", 3}});
    graded.analysis.settings.erase("cell");
    graded.analysis.settings["structure"] = a.toJson();
    const json gd = analyze(graded, *project);
    bool said = false;
    for (const json& w : gd["warnings"])
        said = said || w.get<std::string>().find("base cell") != std::string::npos;
    EXPECT_TRUE(said);
}

TEST(BlochModes, FieldEnergySharesGroupVelocityAndSymmetryOfAMode)
{
    using namespace acoustics;
    const double a = 0.02;
    acoustics::BlochOptions options;
    options.harmonics = 6;
    // A homogeneous cell: one plane wave. Uniform magnitude, travelling at the speed of sound, extended.
    UnitCell empty;
    empty.lattice = Lattice::square(a);
    empty.matrixMaterialId = "air";
    auto mode = inspectBlochMode(empty, fluids(), Vec3(0.3 * kPi / a, 0, 0), 0, options);
    ASSERT_TRUE(mode) << mode.message();
    EXPECT_NEAR(mode.value().frequencyHz, 343.0 * 0.3 / (2.0 * a), 1e-6);
    EXPECT_NEAR(mode.value().participation, 1.0, 1e-9);
    EXPECT_NEAR(mode.value().groupVelocity, 343.0, 0.01);
    EXPECT_NEAR(mode.value().groupVelocityRatio, 1.0, 1e-4);
    EXPECT_NEAR(mode.value().matrixEnergyFraction, 1.0, 1e-12);
    EXPECT_EQ(mode.value().classification, (std::vector<std::string>{"extended"}));
    EXPECT_EQ(mode.value().mirrorParity, 1);
    EXPECT_EQ(mode.value().real.size(), 48u * 48u);
    // |p| = 1 everywhere after normalization.
    for (size_t n = 0; n < mode.value().real.size(); n += 97)
        EXPECT_NEAR(std::hypot(mode.value().real[n], mode.value().imaginary[n]), 1.0, 1e-9);

    // Steel rods in air: the pressure stays out of the rods (they hold 50 % of the cell and almost none of
    // the pressure); the shares add up to one.
    const UnitCell rods = circularInclusionCell(Lattice::square(a), 0.008, "air", "steel");
    mode = inspectBlochMode(rods, fluids(), Vec3(0.5 * kPi / a, 0, 0), 0, options);
    ASSERT_TRUE(mode) << mode.message();
    const BlochModeReport& first = mode.value();
    EXPECT_NEAR(first.regionAreaFraction.at("inclusion"), kPi * 0.16, 0.01);
    EXPECT_NEAR(first.matrixPressureFraction + first.regionPressureFraction.at("inclusion"), 1.0, 1e-9);
    EXPECT_NEAR(first.matrixEnergyFraction + first.regionEnergyFraction.at("inclusion"), 1.0, 1e-9);
    EXPECT_LT(first.regionEnergyFraction.at("inclusion"), 1e-3);  // steel is 1.9e6 times stiffer than air
    EXPECT_EQ(first.mirrorParity, 1);                             // the lowest band is symmetric
    EXPECT_GT(first.groupVelocity, 0.0);
    EXPECT_LT(first.groupVelocityRatio, 1.0);                     // slower than the long waves: the band bends toward the gap
    // At the zone edge the first band is flat: a standing wave.
    mode = inspectBlochMode(rods, fluids(), Vec3(kPi / a, 0, 0), 0, options);
    ASSERT_TRUE(mode) << mode.message();
    EXPECT_NEAR(mode.value().groupVelocityRatio, 0.0, 0.02);
    bool flat = false;
    for (const std::string& c : mode.value().classification)
        flat = flat || c == "flat band";
    EXPECT_TRUE(flat);
    // Among the next bands along G-X one is antisymmetric across the propagation direction: a plane wave
    // travelling along x cannot excite it (a "deaf" band). It is found by its parity, not assumed.
    int deaf = 0, symmetric = 0;
    for (int band = 1; band <= 3; ++band) {
        mode = inspectBlochMode(rods, fluids(), Vec3(0.5 * kPi / a, 0, 0), band, options);
        ASSERT_TRUE(mode) << mode.message();
        if (mode.value().mirrorParity == -1) {
            ++deaf;
            EXPECT_NE(std::find(mode.value().classification.begin(), mode.value().classification.end(), "antisymmetric (deaf)"),
                      mode.value().classification.end());
        }
        if (mode.value().mirrorParity == 1)
            ++symmetric;
    }
    EXPECT_GE(deaf, 1);
    EXPECT_GE(symmetric, 1);
    // An off-axis wavevector has no mirror to test, and the report says so instead of guessing.
    mode = inspectBlochMode(rods, fluids(), Vec3(0.3 * kPi / a, 0.2 * kPi / a, 0), 1, options);
    ASSERT_TRUE(mode) << mode.message();
    EXPECT_EQ(mode.value().mirrorParity, 0);
    EXPECT_FALSE(mode.value().mirror.empty());
    // Refusals.
    EXPECT_FALSE(inspectBlochMode(rods, fluids(), Vec3::Zero(), 500, options));
    EXPECT_FALSE(inspectBlochMode(rods, fluids(), Vec3::Zero(), 0, options, 4));
}
