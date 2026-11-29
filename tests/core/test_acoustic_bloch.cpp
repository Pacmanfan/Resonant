// Bloch-Floquet analysis of periodic fluids (RES-META-019, -020): the plane-wave Bloch solver against the
// empty lattice (exact), the layered dispersion relation (closed form) and the quasi-static mixing rule;
// upper-bound convergence with the truncation; band gaps with their edges, widths and extent (complete on
// the path, directional), checked over the whole Brillouin zone; lumped lattices' closed forms through the
// shared band-structure data; refusals.
#include "acoustics/BlochAcoustics.h"
#include "acoustics/LayeredAcoustics.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::acoustics;
using namespace resonant::metastructure;

namespace {

constexpr double kPi = std::numbers::pi;

StructureMaterial fluid(const std::string& id, double density, double speed, double attenuation = 0.0)
{
    StructureMaterial m;
    m.id = id;
    m.name = id;
    m.density = density;
    m.soundSpeed = speed;
    m.attenuation = attenuation;
    return m;
}

StructureMaterials materials()
{
    StructureMaterials m;
    for (const StructureMaterial& s : {fluid("air", 1.2, 343.0), fluid("heavy", 4.8, 200.0), fluid("steel", 7800.0, 5900.0), fluid("water", 1000.0, 1480.0),
                                       fluid("lossy", 1.2, 343.0, 3.0)})
        m.byId.emplace(s.id, s);
    return m;
}

// A band structure from a closed-form dispersion relation, for the gap finder.
BandStructure fromRelation(const Lattice& lattice, int bands, const std::function<std::vector<double>(const Vec3&)>& relation)
{
    BandStructure b;
    b.lattice = lattice;
    b.path = highSymmetryPath(lattice, 40);
    const std::vector<Vec3> k = b.path.wavevectors(lattice);
    b.frequencies.assign(static_cast<size_t>(bands), std::vector<double>(k.size(), 0.0));
    for (size_t p = 0; p < k.size(); ++p) {
        const std::vector<double> f = relation(k[p]);
        for (int n = 0; n < bands; ++n)
            b.frequencies[static_cast<size_t>(n)][p] = f[static_cast<size_t>(n)];
    }
    return b;
}

}  // namespace

