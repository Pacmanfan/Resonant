// Waves through finite engineered structures (RES-META-023): reflection and transmission of a finite
// periodic stack from the full-wave experiment against the transfer matrices; what an attenuating layer
// absorbs; a finite sonic crystal stopping waves where the Bloch analysis of its cell has no state and
// passing them where it has; the depth of the stop band growing with the number of cells; a resonator array;
// reflected, transmitted and remaining power kept apart; refusals.
#include "acoustics/BlochAcoustics.h"
#include "acoustics/LayeredAcoustics.h"
#include "fdtd/StructureExperiment.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::metastructure;
using namespace resonant::acoustics;

namespace {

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
    // "dense": heavy rods with a modest speed of sound, so that the time step stays that of the air (a rod
    // 3400 times the impedance of air is rigid for it either way).
    for (const StructureMaterial& s : {fluid("air", 1.2, 343.0), fluid("heavy", 4.8, 200.0), fluid("dense", 2000.0, 700.0), fluid("foam", 2.4, 300.0, 6.0)})
        m.byId.emplace(s.id, s);
    return m;
}

fdtd::PlaneWaveOptions options(std::vector<double> frequencies, double maxFrequency = 0.0)
{
    fdtd::PlaneWaveOptions o;
    o.frequenciesHz = std::move(frequencies);
    o.maxFrequencyHz = maxFrequency;
    o.background = fluid("air", 1.2, 343.0);
    return o;
}

}  // namespace

TEST(StructurePropagation, AFinitePeriodicStackReflectsAndTransmitsAsItsTransferMatrices)
{
    // Six cells of 30 mm air and 10 mm heavy gas: pass bands and the first stop band (2737 to 4456 Hz).
    Assembly s;
    s.cell = layeredCell(0.03, 0.01, "air", "heavy");
    s.counts = {6, 1, 1};
    const std::vector<double> f{800.0, 1500.0, 2200.0, 3000.0, 3600.0, 4200.0, 5000.0, 5600.0};
    fdtd::PlaneWaveOptions o = options(f, 6000.0);
    o.cellSize = 1e-3;  // the layers fall on whole cells
    const auto measured = fdtd::planeWaveResponse(s, materials(), o);
    ASSERT_TRUE(measured) << measured.message();
    const fdtd::PlaneWaveSpectrum& m = measured.value();
    std::vector<AcousticLayer> layers;
    for (int n = 0; n < 6; ++n) {
        layers.push_back({0.03, 1.2, 343.0, 0.0});
        layers.push_back({0.01, 4.8, 200.0, 0.0});
    }
    const AcousticHalfSpace air{1.2, 343.0};
    for (size_t n = 0; n < f.size(); ++n) {
        const LayeredResponse expected = layeredResponse(layers, air, air, f[n]);
        EXPECT_NEAR(m.transmittedPower[n], expected.transmittedPower, 0.02) << f[n];
        EXPECT_NEAR(m.reflectedPower[n], expected.reflectedPower, 0.02) << f[n];
        // Nothing absorbs: what is not transmitted is reflected.
        EXPECT_NEAR(m.remainder[n], 0.0, 0.02) << f[n];
    }
    // Inside the stop band the stack reflects almost everything; this is reflection, not absorption.
    EXPECT_LT(m.transmittedPower[4], 1e-3);
    EXPECT_GT(m.reflectedPower[4], 0.98);
    EXPECT_TRUE(m.mirrorWalls);
    EXPECT_EQ(m.crossModeCutoffHz, 0.0);
    EXPECT_LT(m.residualEnergyFraction, 1e-3);
    EXPECT_EQ(m.grid.cellsByMaterial.at("heavy"), 6u * 10u * 2u);
    EXPECT_GE(m.assumptions.size(), 3u);
    EXPECT_EQ(m.toJson()["transmittedPower"].size(), f.size());
}

TEST(StructurePropagation, AnAttenuatingLayerAbsorbsWhatTheLayeredModelSaysAndItIsReportedAsTheRemainder)
{
    // 60 mm of a lossy foam (6 Np/m) between air: reflected, transmitted and absorbed parts kept apart.
    Assembly s;
    s.cell.lattice = Lattice::chain(0.06);
    s.cell.matrixMaterialId = "foam";
    s.counts = {1, 1, 1};
    const std::vector<double> f{1500.0, 2500.0, 3500.0};
    fdtd::PlaneWaveOptions o = options(f, 4000.0);
    o.cellSize = 1e-3;
    const auto measured = fdtd::planeWaveResponse(s, materials(), o);
    ASSERT_TRUE(measured) << measured.message();
    const AcousticHalfSpace air{1.2, 343.0};
    for (size_t n = 0; n < f.size(); ++n) {
        const LayeredResponse expected = layeredResponse({{0.06, 2.4, 300.0, 6.0}}, air, air, f[n]);
        EXPECT_GT(expected.absorbedPower, 0.3);
        EXPECT_NEAR(measured.value().transmittedPower[n], expected.transmittedPower, 0.02) << f[n];
        EXPECT_NEAR(measured.value().reflectedPower[n], expected.reflectedPower, 0.02) << f[n];
        EXPECT_NEAR(measured.value().remainder[n], expected.absorbedPower, 0.03) << f[n];
    }
}

