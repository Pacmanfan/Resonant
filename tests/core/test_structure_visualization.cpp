// Engineered wave structures in the visualization engine (RES-META-030, Prompt 31 Part VIII): the datasets of
// a focusing experiment checked on a plane wave, whose pressure, energy density, intensity, wavefronts and
// fluid displacement are closed forms, and consumed by the engine's own glyphs and contours; the tracers are
// tracers and say so; the gain is the comparison with the reference run; a Bloch mode on its cell.
#include "coupling/EngineeredStructureVisualization.h"
#include "visualization/Contours.h"
#include "visualization/Glyphs.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::coupling;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kRho = 1.2, kC = 343.0, kF = 2000.0, kP = 2.0;

// An outgoing plane wave P exp(-j k x) (e^{jwt}) on 96 x 24 cells of 1/32 wavelength, with a reference run that
// holds half its energy density everywhere (as if a structure had doubled it).
std::shared_ptr<fdtd::FocusResult> planeWave()
{
    auto r = std::make_shared<fdtd::FocusResult>();
    const double wavelength = kC / kF, k = 2.0 * kPi / wavelength;
    r->nx = 96;
    r->ny = 24;
    r->dx = wavelength / 32.0;
    r->origin = Vec3(0.1, -0.05, 0.0);
    r->frequencyHz = kF;
    const size_t cells = static_cast<size_t>(r->nx) * static_cast<size_t>(r->ny);
    r->fluids.density.assign(cells, kRho);
    r->fluids.bulkModulus.assign(cells, kRho * kC * kC);
    for (int j = 0; j < r->ny; ++j)
        for (int i = 0; i < r->nx; ++i)
            r->field.push_back(std::polar(kP, -k * (r->origin.x() + (i + 0.5) * r->dx)));
    r->energy = acoustics::energyDensityMap(r->nx, r->ny, r->dx, r->origin, r->field, r->fluids, kF).value();
    r->hasReference = true;
    r->referenceField = r->field;
    r->referenceFluids = r->fluids;
    r->referenceEnergy = r->energy;
    for (double& w : r->referenceEnergy.values)
        w *= 0.5;
    r->materialMap.assign(cells, 0);
    r->materialNames = {"air"};
    r->assumptions = {"a plane wave written for the test, not a run"};
    return r;
}

}  // namespace

TEST(StructureVisualization, APlaneWavesDatasetsHoldItsClosedForms)
{
    const auto r = planeWave();
    const auto pressure = focusPressureDataset(r);
    ASSERT_TRUE(pressure) << pressure.message();
    EXPECT_TRUE(pressure.value().complex);
    EXPECT_EQ(pressure.value().metadata.time.kind, visualization::TimeKind::Harmonic);
    EXPECT_EQ(pressure.value().metadata.time.frequencyHz, kF);
    EXPECT_GT(pressure.value().wrappedViews(), 0u);  // the solver's values, not a copy
    EXPECT_EQ(pressure.value().value(0, 17), r->field[17]);

    // w = |P|^2 / (2 rho c^2) and I = |P|^2 / (2 rho c) along +x; central differences err by (k dx)^2 / 6 = 0.6 %.
    const auto energy = focusEnergyDataset(r);
    ASSERT_TRUE(energy) << energy.message();
    EXPECT_NEAR(energy.value().real(0, 500) / (kP * kP / (2.0 * kRho * kC * kC)), 1.0, 0.01);
    const auto intensity = focusIntensityDataset(r);
    ASSERT_TRUE(intensity) << intensity.message();
    EXPECT_EQ(intensity.value().layout.rank, 1);
    EXPECT_NEAR(intensity.value().real(0, 500, 0) / (kP * kP / (2.0 * kRho * kC)), 1.0, 0.01);
    EXPECT_NEAR(intensity.value().real(0, 500, 1), 0.0, 1e-9);
    // The engine's glyphs take the intensity as they take any vector field: every arrow points along +x.
    const auto glyphs = visualization::vectorGlyphs(intensity.value(), 0);
    ASSERT_TRUE(glyphs) << glyphs.message();
    ASSERT_FALSE(glyphs.value().glyphs.empty());
    EXPECT_EQ(glyphs.value().unit, "W/m^2");

    // Animated propagation: Re(P e^{j w t}) over one period; at t = 0 its zero contours (the wavefronts) are
    // the lines where cos(k x) = 0, half a wavelength apart.
    const auto propagation = focusPropagationDataset(r, 12);
    ASSERT_TRUE(propagation) << propagation.message();
    EXPECT_EQ(propagation.value().frameCount(), 12u);
    EXPECT_NEAR(propagation.value().frames[3].time, 0.25 / kF, 1e-15);
    const auto fronts = visualization::contourLines(propagation.value(), 0, {0.0});
    ASSERT_TRUE(fronts) << fronts.message();
    ASSERT_EQ(fronts.value().lines.size(), 1u);
    ASSERT_FALSE(fronts.value().lines[0].segments.empty());
    const double wavelength = kC / kF, k = 2.0 * kPi / wavelength;
    for (const auto& segment : fronts.value().lines[0].segments)
        for (const Vec3& p : segment) {
            EXPECT_NEAR(std::cos(k * p.x()), 0.0, 0.01);
        }

    // The comparison with the reference run: twice the energy density everywhere.
    const auto gain = focusGainDataset(r);
    ASSERT_TRUE(gain) << gain.message();
    EXPECT_NEAR(gain.value().real(0, 300), 2.0, 1e-12);
    EXPECT_TRUE(gain.value().valid(300));
    const auto materials = focusMaterialDataset(r);
    ASSERT_TRUE(materials) << materials.message();
    EXPECT_EQ(materials.value().categories, std::vector<std::string>{"air"});
}