TEST(Dispersion, HighSymmetryPathsOfTheLatticeKindsAndCustomPaths)
{
    // Square: X = (pi/a, 0), M = (pi/a, pi/a).
    const double a = 0.02;
    ReciprocalPath p = highSymmetryPath(Lattice::square(a), 10);
    ASSERT_EQ(p.nodes.size(), 4u);
    std::vector<Vec3> k = p.wavevectors(Lattice::square(a));
    ASSERT_EQ(k.size(), 31u);
    EXPECT_EQ(p.pointCount(), 31u);
    EXPECT_TRUE(k[0].isZero());
    EXPECT_TRUE(k[10].isApprox(Vec3(kPi / a, 0, 0), 1e-12));
    EXPECT_TRUE(k[20].isApprox(Vec3(kPi / a, kPi / a, 0), 1e-12));
    EXPECT_TRUE(k[30].isZero(1e-9));
    const std::vector<double> d = p.distances(Lattice::square(a));
    EXPECT_NEAR(d.back(), (2.0 + std::sqrt(2.0)) * kPi / a, 1e-9);
    EXPECT_EQ(p.nodeIndices(), (std::vector<size_t>{0, 10, 20, 30}));
    EXPECT_EQ(p.segmentOf(0), 0u);
    EXPECT_EQ(p.segmentOf(15), 1u);
    EXPECT_EQ(p.segmentOf(30), 2u);
    // Triangular: |M| = 2 pi / (sqrt(3) a), |K| = 4 pi / (3 a), and K - M is perpendicular to M (the zone's edge).
    const Lattice tri = Lattice::triangular(a);
    p = highSymmetryPath(tri, 8);
    k = p.wavevectors(tri);
    EXPECT_NEAR(k[8].norm(), 2.0 * kPi / (std::sqrt(3.0) * a), 1e-9);
    EXPECT_NEAR(k[16].norm(), 4.0 * kPi / (3.0 * a), 1e-9);
    EXPECT_NEAR(k[8].dot(k[16] - k[8]), 0.0, 1e-6);
    // The corner K is equally far from three reciprocal lattice points: 0, b1 and b1 + b2.
    const auto b = tri.reciprocal();
    EXPECT_NEAR((k[16] - b[0]).norm(), k[16].norm(), 1e-9);
    EXPECT_NEAR((k[16] - b[0] - b[1]).norm(), k[16].norm(), 1e-9);
    EXPECT_EQ(highSymmetryPath(Lattice::hexagonal(a)).nodes.size(), 4u);
    EXPECT_EQ(highSymmetryPath(Lattice::rectangular(a, 2 * a)).nodes.size(), 5u);
    EXPECT_EQ(highSymmetryPath(Lattice::chain(a)).nodes.size(), 2u);
    EXPECT_EQ(highSymmetryPath(Lattice::cubic(a)).nodes.size(), 6u);
    EXPECT_TRUE(pathBoundsIrreducibleZone(Lattice::square(a), highSymmetryPath(Lattice::square(a))));
    const Lattice oblique = Lattice::custom({Vec3(a, 0, 0), Vec3(0.3 * a, 0.8 * a, 0)}).value();
    EXPECT_FALSE(pathBoundsIrreducibleZone(oblique, highSymmetryPath(oblique)));

    // A custom path, through JSON.
    ReciprocalPath custom;
    custom.pointsPerSegment = 5;
    custom.nodes = {{"G", Vec3(0, 0, 0)}, {"Q", Vec3(0.25, 0.1, 0)}, {"X", Vec3(0.5, 0, 0)}};
    ASSERT_TRUE(custom.validate(Lattice::square(a)).ok());
    const auto back = ReciprocalPath::fromJson(custom.toJson());
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().toJson(), custom.toJson());
    EXPECT_FALSE(pathBoundsIrreducibleZone(Lattice::square(a), custom));
    custom.nodes[1].reduced.z() = 0.2;  // a square lattice has no third translation
    EXPECT_FALSE(custom.validate(Lattice::square(a)).ok());
    custom.nodes = {{"G", Vec3::Zero()}};
    EXPECT_FALSE(custom.validate(Lattice::square(a)).ok());
    custom.nodes = {{"G", Vec3::Zero()}, {"G2", Vec3::Zero()}};
    EXPECT_FALSE(custom.validate(Lattice::square(a)).ok());
    EXPECT_FALSE(ReciprocalPath::fromJson(nlohmann::json::array()));
    // The zone grid covers the cell of the reciprocal lattice once.
    EXPECT_EQ(zoneGrid(Lattice::square(a), 6).size(), 36u);
    EXPECT_EQ(zoneGrid(Lattice::chain(a), 6).size(), 6u);
}

TEST(Dispersion, GapsOfLumpedLatticesFollowTheirClosedForms)
{
    // Monatomic chain: f = (1/pi) sqrt(k/m) |sin(q a / 2)|: one band, no gap.
    const double a = 0.01, k = 2000.0, m = 0.01, M = 0.03;
    const Lattice chain = Lattice::chain(a);
    const BandStructure mono = fromRelation(chain, 1, [&](const Vec3& q) {
        return std::vector<double>{std::sqrt(k / m) / kPi * std::abs(std::sin(0.5 * q.x() * a))};
    });
    EXPECT_TRUE(findBandGaps(mono).empty());
    // Diatomic chain (period a): w^2 = k (1/m + 1/M) -+ k sqrt((1/m + 1/M)^2 - 4 sin^2(q a / 2) / (m M)).
    // The gap lies between sqrt(2k/M) and sqrt(2k/m) at the zone edge.
    const BandStructure di = fromRelation(chain, 2, [&](const Vec3& q) {
        const double s = std::sin(0.5 * q.x() * a), sum = 1.0 / m + 1.0 / M, root = std::sqrt(sum * sum - 4.0 * s * s / (m * M));
        return std::vector<double>{std::sqrt(k * (sum - root)) / (2.0 * kPi), std::sqrt(k * (sum + root)) / (2.0 * kPi)};
    });
    const std::vector<BandGap> gaps = findBandGaps(di);
    ASSERT_EQ(gaps.size(), 1u);
    const BandGap& g = gaps[0];
    EXPECT_NEAR(g.lowerEdge, std::sqrt(2.0 * k / M) / (2.0 * kPi), 1e-9);
    EXPECT_NEAR(g.upperEdge, std::sqrt(2.0 * k / m) / (2.0 * kPi), 1e-9);
    EXPECT_NEAR(g.width(), g.upperEdge - g.lowerEdge, 1e-12);
    EXPECT_NEAR(g.relativeWidth(), g.width() / (0.5 * (g.upperEdge + g.lowerEdge)), 1e-12);
    EXPECT_EQ(g.lowerBand, 0);
    EXPECT_EQ(g.lowerEdgeLabel, "X");
    EXPECT_EQ(g.upperEdgeLabel, "X");
    EXPECT_EQ(g.extent, "complete on the path");
    EXPECT_TRUE(partialGaps(di).empty());  // the directional gap is the whole gap in one dimension
    // Equal masses: the gap closes and none is reported.
    const BandStructure equal = fromRelation(chain, 2, [&](const Vec3& q) {
        const double s = std::sin(0.5 * q.x() * a), sum = 2.0 / m, root = std::sqrt(sum * sum - 4.0 * s * s / (m * m));
        return std::vector<double>{std::sqrt(k * (sum - root)) / (2.0 * kPi), std::sqrt(k * (sum + root)) / (2.0 * kPi)};
    });
    EXPECT_TRUE(findBandGaps(equal).empty());
    const nlohmann::json j = g.toJson();
    EXPECT_EQ(j["extent"], "complete on the path");
    EXPECT_NEAR(j["width"].get<double>(), g.width(), 1e-12);
}

