// Localization (RES-META-026, Prompt 31 section 5.6): the measures of concentration on maps with known
// answers (a Gaussian spot, a uniform map, two spots); the defect state of a sonic crystal with one rod
// removed, from the supercell of the plane-wave Bloch model - inside the gap, concentrated in the defect's
// cell, decaying into the crystal, coupled less to its neighbours as they move apart - and the same defect
// in a finite crystal rung in the full-wave solver, where it rings at the supercell's frequency and keeps
// its energy longer behind more cladding.
#include "acoustics/Localization.h"
#include "fdtd/CavityExperiment.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::acoustics;
using namespace resonant::metastructure;

namespace {

constexpr double kPi = std::numbers::pi;

StructureMaterial fluid(const std::string& id, double density, double speed)
{
    StructureMaterial m;
    m.id = id;
    m.name = id;
    m.density = density;
    m.soundSpeed = speed;
    return m;
}

StructureMaterials materials()
{
    StructureMaterials m;
    for (const StructureMaterial& s : {fluid("air", 1.2, 343.0), fluid("dense", 2000.0, 700.0)})
        m.byId.emplace(s.id, s);
    return m;
}

// The rods (radius 0.4 a) as a grid of cell size dx sees them: the cells whose centres lie inside the circle,
// outlined as a polygon. The full-wave grid and the plane-wave model then hold the same geometry.
UnitCell gridRods(double dx)
{
    const double a = 0.02, r = 0.008;
    const int m = static_cast<int>(std::lround(a / dx));
    std::vector<int> lo(static_cast<size_t>(m), -1), hi(static_cast<size_t>(m), -1);
    for (int j = 0; j < m; ++j)
        for (int i = 0; i < m; ++i) {
            const double x = (i + 0.5) * dx - 0.5 * a, y = (j + 0.5) * dx - 0.5 * a;
            if (x * x + y * y < r * r) {
                if (lo[static_cast<size_t>(j)] < 0)
                    lo[static_cast<size_t>(j)] = i;
                hi[static_cast<size_t>(j)] = i;
            }
        }
    std::vector<Vec3> outline;
    for (int j = 0; j < m; ++j)
        if (lo[static_cast<size_t>(j)] >= 0) {
            outline.emplace_back((hi[static_cast<size_t>(j)] + 1) * dx - 0.5 * a, j * dx - 0.5 * a, 0.0);
            outline.emplace_back((hi[static_cast<size_t>(j)] + 1) * dx - 0.5 * a, (j + 1) * dx - 0.5 * a, 0.0);
        }
    for (int j = m - 1; j >= 0; --j)
        if (lo[static_cast<size_t>(j)] >= 0) {
            outline.emplace_back(lo[static_cast<size_t>(j)] * dx - 0.5 * a, (j + 1) * dx - 0.5 * a, 0.0);
            outline.emplace_back(lo[static_cast<size_t>(j)] * dx - 0.5 * a, j * dx - 0.5 * a, 0.0);
        }
    UnitCell c;
    c.lattice = Lattice::square(a);
    c.matrixMaterialId = "air";
    CellRegion rod;
    rod.id = "rod";
    rod.shape.kind = ShapeKind::Polygon;
    rod.shape.centre = Vec3(0.5 * a, 0.5 * a, 0.0);
    rod.shape.vertices = outline;
    rod.materialId = "dense";
    c.regions.push_back(rod);
    return c;
}

fdtd::RingdownOptions ringdown(int n)
{
    // The crystal of n x n cells with its corner at (0.03, 0.03) m in a region 0.03 m wider on every side.
    fdtd::RingdownOptions o;
    o.minHz = 8700.0;
    o.maxHz = 10900.0;
    o.regionMax = Vec3(0.06 + n * 0.02, 0.06 + n * 0.02, 0.0);
    const double centre = 0.03 + n * 0.01;
    o.sourcePosition = Vec3(centre + 0.002, centre + 0.001, 0.0);
    o.probePosition = Vec3(centre - 0.003, centre + 0.0005, 0.0);
    o.cellSize = 1.25e-3;  // a / 16: the grid of gridRods
    o.background = fluid("air", 1.2, 343.0);
    o.duration = (n == 5 ? 60.0 : 100.0) / 8700.0;  // several decay times of each
    return o;
}

ScalarMap gaussian(int n, double dx, const Vec3& centre, double sigma)
{
    ScalarMap m;
    m.nx = m.ny = n;
    m.dx = dx;
    m.quantity = "test density";
    m.unit = "1";
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i)
            m.values.push_back(std::exp(-(m.centre(i, j) - centre).squaredNorm() / (2.0 * sigma * sigma)));
    return m;
}

}  // namespace

