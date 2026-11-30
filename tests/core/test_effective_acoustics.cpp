// Effective acoustic properties (RES-META-027): the long-wave limit against closed forms (layers, rods), its
// direction dependence and validity; the retrieval from reflection and transmission returning a homogeneous
// slab's own values, agreeing with the long-wave limit for a layered cell, and showing the negative retrieved
// bulk modulus of a resonator-loaded duct where the closed form puts it; validity, limitations and
// uncertainty reported with every result; no effective material outside its validity.
#include "acoustics/GradedIndexDesign.h"
#include "acoustics/LayeredAcoustics.h"
#include "coupling/EngineeredStructureAnalyses.h"
#include "functional/EffectiveMaterial.h"
#include "functional/FunctionalStudy.h"
#include "project/Project.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::functional;
using namespace resonant::metastructure;
using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kRhoAir = 1.204, kCAir = 343.0, kRhoWater = 998.0, kCWater = 1482.0;  // the example library's values

double metric(const json& d, const std::string& key)
{
    for (const json& m : d["metrics"])
        if (m["key"] == key)
            return m["value"].get<double>();
    ADD_FAILURE() << "no metric " << key;
    return 0.0;
}

FunctionalStructure structureOf(const UnitCell& cell, json extra = json::object())
{
    FunctionalStructure s;
    s.id = "fs-effective";
    s.name = "Structure";
    s.domains = {"acoustic"};
    s.analysis.kind = coupling::kEffectivePropertiesAnalysis;
    s.analysis.settings = extra;
    s.analysis.settings["cell"] = cell.toJson();
    return s;
}

json analyze(const FunctionalStructure& s, const Project& p, const std::string& model)
{
    auto d = analyzeDocument(s, p, AnalysisRegistry::instance(), model, nullptr);
    EXPECT_TRUE(d) << d.message();
    return d ? d.value() : json::object();
}

}  // namespace

TEST(AcousticRetrieval, AHomogeneousSlabGivesBackItsOwnDensityAndBulkModulus)
{
    // 20 mm of a fluid of density 3 rho0 and speed 0.7 c0, with a little loss, in air.
    const double rho = 3.0 * kRhoAir, c = 0.7 * kCAir, d = 0.02;
    std::vector<double> f;
    std::vector<Complex> r, t;
    for (double x = 200.0; x <= 6000.0; x += 100.0) {
        const acoustics::LayeredResponse response = acoustics::layeredResponse({{d, rho, c, 0.3}}, {kRhoAir, kCAir}, {kRhoAir, kCAir}, x);
        f.push_back(x);
        r.push_back(response.reflection);
        t.push_back(response.transmission);
    }
    const auto retrieved = coupling::retrieveAcousticSlab(f, r, t, d, d, kCAir);
    ASSERT_TRUE(retrieved) << retrieved.message();
    for (size_t n = 0; n < f.size(); n += 7) {
        const coupling::AcousticRetrievedPoint& q = retrieved.value().points[n];
        EXPECT_NEAR(q.density.real(), 3.0, 0.02) << f[n];
        EXPECT_NEAR(q.bulkModulus.real(), 3.0 * 0.49, 0.02) << f[n];  // K = rho c^2
        EXPECT_NEAR(q.index.real(), 1.0 / 0.7, 0.01) << f[n];
        EXPECT_TRUE(q.passive) << f[n];
    }
    EXPECT_FALSE(coupling::retrieveAcousticSlab(f, r, t, d, d, 0.0));
}