TEST(AcousticBloch, HomogeneousCellGivesTheEmptyLatticeExactlyAndNoGap)
{
    // One fluid: f = c |k + G| / (2 pi) for the reciprocal vectors G, whatever the lattice.
    for (const Lattice& lattice : {Lattice::square(0.02), Lattice::triangular(0.02), Lattice::rectangular(0.02, 0.031), Lattice::chain(0.05)}) {
        UnitCell cell;
        cell.lattice = lattice;
        cell.matrixMaterialId = "air";
        BlochOptions options;
        options.harmonics = 3;
        options.bands = 6;
        options.samplesPerAxis = 64;
        const auto bands = acousticBandStructure(cell, materials(), highSymmetryPath(lattice, 6), options);
        ASSERT_TRUE(bands) << bands.message();
        const std::vector<Vec3> k = bands.value().path.wavevectors(lattice);
        const auto b = lattice.reciprocal();
        for (size_t p = 0; p < k.size(); ++p) {
            std::vector<double> expected;
            for (int m1 = -3; m1 <= 3; ++m1)
                for (int m2 = (lattice.dimensions > 1 ? -3 : 0); m2 <= (lattice.dimensions > 1 ? 3 : 0); ++m2)
                    expected.push_back(343.0 * (k[p] + m1 * b[0] + m2 * b[1]).norm() / (2.0 * kPi));
            std::sort(expected.begin(), expected.end());
            for (size_t n = 0; n < 6; ++n)
                EXPECT_NEAR(bands.value().frequencies[n][p], expected[n], 1e-6 * expected[n] + 0.01) << toString(lattice.kind) << " band " << n << " point " << p;
        }
        EXPECT_TRUE(findBandGaps(bands.value()).empty()) << toString(lattice.kind);
        EXPECT_EQ(bands.value().fidelity, "modal model");
        EXPECT_LT(bands.value().convergence, 1e-9);
    }
}