TEST(Localization, AGaussianSpotHasItsClosedFormMeasures)
{
    // w = exp(-r^2 / (2 sigma^2)): the half-peak region is the disc r < sigma sqrt(2 ln 2), holding half of
    // the integral; PR = (integral w)^2 / (S integral w^2) = 4 pi sigma^2 / S. Sampled 10 cells per sigma.
    const double sigma = 0.01, dx = 0.001;
    const ScalarMap map = gaussian(200, dx, Vec3(0.1003, 0.0998, 0.0), sigma);
    const auto m = localization(map);
    ASSERT_TRUE(m) << m.message();
    EXPECT_NEAR(m.value().equivalentRadius / (sigma * std::sqrt(2.0 * std::log(2.0))), 1.0, 0.01);
    EXPECT_NEAR(m.value().regionShare, 0.5, 0.01);
    EXPECT_NEAR(m.value().participation, 4.0 * kPi * sigma * sigma / m.value().mapArea, 1e-4);
    EXPECT_NEAR(m.value().centroid.x(), 0.1003, 2e-4);
    EXPECT_NEAR(m.value().centroid.y(), 0.0998, 2e-4);
    EXPECT_NEAR(m.value().peak, 1.0, 1e-2);
    // A tenth of the peak: r < sigma sqrt(2 ln 10), holding 90 %.
    const auto tenth = localization(map, 0.1);
    ASSERT_TRUE(tenth) << tenth.message();
    EXPECT_NEAR(tenth.value().equivalentRadius / (sigma * std::sqrt(2.0 * std::log(10.0))), 1.0, 0.01);
    EXPECT_NEAR(tenth.value().regionShare, 0.9, 0.01);
}

TEST(Localization, AUniformMapIsNotLocalizedAndTwoSpotsAreTwoRegions)
{
    ScalarMap flat;
    flat.nx = flat.ny = 20;
    flat.dx = 0.01;
    flat.values.assign(400, 3.0);
    const auto f = localization(flat);
    ASSERT_TRUE(f) << f.message();
    EXPECT_NEAR(f.value().participation, 1.0, 1e-12);
    EXPECT_EQ(f.value().regionCells, 400u);
    EXPECT_NEAR(f.value().regionShare, 1.0, 1e-12);
    // Two separate spots, one twice as high: the region is the higher spot's alone.
    ScalarMap two = gaussian(200, 0.001, Vec3(0.05, 0.1, 0.0), 0.008);
    const ScalarMap other = gaussian(200, 0.001, Vec3(0.15, 0.1, 0.0), 0.008);
    for (size_t c = 0; c < two.values.size(); ++c)
        two.values[c] = 2.0 * two.values[c] + other.values[c];
    const auto t = localization(two, 0.4);
    ASSERT_TRUE(t) << t.message();
    EXPECT_NEAR(t.value().centroid.x(), 0.05, 1e-3);
    EXPECT_NEAR(t.value().regionShare, 2.0 / 3.0 * (1.0 - 0.4), 0.02);  // the higher spot's share above 0.4 of its peak
    // Refusals: no density, a negative value, a level outside (0, 1).
    ScalarMap zero = flat;
    zero.values.assign(400, 0.0);
    EXPECT_FALSE(localization(zero));
    ScalarMap negative = flat;
    negative.values[7] = -1.0;
    EXPECT_FALSE(localization(negative));
    EXPECT_FALSE(localization(flat, 1.0));
}