TEST(EffectiveProperties, LongWaveLimitOfLayersAndRodsFollowsTheClosedForms)
{
    const auto project = Project::createNew("effective");
    // Layers of air (30 mm) and water (10 mm), waves across them: the density is the thickness-weighted mean
    // and the compressibility the thickness-weighted mean of the compressibilities.
    const json layers = analyze(structureOf(layeredCell(0.03, 0.01, "mat-air", "mat-water")), *project, coupling::kLongWaveEffectiveModel);
    const double rho = 0.75 * kRhoAir + 0.25 * kRhoWater;
    const double modulus = 1.0 / (0.75 / (kRhoAir * kCAir * kCAir) + 0.25 / (kRhoWater * kCWater * kCWater));
    EXPECT_NEAR(metric(layers, "effective.density"), rho, 2e-3 * rho);
    EXPECT_NEAR(metric(layers, "effective.bulkModulus"), modulus, 1e-6 * modulus);
    EXPECT_NEAR(metric(layers, "effective.soundSpeed"), std::sqrt(modulus / rho), 1e-3 * std::sqrt(modulus / rho));
    EXPECT_NEAR(metric(layers, "effective.impedance"), std::sqrt(modulus * rho), 2e-3 * std::sqrt(modulus * rho));
    EXPECT_EQ(layers["details"]["fidelity"], "modal model");
    // Steel rods in air on a square lattice: Rayleigh's closed form for the density, K0 / (1 - f) for the modulus.
    const double a = 0.02, r = 0.006, fill = kPi * r * r / (a * a);
    const json rods = analyze(structureOf(circularInclusionCell(Lattice::square(a), r, "mat-air", "mat-steel")), *project, coupling::kLongWaveEffectiveModel);
    const double k0 = kRhoAir * kCAir * kCAir, n = acoustics::rigidRodIndex(fill);
    EXPECT_NEAR(metric(rods, "effective.bulkModulus"), k0 / (1.0 - fill), 1e-3 * k0);  // the rods are sampled on a grid, and steel is not rigid
    EXPECT_NEAR(metric(rods, "effective.index"), n, 0.01 * n);
    EXPECT_NEAR(metric(rods, "effective.density"), kRhoAir * n * n / (1.0 - fill), 0.02 * kRhoAir * n * n / (1.0 - fill));
    EXPECT_NEAR(metric(rods, "effective.anisotropy"), 1.0, 1e-3);  // a square lattice of circles is isotropic for long waves
    // A rectangular lattice is not: the density is a tensor, and both components are reported.
    const json rect = analyze(structureOf(circularInclusionCell(Lattice::rectangular(0.014, 0.03), 0.006, "mat-air", "mat-steel")), *project,
                              coupling::kLongWaveEffectiveModel);
    EXPECT_GT(metric(rect, "effective.anisotropy"), 1.3);
    EXPECT_EQ(rect["details"]["effectiveMaterial"]["properties"].size(), 4u);
    // Validity: stated with the method, the range, the assumptions, the limitations and a measure of the error at its top.
    const json& validity = rods["details"]["validity"];
    EXPECT_NEAR(validity["validToHz"].get<double>(), 0.1 * metric(rods, "effective.soundSpeed") / a, 1e-6);
    EXPECT_EQ(validity["validFromHz"], 0.0);
    EXPECT_GE(validity["limitations"].size(), 3u);
    EXPECT_LT(metric(rods, "effective.dispersionAtLimit"), 0.02);  // at a / lambda = 0.1 the bands are still straight within 2 %
    EXPECT_GT(metric(rods, "effective.dispersionAtLimit"), 0.0);
    auto material = EffectiveMaterial::fromJson(rods["details"]["effectiveMaterial"]);
    ASSERT_TRUE(material) << material.message();
    EXPECT_EQ(material.value().kind, "homogenized");
    EXPECT_TRUE(material.value().validate().ok());
    EXPECT_TRUE(rods["details"]["negativeProperties"]["negativeRetrievedDensity"].empty());
    // A larger tolerated scale ratio widens the range, and the error at its top grows with it.
    const json wide = analyze(structureOf(circularInclusionCell(Lattice::square(a), r, "mat-air", "mat-steel"), {{"maxScaleRatio", 0.3}}), *project,
                              coupling::kLongWaveEffectiveModel);
    EXPECT_GT(metric(wide, "effective.dispersionAtLimit"), 3.0 * metric(rods, "effective.dispersionAtLimit"));
    EXPECT_FALSE(analyzeDocument(structureOf(circularInclusionCell(Lattice::square(a), r, "mat-air", "mat-steel"), {{"maxScaleRatio", 0.8}}), *project,
                                 AnalysisRegistry::instance(), coupling::kLongWaveEffectiveModel, nullptr));
}