TEST(AcousticBloch, LayeredCellFollowsTheClosedFormDispersionRelation)
{
    // 30 mm of air and 10 mm of a heavy, slow gas: the band edges are the roots of |cos(q a)| = 1 of the
    // layered relation (acoustics/LayeredAcoustics.h), computed there by transfer matrices.
    const UnitCell cell = layeredCell(0.03, 0.01, "air", "heavy");
    const std::vector<AcousticLayer> layers{{0.03, 1.2, 343.0, 0.0}, {0.01, 4.8, 200.0, 0.0}};
    const auto stops = layeredStopBands(layers, 9000.0);
    ASSERT_GE(stops.size(), 2u);
    BlochOptions options;
    options.harmonics = 20;
    options.bands = 4;
    const auto bands = acousticBandStructure(cell, materials(), highSymmetryPath(cell.lattice, 32), options);
    ASSERT_TRUE(bands) << bands.message();
    const BandStructure& b = bands.value();
    const std::vector<BandGap> gaps = findBandGaps(b);
    ASSERT_GE(gaps.size(), 2u);
    for (size_t n = 0; n < 2; ++n) {
        EXPECT_NEAR(gaps[n].lowerEdge, stops[n].first, 2e-4 * stops[n].first) << n;
        EXPECT_NEAR(gaps[n].upperEdge, stops[n].second, 2e-4 * stops[n].second) << n;
    }
    EXPECT_EQ(gaps[0].lowerEdgeLabel, "X");  // the first gap opens at the zone edge, the second at the centre
    EXPECT_EQ(gaps[1].lowerEdgeLabel, "G");
    EXPECT_LT(b.convergence, 1e-3);
    // Inside the bands every point satisfies the relation: cos(q a) equals its right-hand side.
    const std::vector<Vec3> k = b.path.wavevectors(cell.lattice);
    for (size_t p = 1; p + 1 < k.size(); p += 5)
        for (size_t n = 0; n < 3; ++n)
            EXPECT_NEAR(layeredBlochRhs(layers, b.frequencies[n][p]).real(), std::cos(k[p].x() * 0.04), 2e-3) << n << " " << p;
    // Long waves travel at sqrt(K_eff / rho_eff) with thickness-weighted density and compressibility.
    const double rho = (0.03 * 1.2 + 0.01 * 4.8) / 0.04, comp = (0.03 / (1.2 * 343.0 * 343.0) + 0.01 / (4.8 * 200.0 * 200.0)) / 0.04;
    const auto speed = longWaveSpeed(cell, materials(), Vec3::UnitX(), options);
    ASSERT_TRUE(speed) << speed.message();
    EXPECT_NEAR(speed.value(), std::sqrt(1.0 / (rho * comp)), 1e-3 * speed.value());
}

TEST(AcousticBloch, CylindersInAirConvergeFromAboveAndTheirLongWavesFollowTheMixingRule)
{
    const double a = 0.02, r = 0.006;
    const UnitCell cell = circularInclusionCell(Lattice::square(a), r, "air", "steel");
    BlochOptions options;
    options.bands = 4;
    options.convergence = false;
    ReciprocalPath path;
    path.pointsPerSegment = 1;
    path.nodes = {{"X", Vec3(0.5, 0, 0)}, {"M", Vec3(0.5, 0.5, 0)}};
    std::vector<double> previous;
    for (int harmonics : {3, 5, 8}) {
        options.harmonics = harmonics;
        const auto bands = acousticBandStructure(cell, materials(), path, options);
        ASSERT_TRUE(bands) << bands.message();
        std::vector<double> now;
        for (size_t n = 0; n < 4; ++n)
            for (size_t p = 0; p < 2; ++p)
                now.push_back(bands.value().frequencies[n][p]);
        // The Galerkin method bounds every frequency from above: a larger basis can only lower it.
        for (size_t i = 0; i < previous.size(); ++i) {
            EXPECT_LE(now[i], previous[i] * (1.0 + 1e-9)) << harmonics << " " << i;
            EXPECT_NEAR(now[i], previous[i], 2e-3 * previous[i]) << harmonics << " " << i;
        }
        previous = now;
    }
    // Independent reference values from the same equations solved with analytical Fourier coefficients
    // (2 f J1(G r) / (G r)) in another program: X: 6096.4, 10155.5 Hz; M: 10344.7 Hz (twice).
    EXPECT_NEAR(previous[0], 6096.4, 0.002 * 6096.4);
    EXPECT_NEAR(previous[2], 10155.5, 0.002 * 10155.5);
    EXPECT_NEAR(previous[1], 10344.7, 0.002 * 10344.7);
    EXPECT_NEAR(previous[3], 10344.7, 0.002 * 10344.7);

    // Quasi-static mixing for cylinders, waves across them: 1/K_eff = f/K1 + (1 - f)/K0 and
    // rho_eff = rho0 (rho1 (1 + f) + rho0 (1 - f)) / (rho1 (1 - f) + rho0 (1 + f)).
    options.harmonics = 7;
    const double f = kPi * r * r / (a * a), k0 = 1.2 * 343.0 * 343.0, k1 = 7800.0 * 5900.0 * 5900.0;
    const double keff = 1.0 / (f / k1 + (1.0 - f) / k0), rhoeff = 1.2 * (7800.0 * (1.0 + f) + 1.2 * (1.0 - f)) / (7800.0 * (1.0 - f) + 1.2 * (1.0 + f));
    for (const Vec3& direction : {Vec3(1, 0, 0), Vec3(1, 1, 0), Vec3(0.3, 0.9, 0)}) {  // isotropic for a square lattice of circles
        const auto speed = longWaveSpeed(cell, materials(), direction, options);
        ASSERT_TRUE(speed) << speed.message();
        EXPECT_NEAR(speed.value(), std::sqrt(keff / rhoeff), 3e-3 * speed.value());
    }
    // A rectangular lattice is not isotropic. Rods 14 mm apart along x form rows with 2 mm gaps, 30 mm apart
    // along y: long waves along the rows run in the channels between them, waves across the rows must pass
    // the narrow gaps and are slower (a larger effective density in that direction).
    const UnitCell rect = circularInclusionCell(Lattice::rectangular(0.014, 0.03), 0.006, "air", "steel");
    const double alongRows = longWaveSpeed(rect, materials(), Vec3(1, 0, 0), options).value();
    const double acrossRows = longWaveSpeed(rect, materials(), Vec3(0, 1, 0), options).value();
    EXPECT_LT(acrossRows, 0.9 * alongRows);
    EXPECT_LT(alongRows, 343.0);
}