TEST(Localization, ARemovedRodHoldsAStateInsideTheGapThatDecaysIntoTheCrystal)
{
    const UnitCell rods = gridRods(1.25e-3);
    DefectOptions options;
    options.cells = 3;
    const auto near = defectStates(rods, materials(), options);  // 3 harmonics per cell
    ASSERT_TRUE(near) << near.message();
    options.cells = 5;
    options.harmonics = 2;  // 21 x 21 plane waves; 3 would be 31 x 31
    const auto far = defectStates(rods, materials(), options);
    ASSERT_TRUE(far) << far.message();
    ASSERT_EQ(far.value().states.size(), 1u);
    const DefectState& d = far.value().states.front();
    EXPECT_GT(d.frequencyHz, far.value().gapLowerHz);
    EXPECT_LT(d.frequencyHz, far.value().gapUpperHz);
    // Concentrated: the emptied cell (a 25th of the supercell) holds a sixth of |p|^2 (0.175 measured), the
    // outer ring of cells 6 % of the defect cell's mean density, and the half-peak region is smaller than a
    // cell.
    EXPECT_GT(d.defectCellShare, 3.0 * d.cellArea);
    EXPECT_LT(d.edgeRatio, 0.1);
    EXPECT_LT(d.measures.equivalentRadius, 0.5 * 0.02);
    EXPECT_LT(d.measures.participation, 0.3);
    // Neighbouring defects couple through the crystal between them: 869 Hz of spread across the supercell's
    // wavevectors with two cells between them, 164 Hz with four.
    ASSERT_EQ(near.value().states.size(), 1u);
    EXPECT_GT(near.value().states.front().spreadHz, 3.0 * d.spreadHz);
    // 3 against 2 harmonics per cell at n = 3: 0.2 % measured. The plane-wave frequencies are upper bounds
    // that fall slowly for these heavy rods (0.7 % from 2 to 5 harmonics at n = 3).
    EXPECT_GE(near.value().convergence, 0.0);
    EXPECT_LT(near.value().convergence, 0.01);
    EXPECT_FALSE(far.value().toJson()["states"].empty());
    // A crystal without a complete gap, and shapes the supercell does not build, are refused.
    EXPECT_FALSE(defectStates(circularInclusionCell(Lattice::square(0.02), 0.003, "air", "dense"), materials()));
    EXPECT_FALSE(pointDefectSupercell(circularInclusionCell(Lattice::triangular(0.02), 0.006, "air", "dense"), 5));
    EXPECT_FALSE(pointDefectSupercell(rods, 4));
}

TEST(Localization, TheDefectRingsInAFiniteCrystalAndKeepsItsEnergyLongerBehindMoreCladding)
{
    const UnitCell rods = gridRods(1.25e-3);
    DefectOptions options;
    options.cells = 5;
    options.harmonics = 2;
    options.convergence = false;
    const auto supercell = defectStates(rods, materials(), options);
    ASSERT_TRUE(supercell) << supercell.message();
    ASSERT_EQ(supercell.value().states.size(), 1u);
    const double modal = supercell.value().states.front().frequencyHz;
    std::vector<double> quality;
    for (int n : {5, 7}) {
        Assembly crystal;
        crystal.cell = pointDefectSupercell(rods, n).value();
        crystal.origin = Vec3(0.03, 0.03, 0.0);
        const auto ring = fdtd::cavityRingdown(crystal, materials(), ringdown(n));
        ASSERT_TRUE(ring) << ring.message();
        // The strongest resonance at the probe is the defect's.
        const auto strongest = std::max_element(ring.value().resonances.begin(), ring.value().resonances.end(),
                                                [](const dsp::IdentifiedResonance& x, const dsp::IdentifiedResonance& y) { return x.amplitude < y.amplitude; });
        ASSERT_NE(strongest, ring.value().resonances.end());
        EXPECT_GT(strongest->frequencyHz, supercell.value().gapLowerHz);
        EXPECT_LT(strongest->frequencyHz, supercell.value().gapUpperHz);
        // The same state in two formulations on the same geometry. The full-wave frequency rises by 1.2 % when
        // the grid is halved; the plane-wave one is an upper bound falling slowly with the truncation. At
        // these resolutions they lie 5 % apart (measured 4.96 %), the full-wave one below.
        EXPECT_LT(strongest->frequencyHz, modal);
        EXPECT_GT(strongest->frequencyHz, 0.94 * modal);
        quality.push_back(strongest->quality);
    }
    // One more row of cladding around the defect: its energy leaks out more slowly (Q 38 and 186 measured).
    EXPECT_GT(quality[1], 3.0 * quality[0]);

    // What the experiment cannot do is refused.
    fdtd::RingdownOptions bad = ringdown(5);
    bad.maxHz = bad.minHz;
    Assembly crystal;
    crystal.cell = pointDefectSupercell(rods, 5).value();
    crystal.origin = Vec3(0.03, 0.03, 0.0);
    EXPECT_FALSE(fdtd::cavityRingdown(crystal, materials(), bad));
    bad = ringdown(5);
    bad.sourcePosition = Vec3(-0.01, 0.04, 0.0);  // outside the computed region
    EXPECT_FALSE(fdtd::cavityRingdown(crystal, materials(), bad));
    bad = ringdown(5);
    bad.probePosition = Vec3(1.0, 1.0, 0.0);
    EXPECT_FALSE(fdtd::cavityRingdown(crystal, materials(), bad));
}