TEST(StructurePropagation, AFiniteSonicCrystalStopsWavesWhereItsCellHasNoBlochState)
{
    // Rods of radius 0.4 a (a = 20 mm) in air, a slab five cells thick, repeated across the duct by its walls.
    // The Bloch analysis of the cell (another formulation: an eigenproblem of the infinite crystal) gives the
    // band along G-X: the first band ends near 5.2 kHz and the second starts near 11 kHz.
    const double a = 0.02;
    Assembly s;
    s.cell = circularInclusionCell(Lattice::square(a), 0.008, "air", "dense");
    s.counts = {5, 1, 1};
    BlochOptions bloch;
    bloch.harmonics = 6;
    bloch.bands = 3;
    const auto bands = acousticBandStructure(s.cell, materials(), highSymmetryPath(s.cell.lattice, 12), bloch);
    ASSERT_TRUE(bands) << bands.message();
    const std::vector<BandGap> alongX = findDirectionalGaps(bands.value(), 0);
    ASSERT_FALSE(alongX.empty());
    const double lower = alongX[0].lowerEdge, upper = alongX[0].upperEdge;
    EXPECT_NEAR(lower, 5172.0, 60.0);   // the values for steel rods; these rods are as good as rigid too
    EXPECT_NEAR(upper, 11051.0, 120.0);

    // Eight frequencies inside the first band, then three inside the gap.
    std::vector<double> f{800.0, 1300.0, 1800.0, 2300.0, 2800.0, 3300.0, 3800.0, 4300.0};
    const size_t passCount = f.size();
    for (double g : {0.5 * (lower + upper) - 1500.0, 0.5 * (lower + upper), 0.5 * (lower + upper) + 1000.0})
        f.push_back(g);
    fdtd::PlaneWaveOptions o = options(f, 10000.0);
    o.pointsPerWavelength = 20.0;
    const auto measured = fdtd::planeWaveResponse(s, materials(), o);
    ASSERT_TRUE(measured) << measured.message();
    const fdtd::PlaneWaveSpectrum& m = measured.value();
    EXPECT_TRUE(m.mirrorWalls);  // the walls are mirror planes of the rods: the slab is infinitely wide
    EXPECT_NEAR(m.crossModeCutoffHz, 343.0 / (2.0 * a), 1e-6);
    // In the first band the slab transmits, with the ripples of a finite slab between two fluids (it passes
    // fully where a whole number of half Bloch wavelengths fits its thickness); in the gap it does not.
    double best = 0.0, least = 1.0;
    for (size_t n = 0; n < passCount; ++n) {
        best = std::max(best, m.transmittedPower[n]);
        least = std::min(least, m.transmittedPower[n]);
        EXPECT_NEAR(m.remainder[n], 0.0, 0.03) << f[n];  // lossless: what is not transmitted is reflected
    }
    EXPECT_GT(best, 0.8);
    EXPECT_GT(least, 0.1);
    for (size_t n = passCount; n < f.size(); ++n) {
        EXPECT_LT(m.transmittedPower[n], 0.01) << f[n];
        // Below the cut-off of the first cross mode everything not transmitted is in the reflected plane wave.
        if (f[n] < m.crossModeCutoffHz) {
            EXPECT_GT(m.reflectedPower[n], 0.97) << f[n];
        }
    }

    // The stop band deepens with the number of cells: it is an interference effect of the periodic structure.
    Assembly thin = s;
    thin.counts = {2, 1, 1};
    const auto thinner = fdtd::planeWaveResponse(thin, materials(), o);
    ASSERT_TRUE(thinner) << thinner.message();
    const size_t mid = passCount + 1;
    EXPECT_GT(thinner.value().transmittedPower[mid], 10.0 * m.transmittedPower[mid]);
    EXPECT_LT(thinner.value().transmittedPower[mid], 0.2);
    // The same rods as rigid bodies (the solver's own rigid cells) behave alike.
    Assembly rigid = s;
    rigid.cell.regions[0].treatment = "rigid";
    const auto hard = fdtd::planeWaveResponse(rigid, materials(), o);
    ASSERT_TRUE(hard) << hard.message();
    EXPECT_GT(hard.value().grid.rigidCells, 0u);
    EXPECT_NEAR(hard.value().transmittedPower[0], m.transmittedPower[0], 0.03);
    EXPECT_LT(hard.value().transmittedPower[mid], 0.01);
}