TEST(AcousticBloch, CompleteAndDirectionalGapsAreToldApartAndHoldOverTheWholeZone)
{
    const double a = 0.02;
    BlochOptions options;
    options.harmonics = 6;
    options.bands = 5;
    // Rods of radius 0.4 a: a gap between the first and second band for every direction.
    const UnitCell dense = circularInclusionCell(Lattice::square(a), 0.008, "air", "steel");
    const auto bands = acousticBandStructure(dense, materials(), highSymmetryPath(dense.lattice, 16), options);
    ASSERT_TRUE(bands) << bands.message();
    const std::vector<BandGap> gaps = findBandGaps(bands.value());
    ASSERT_FALSE(gaps.empty());
    const BandGap& gap = gaps[0];
    EXPECT_EQ(gap.lowerBand, 0);
    // Reference (analytical coefficients, another program): band 1 peaks at M with 8588 Hz; band 2 starts at 11051 Hz at X.
    EXPECT_NEAR(gap.lowerEdge, 8588.0, 0.003 * 8588.0);
    EXPECT_NEAR(gap.upperEdge, 11051.0, 0.003 * 11051.0);
    EXPECT_EQ(gap.lowerEdgeLabel, "M");
    EXPECT_EQ(gap.extent, "complete on the path");
    EXPECT_NEAR(gap.relativeWidth(), (gap.upperEdge - gap.lowerEdge) / (0.5 * (gap.upperEdge + gap.lowerEdge)), 1e-12);
    EXPECT_GT(gap.relativeWidth(), 0.2);
    EXPECT_TRUE(pathBoundsIrreducibleZone(dense.lattice, bands.value().path));
    // The whole zone, not only the path: no state inside the gap anywhere.
    const auto prepared = BlochCell::create(dense, materials(), options);
    ASSERT_TRUE(prepared) << prepared.message();
    for (const Vec3& k : zoneGrid(dense.lattice, 9)) {
        const std::vector<double> f = prepared.value().frequencies(k, 2);
        EXPECT_LE(f[0], gap.lowerEdge * (1.0 + 1e-6));
        EXPECT_GE(f[1], gap.upperEdge * (1.0 - 1e-6));
    }
    // Along G-X alone the gap is wider: it starts at band 1's value at X.
    const std::vector<BandGap> alongX = findDirectionalGaps(bands.value(), 0);
    ASSERT_FALSE(alongX.empty());
    EXPECT_EQ(alongX[0].extent, "directional");
    EXPECT_EQ(alongX[0].segment, "G-X");
    EXPECT_NEAR(alongX[0].lowerEdge, 5172.0, 0.003 * 5172.0);
    EXPECT_LT(alongX[0].lowerEdge, gap.lowerEdge);

    // Thinner rods (0.3 a): waves along G-X are still stopped between 6096 and 10155 Hz, but along G-M the
    // first band reaches 10345 Hz: a directional gap only, and it is reported as such.
    const UnitCell sparse = circularInclusionCell(Lattice::square(a), 0.006, "air", "steel");
    const auto sparseBands = acousticBandStructure(sparse, materials(), highSymmetryPath(sparse.lattice, 16), options);
    ASSERT_TRUE(sparseBands) << sparseBands.message();
    for (const BandGap& g : findBandGaps(sparseBands.value()))
        EXPECT_NE(g.lowerBand, 0);
    const std::vector<BandGap> partial = partialGaps(sparseBands.value());
    bool found = false;
    for (const BandGap& g : partial)
        if (g.lowerBand == 0 && g.segment == "G-X") {
            found = true;
            EXPECT_NEAR(g.lowerEdge, 6096.0, 0.003 * 6096.0);
            EXPECT_NEAR(g.upperEdge, 10155.0, 0.003 * 10155.0);
        }
    EXPECT_TRUE(found);
}