TEST(EffectiveProperties, RetrievalAgreesWithTheLongWaveLimitAndFlagsWhereTheSlabIsNotAMaterial)
{
    const auto project = Project::createNew("effective");
    // 15 mm air and 5 mm acrylic-like... the library's rubber is soft: air and water layers again, 20 mm cells.
    const UnitCell cell = layeredCell(0.015, 0.005, "mat-air", "mat-water");
    const json retrieved = analyze(structureOf(cell, {{"frequencyLowHz", 20.0}, {"frequencyHighHz", 3000.0}, {"frequencyPoints", 150}, {"cells", 3}}),
                                   *project, coupling::kRetrievalEffectiveModel);
    const json longWave = analyze(structureOf(cell), *project, coupling::kLongWaveEffectiveModel);
    EXPECT_EQ(retrieved["details"]["fidelity"], "analytical unit-cell model");
    EXPECT_NEAR(metric(retrieved, "effective.density"), metric(longWave, "effective.density"), 0.01 * metric(longWave, "effective.density"));
    EXPECT_NEAR(metric(retrieved, "effective.bulkModulus"), metric(longWave, "effective.bulkModulus"), 0.01 * metric(longWave, "effective.bulkModulus"));
    // The result has curves of the real and imaginary parts, the magnitude and the phase, and the difference
    // between two slab thicknesses as its uncertainty.
    ASSERT_EQ(retrieved["curves"].size(), 8u);
    EXPECT_EQ(retrieved["details"]["retrieval"].size(), 150u);
    EXPECT_EQ(retrieved["details"]["validity"]["uncertainty"]["method"], "difference between the retrievals from N and 2N cells");
    // The validity range ends below the top of the scan (the cell stops being small against the wavelength,
    // long before the first Bragg gap), and an effective material is offered inside it only.
    EXPECT_GT(metric(retrieved, "effective.validTo"), 20.0);
    EXPECT_LT(metric(retrieved, "effective.validTo"), 3000.0);
    auto material = EffectiveMaterial::fromJson(retrieved["details"]["effectiveMaterial"]);
    ASSERT_TRUE(material) << material.message();
    EXPECT_EQ(material.value().kind, "retrieved");
    EXPECT_NEAR(material.value().validToHz, metric(retrieved, "effective.validTo"), 1e-9);
    for (const auto& property : material.value().properties)
        for (const auto& [frequency, value] : property.frequencyTable) {
            EXPECT_LE(frequency, material.value().validToHz);
            EXPECT_GT(value, 0.0);
        }
    // A cell without a mirror plane (three different layers) is refused: its slab looks different from its two sides.
    UnitCell skew = layeredCell(0.01, 0.005, "mat-air", "mat-water");
    CellRegion third;
    third.id = "layerC";
    third.role = RegionRole::Layer;
    third.shape.kind = ShapeKind::Slab;
    third.shape.from = 0.2;
    third.shape.to = 0.45;
    third.materialId = "mat-rubber";
    skew.regions.push_back(third);
    auto asymmetric = analyzeDocument(structureOf(skew, {{"frequencyLowHz", 20.0}, {"frequencyHighHz", 3000.0}}), *project, AnalysisRegistry::instance(),
                                      coupling::kRetrievalEffectiveModel, nullptr);
    ASSERT_FALSE(asymmetric);
    EXPECT_NE(asymmetric.message().find("mirror plane"), std::string::npos);
    // The retrieval model is refused for a two-dimensional cell.
    auto refused = analyzeDocument(structureOf(circularInclusionCell(Lattice::square(0.02), 0.006, "mat-air", "mat-steel"),
                                               {{"frequencyLowHz", 20.0}, {"frequencyHighHz", 3000.0}}),
                                   *project, AnalysisRegistry::instance(), coupling::kRetrievalEffectiveModel, nullptr);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("one-dimensional"), std::string::npos);
}