// REQ-CHAT-20261128-091 (Demonstration J, Scene 6): the energy density of a structure minus its reference geometry's,
// cell by cell. A plane wave of half the amplitude holds a quarter of the energy density: the difference is three quarters
// of the first's, everywhere; experiments on different grids or frequencies are not subtracted.
TEST(StructureVisualization, TheDifferenceOfTwoExperimentsIsCellByCellOnOneGrid)
{
    const auto a = planeWave();
    auto b = std::make_shared<fdtd::FocusResult>(*a);
    for (auto& p : b->field)
        p *= 0.5;
    for (double& w : b->energy.values)
        w *= 0.25;
    const auto d = focusEnergyDifferenceDataset(a, b);
    ASSERT_TRUE(d) << d.message();
    for (size_t cell : {size_t(0), size_t(300), a->field.size() - 1})
        EXPECT_NEAR(d.value().real(0, cell), 0.75 * a->energy.values[cell], 1e-12 * a->energy.values[cell]);
    EXPECT_EQ(d.value().metadata.quantity.unit, "J/m^3");
    // The other way round it is negative: a signed map.
    EXPECT_LT(focusEnergyDifferenceDataset(b, a).value().real(0, 300), 0.0);
    auto coarser = std::make_shared<fdtd::FocusResult>(*b);
    coarser->nx = 48;
    EXPECT_FALSE(focusEnergyDifferenceDataset(a, coarser));
    auto higher = std::make_shared<fdtd::FocusResult>(*b);
    higher->frequencyHz = 2.0 * kF;
    EXPECT_FALSE(focusEnergyDifferenceDataset(a, higher));
}

TEST(StructureVisualization, TracersShowTheFluidsDisplacementAndSayTheyAreTracers)
{
    const auto r = planeWave();
    TracerOptions options;
    options.stride = 8;
    options.frames = 8;
    const auto tracers = focusDisplacementTracers(r, options);
    ASSERT_TRUE(tracers) << tracers.message();
    EXPECT_FALSE(tracers.value().simulated);
    EXPECT_NE(tracerLegend(tracers.value()).find("do not carry or represent the acoustic energy"), std::string::npos);
    EXPECT_EQ(tracers.value().frames.size(), 8u);
    // A plane wave moves the fluid along x by |P| / (w rho c) (peak), and not at all along y.
    const auto* amplitude = tracers.value().attribute("acoustic_displacement");
    ASSERT_NE(amplitude, nullptr);
    const double expected = kP / (2.0 * kPi * kF * kRho * kC);
    EXPECT_NEAR(amplitude->frames[0][0].real(5) / expected, 1.0, 0.01);
    const size_t n = tracers.value().frames[0].count;
    double moved = 0.0;
    for (size_t p = 0; p < n; ++p) {
        EXPECT_NEAR(tracers.value().position(2, p).y(), tracers.value().position(0, p).y(), 1e-12);
        moved = std::max(moved, std::abs(tracers.value().position(2, p).x() - tracers.value().position(0, p).x()));
    }
    EXPECT_GT(moved, 0.0);
    // Refusals.
    EXPECT_FALSE(focusDisplacementTracers(nullptr));
    options.frames = 1;
    EXPECT_FALSE(focusDisplacementTracers(r, options));
    auto alone = std::make_shared<fdtd::FocusResult>(*r);
    alone->hasReference = false;
    EXPECT_FALSE(focusPressureDataset(alone, true));
    EXPECT_FALSE(focusGainDataset(alone));
    EXPECT_FALSE(focusPropagationDataset(r, 1));
}

TEST(StructureVisualization, ABlochModeIsAFieldOnItsCell)
{
    acoustics::StructureMaterials materials;
    for (const auto& [id, density, speed] : {std::tuple{"air", 1.2, 343.0}, std::tuple{"steel", 7800.0, 5900.0}}) {
        acoustics::StructureMaterial s;
        s.id = s.name = id;
        s.density = density;
        s.soundSpeed = speed;
        materials.byId.emplace(s.id, s);
    }
    const metastructure::UnitCell cell = metastructure::circularInclusionCell(metastructure::Lattice::square(0.02), 0.006, "air", "steel");
    acoustics::BlochOptions options;
    options.harmonics = 4;
    options.bands = 3;
    const auto mode = acoustics::inspectBlochMode(cell, materials, Vec3(80.0, 0.0, 0.0), 1, options, 16);
    ASSERT_TRUE(mode) << mode.message();
    const auto d = blochModeDataset(mode.value(), cell);
    ASSERT_TRUE(d) << d.message();
    EXPECT_EQ(d.value().tupleCount(), 256u);
    EXPECT_NEAR(d.value().metadata.time.frequencyHz, mode.value().frequencyHz, 1e-9);
    double largest = 0.0;
    for (size_t t = 0; t < d.value().tupleCount(); ++t)
        largest = std::max(largest, std::abs(d.value().value(0, t)));
    EXPECT_NEAR(largest, 1.0, 1e-9);  // the inspection's normalization
}