TEST(StructurePropagation, ResonatorsOfTheCellsActInTheExperiment)
{
    // Four cells of duct, each with a Helmholtz resonator from the cell's description (f0 = 995 Hz).
    Assembly s;
    s.cell.lattice = Lattice::chain(0.06);
    s.cell.matrixMaterialId = "air";
    s.cell.thickness = 0.02;
    s.cell.resonators.push_back({"h", "helmholtz", Vec3(0.031, 0, 0), {{"cavityVolume", 2e-6}, {"neckArea", 4e-6}, {"neckLength", 0.006}, {"lossFactor", 0.03}}});
    s.counts = {4, 1, 1};
    const double f0 = 343.0 / (2.0 * std::numbers::pi) * std::sqrt(4e-6 / (2e-6 * 0.006));
    const std::vector<double> f{0.5 * f0, f0, 2.0 * f0};
    fdtd::PlaneWaveOptions o = options(f, 2500.0);
    o.cellSize = 2e-3;
    const auto measured = fdtd::planeWaveResponse(s, materials(), o);
    ASSERT_TRUE(measured) << measured.message();
    EXPECT_EQ(measured.value().resonators, 4u);
    EXPECT_GT(measured.value().transmittedPower[0], 0.5);
    EXPECT_LT(measured.value().transmittedPower[1], 0.02);
    EXPECT_GT(measured.value().transmittedPower[2], 0.8);
    // Without the coupling the same duct is empty and transmits everything: the dip is the resonators'.
    o.coupleResonators = false;
    const auto uncoupled = fdtd::planeWaveResponse(s, materials(), o);
    ASSERT_TRUE(uncoupled) << uncoupled.message();
    EXPECT_EQ(uncoupled.value().resonators, 0u);
    EXPECT_NEAR(uncoupled.value().transmittedPower[1], 1.0, 0.01);
    bool listed = false;
    for (const std::string& n : uncoupled.value().grid.notRepresented)
        listed = listed || n.find("embedded lumped resonators") == 0;
    EXPECT_TRUE(listed);
}

TEST(StructurePropagation, WhatTheExperimentCannotRepresentIsRefused)
{
    Assembly s;
    s.cell = circularInclusionCell(Lattice::square(0.02), 0.006, "air", "dense");
    s.counts = {3, 1, 1};
    EXPECT_FALSE(fdtd::planeWaveResponse(s, materials(), options({})));
    EXPECT_FALSE(fdtd::planeWaveResponse(s, materials(), options({-5.0})));
    fdtd::PlaneWaveOptions coarse = options({4000.0});
    coarse.cellSize = 0.02;  // 4 cells per wavelength
    auto r = fdtd::planeWaveResponse(s, materials(), coarse);
    ASSERT_FALSE(r);
    EXPECT_NE(r.message().find("cells per wavelength"), std::string::npos);
    fdtd::PlaneWaveOptions below = options({4000.0}, 2000.0);
    EXPECT_FALSE(fdtd::planeWaveResponse(s, materials(), below));
    fdtd::PlaneWaveOptions noMedium = options({4000.0});
    noMedium.background = StructureMaterial{};
    EXPECT_FALSE(fdtd::planeWaveResponse(s, materials(), noMedium));
    // A triangular lattice's cells do not end on a flat wall.
    Assembly tri = s;
    tri.cell = circularInclusionCell(Lattice::triangular(0.02), 0.006, "air", "dense");
    r = fdtd::planeWaveResponse(tri, materials(), options({4000.0}));
    ASSERT_FALSE(r);
    EXPECT_NE(r.message().find("along x and y"), std::string::npos);
    // An unresolved material.
    Assembly unknown = s;
    unknown.cell.regions[0].materialId = "mystery";
    EXPECT_FALSE(fdtd::planeWaveResponse(unknown, materials(), options({4000.0})));
    // A cell that is not mirror-symmetric across the duct: said, not hidden.
    Assembly skew = s;
    skew.cell.regions[0].shape.centre += Vec3(0.0, 0.002, 0.0);
    r = fdtd::planeWaveResponse(skew, materials(), options({3000.0}, 4000.0));
    ASSERT_TRUE(r) << r.message();
    EXPECT_FALSE(r.value().mirrorWalls);
}