TEST(AcousticBloch, WhatTheModelDoesNotHoldIsRefusedOrSaid)
{
    UnitCell cell = circularInclusionCell(Lattice::square(0.02), 0.006, "air", "steel");
    BlochOptions options;
    options.harmonics = 3;
    options.bands = 3;
    // Rigid bodies and lumped resonators are not fluids with finite properties.
    UnitCell rigid = cell;
    rigid.regions[0].treatment = "rigid";
    auto r = acousticBandStructure(rigid, materials(), {}, options);
    ASSERT_FALSE(r);
    EXPECT_NE(r.message().find("rigid"), std::string::npos);
    UnitCell resonant = cell;
    resonant.resonators.push_back({"r", "mass-spring", Vec3(0.01, 0.01, 0), {{"mass", 1e-3}, {"stiffness", 100.0}}});
    EXPECT_FALSE(acousticBandStructure(resonant, materials(), {}, options));
    UnitCell coated = cell;
    coated.interfaces.push_back({"i", "inclusion", "", "impedance", {{"impedance", 1e5}}, ""});
    EXPECT_FALSE(acousticBandStructure(coated, materials(), {}, options));
    UnitCell unknown = cell;
    unknown.regions[0].materialId = "mystery";
    EXPECT_FALSE(acousticBandStructure(unknown, materials(), {}, options));
    UnitCell wide = cell;
    wide.regions[0].shape.radius = 0.02;
    EXPECT_FALSE(acousticBandStructure(wide, materials(), {}, options));
    // Options.
    BlochOptions bad = options;
    bad.harmonics = 0;
    EXPECT_FALSE(acousticBandStructure(cell, materials(), {}, bad));
    bad = options;
    bad.bands = 50;  // more than the 49 plane waves
    EXPECT_FALSE(acousticBandStructure(cell, materials(), {}, bad));
    bad = options;
    bad.samplesPerAxis = 16;
    EXPECT_FALSE(acousticBandStructure(cell, materials(), {}, bad));
    // Attenuation is ignored, and the result says so; the default path is the lattice's own.
    UnitCell lossy = cell;
    lossy.matrixMaterialId = "lossy";
    r = acousticBandStructure(lossy, materials(), {}, options);
    ASSERT_TRUE(r) << r.message();
    ASSERT_FALSE(r.value().warnings.empty());
    EXPECT_NE(r.value().warnings[0].find("attenuation is ignored"), std::string::npos);
    EXPECT_EQ(r.value().path.nodes.size(), 4u);
    EXPECT_GE(r.value().assumptions.size(), 3u);
    // Light inclusions in a heavy fluid converge slowly: said in the result.
    const UnitCell bubbles = circularInclusionCell(Lattice::square(0.02), 0.006, "water", "air");
    r = acousticBandStructure(bubbles, materials(), {}, options);
    ASSERT_TRUE(r) << r.message();
    bool said = false;
    for (const std::string& w : r.value().warnings)
        said = said || w.find("converges slowly") != std::string::npos;
    EXPECT_TRUE(said);
    EXPECT_GT(r.value().convergence, 0.0);
}