TEST(EffectiveProperties, AResonatorLoadedDuctHasANegativeRetrievedBulkModulusWhereTheClosedFormPutsIt)
{
    const auto project = Project::createNew("effective");
    // A duct of 1 cm^2 in air with a Helmholtz resonator every 20 mm: neck 4 mm^2 x 6 mm, cavity 2 cm^3.
    const double a = 0.02, duct = 1e-4, volume = 2e-6, neckArea = 4e-6, neckLength = 0.006;
    UnitCell cell;
    cell.lattice = Lattice::chain(a);
    cell.matrixMaterialId = "mat-air";
    cell.resonators.push_back({"h", "helmholtz", Vec3(0.5 * a, 0, 0), {{"cavityVolume", volume}, {"neckArea", neckArea}, {"neckLength", neckLength}}});
    const double f0 = kCAir / (2.0 * kPi) * std::sqrt(neckArea / (volume * neckLength));
    const json d = analyze(structureOf(cell, {{"frequencyLowHz", 20.0}, {"frequencyHighHz", 2.0 * f0}, {"frequencyPoints", 400}, {"cells", 2},
                                              {"ductArea", duct}, {"lossless", true}}),
                           *project, coupling::kRetrievalEffectiveModel);
    // The resonators add compliance below their resonance: 1 / K_eff = 1 / K0 + C / (S a) at low frequency,
    // with C = V / K0 (the closed form of the loaded duct). The density stays that of the air.
    const double k0 = kRhoAir * kCAir * kCAir;
    EXPECT_NEAR(metric(d, "effective.bulkModulus"), k0 / (1.0 + volume / (duct * a)), 0.01 * k0);
    EXPECT_NEAR(metric(d, "effective.density"), kRhoAir, 0.01 * kRhoAir);
    // Above the resonance the retrieved bulk modulus is negative, up to f0 sqrt(1 + V / (S a)): the interval
    // of the closed form 1 / K_eff = 1 / K0 (1 + (V / (S a)) / (1 - f^2 / f0^2)).
    EXPECT_EQ(metric(d, "retrieval.negativeBulkModulusIntervals"), 1.0);
    EXPECT_EQ(metric(d, "retrieval.negativeDensityIntervals"), 0.0);
    const json& interval = d["details"]["negativeProperties"]["negativeRetrievedBulkModulus"][0];
    const double upper = f0 * std::sqrt(1.0 + volume / (duct * a));
    EXPECT_NEAR(interval[0].get<double>(), f0, 0.02 * f0);
    EXPECT_NEAR(interval[1].get<double>(), upper, 0.03 * upper);
    // Said for what it is: a retrieved effective parameter of the slab, not a local constitutive property.
    EXPECT_NE(d["details"]["negativeProperties"]["note"].get<std::string>().find("RETRIEVED"), std::string::npos);
    // The effective material stops below the resonance; nothing negative is stored.
    EXPECT_LT(metric(d, "effective.validTo"), f0);
    EXPECT_GT(metric(d, "effective.validTo"), 0.1 * f0);
    // Without the duct's cross-section the resonators cannot be placed on it: refused.
    auto refused = analyzeDocument(structureOf(cell, {{"frequencyLowHz", 20.0}, {"frequencyHighHz", 2.0 * f0}}), *project,
                                   AnalysisRegistry::instance(), coupling::kRetrievalEffectiveModel, nullptr);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("ductArea"), std::string::npos);
}
