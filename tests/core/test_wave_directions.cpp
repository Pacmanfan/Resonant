// Where waves go (RES-META-024, Prompt 31 section 5.4): the angular spectrum of a field along a line
// against plane waves of known direction and power; the energy flow of a line source's field against its
// radial direction; and, in a periodic structure, the direction of the wavefronts next to the direction of
// the energy - equal in a uniform fluid, apart in an anisotropic crystal as its long-wave ellipse says, with
// the group velocity of the bands confirmed by the energy velocity of the mode's field.
#include "acoustics/WaveDirections.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::acoustics;
using namespace resonant::metastructure;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kDeg = kPi / 180.0;
constexpr double kRho = 1.2, kC = 343.0, kF = 2000.0;

// Outgoing plane waves exp(-j k (cos(t) x + sin(t) y)) (e^{jwt}) sampled on the line x = 0, y = n * spacing.
std::vector<Complex> planeWaves(const std::vector<std::pair<double, double>>& waves, double spacing, size_t count)
{
    const double k = 2.0 * kPi * kF / kC;
    std::vector<Complex> p(count, Complex(0.0, 0.0));
    for (size_t n = 0; n < count; ++n)
        for (const auto& [angle, amplitude] : waves)
            p[n] += amplitude * std::polar(1.0, -k * std::sin(angle) * static_cast<double>(n) * spacing);
    return p;
}

double powerBetween(const AngularSpectrum& s, double from, double to)
{
    double p = 0.0;
    for (size_t n = 0; n < s.angles.size(); ++n)
        if (s.angles[n] >= from && s.angles[n] <= to)
            p += s.powerPerRadian[n] * (s.angles[1] - s.angles[0]);
    return p;
}

StructureMaterials materials()
{
    StructureMaterials m;
    for (const auto& [id, density, speed] : {std::tuple{"air", 1.2, 343.0}, std::tuple{"steel", 7800.0, 5900.0}}) {
        StructureMaterial s;
        s.id = s.name = id;
        s.density = density;
        s.soundSpeed = speed;
        m.byId.emplace(s.id, s);
    }
    return m;
}

}  // namespace

TEST(WaveDirections, TheAngularSpectrumOfAPlaneWaveGivesItsDirectionAndItsPower)
{
    const double wavelength = kC / kF, spacing = wavelength / 16.0;
    const size_t count = 320;  // 20 wavelengths
    for (double angle : {-50.0, -10.0, 0.0, 25.0, 60.0}) {
        const auto s = angularSpectrum(planeWaves({{angle * kDeg, 2.0}}, spacing, count), spacing, kF, kRho, kC);
        ASSERT_TRUE(s) << s.message();
        // A line 20 wavelengths long resolves 1/20 rad (2.9 degrees); a single wave is located far more
        // precisely, at the peak of its symmetric main lobe in k_t.
        EXPECT_NEAR(s.value().resolution, 1.0 / 20.0, 1e-9);
        EXPECT_NEAR(s.value().dominantAngle / kDeg, angle, 0.05) << angle;
        EXPECT_NEAR(s.value().meanAngle / kDeg, angle, 0.3) << angle;
        // |P|^2 L cos(theta) / (2 rho c) through the line.
        const double expected = 4.0 * s.value().length * std::cos(angle * kDeg) / (2.0 * kRho * kC);
        EXPECT_NEAR(s.value().power / expected, 1.0, 0.01) << angle;
        EXPECT_LT(s.value().evanescentShare, 0.01);
        EXPECT_NEAR(s.value().worldAngle(s.value().dominantAngle) / kDeg, angle, 0.05);
    }
    // Two waves: each lobe carries its own power, |P|^2 cos(theta).
    const auto two = angularSpectrum(planeWaves({{-20.0 * kDeg, 1.0}, {35.0 * kDeg, 0.5}}, spacing, count), spacing, kF, kRho, kC);
    ASSERT_TRUE(two) << two.message();
    EXPECT_NEAR(two.value().dominantAngle / kDeg, -20.0, 0.1);
    const double first = powerBetween(two.value(), -30.0 * kDeg, -10.0 * kDeg), second = powerBetween(two.value(), 25.0 * kDeg, 45.0 * kDeg);
    EXPECT_NEAR(first / (first + second), std::cos(20.0 * kDeg) / (std::cos(20.0 * kDeg) + 0.25 * std::cos(35.0 * kDeg)), 0.005);
    EXPECT_NEAR((first + second) / two.value().power, 1.0, 0.01);
    // The line's normal and tangent set the frame: the same wave seen from a line whose normal is -x.
    const auto back = angularSpectrum(planeWaves({{25.0 * kDeg, 1.0}}, spacing, count), spacing, kF, kRho, kC, -Vec3::UnitX(), Vec3::UnitY());
    ASSERT_TRUE(back) << back.message();
    EXPECT_NEAR(back.value().dominantAngle / kDeg, 25.0, 0.05);
    EXPECT_NEAR(back.value().worldAngle(back.value().dominantAngle) / kDeg, 155.0, 0.05);
}

TEST(WaveDirections, AnEvanescentFieldCarriesNoPowerAwayAndBadLinesAreRefused)
{
    const double wavelength = kC / kF, spacing = wavelength / 16.0;
    const double k = 2.0 * kPi * kF / kC;
    std::vector<Complex> p(320);
    for (size_t n = 0; n < p.size(); ++n)
        p[n] = std::polar(1.0, -1.5 * k * static_cast<double>(n) * spacing);  // k_t = 1.5 k
    const auto s = angularSpectrum(p, spacing, kF, kRho, kC);
    ASSERT_TRUE(s) << s.message();
    EXPECT_GT(s.value().evanescentShare, 0.99);
    EXPECT_LT(s.value().power, 1e-3 * s.value().length / (2.0 * kRho * kC));

    EXPECT_FALSE(angularSpectrum(std::vector<Complex>(5, Complex(1.0, 0.0)), spacing, kF, kRho, kC));
    EXPECT_FALSE(angularSpectrum(p, 0.6 * wavelength, kF, kRho, kC));
    EXPECT_FALSE(angularSpectrum(std::vector<Complex>(64, Complex(0.0, 0.0)), spacing, kF, kRho, kC));
    EXPECT_FALSE(angularSpectrum(p, spacing, kF, kRho, kC, Vec3::UnitX(), Vec3(1.0, 1.0, 0.0).normalized()));
}

TEST(WaveDirections, TheEnergyOfALineSourceFlowsRadiallyAndHasNoNetFlowAroundIt)
{
    // The outgoing field of a line source, H0^(2)(k r) = J0(k r) - j Y0(k r) (e^{jwt}), on a grid of 32
    // cells per wavelength. Central differences err by (k dx)^2 / 6 = 0.6 % there.
    const double wavelength = kC / kF, dx = wavelength / 32.0;
    const int n = 160;
    const double k = 2.0 * kPi / wavelength;
    const Vec3 source(0.5 * n * dx + 0.3 * dx, 0.5 * n * dx + 0.2 * dx, 0.0);  // off the cell centres
    std::vector<Complex> p(static_cast<size_t>(n) * n);
    CellFluids fluids;
    fluids.density.assign(p.size(), kRho);
    fluids.bulkModulus.assign(p.size(), kRho * kC * kC);
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
            const double r = (Vec3((i + 0.5) * dx, (j + 0.5) * dx, 0.0) - source).norm();
            p[static_cast<size_t>(i) + static_cast<size_t>(n) * j] = Complex(std::cyl_bessel_j(0.0, k * r), -std::cyl_neumann(0.0, k * r));
        }
    const auto map = intensityMap(n, n, dx, Vec3::Zero(), p, fluids, kF);
    ASSERT_TRUE(map) << map.message();
    for (double direction : {0.0, 70.0, 135.0, -100.0}) {
        MeasureRegion patch;
        patch.label = "patch";
        patch.centre = source + 1.5 * wavelength * Vec3(std::cos(direction * kDeg), std::sin(direction * kDeg), 0.0);
        patch.radius = 0.1 * wavelength;
        const auto flow = energyFlow(map.value(), patch);
        ASSERT_TRUE(flow) << flow.message();
        // Radial: the patch's ~31 cells are not placed symmetrically about its centre, which tilts their mean
        // by up to 0.2 degrees (measured).
        EXPECT_NEAR(flow.value().angle / kDeg, direction, 0.5) << direction;
        EXPECT_GT(flow.value().coherence, 0.99);
        // The intensity of a line source's field is 1 / (pi w rho r) at every distance (the Wronskian of J0
        // and Y0: the radiated power spread over the circle); measured 0.5 % low, the differencing error.
        EXPECT_NEAR(flow.value().meanIntensity.norm() * kPi * 2.0 * kPi * kF * kRho * 1.5 * wavelength, 1.0, 0.01);
    }
    // Around the source the flow points every way: almost no net flow.
    MeasureRegion ring;
    ring.label = "ring";
    ring.shape = "rectangle";
    ring.centre = source;
    ring.halfSize = Vec3(2.0 * wavelength, 2.0 * wavelength, 0.0);
    const auto all = energyFlow(map.value(), ring);
    ASSERT_TRUE(all) << all.message();
    EXPECT_LT(all.value().coherence, 0.02);  // 0.0025 measured
    MeasureRegion outside = ring;
    outside.centre = Vec3(10.0, 10.0, 0.0);
    EXPECT_FALSE(energyFlow(map.value(), outside));
}

TEST(WaveDirections, InAUniformFluidWavefrontsAndEnergyTravelTogether)
{
    UnitCell cell;
    cell.lattice = Lattice::square(0.02);
    cell.matrixMaterialId = "air";
    for (double angle : {0.0, 30.0, 75.0}) {
        const auto d = blochDirection(cell, materials(), 3000.0, angle * kDeg);
        ASSERT_TRUE(d) << d.message();
        EXPECT_NEAR(d.value().phaseSpeed, 343.0, 1e-3);
        EXPECT_NEAR(d.value().groupVelocity.norm(), 343.0, 1e-2);
        EXPECT_NEAR(d.value().deviation / kDeg, 0.0, 1e-4);
        EXPECT_NEAR(d.value().energyFlowAngle / kDeg, angle, 1e-4);
        EXPECT_LT(d.value().velocityMismatch, 1e-6);
    }
}

TEST(WaveDirections, InAnAnisotropicCrystalTheEnergyLeavesTheWavefrontNormal)
{
    // Steel rods 14 mm apart along x in rows 30 mm apart: long waves travel faster along the rows (x) than
    // across them, through the 2 mm gaps (y). Their dispersion is the ellipse w^2 = cx^2 kx^2 + cy^2 ky^2,
    // so the energy (along grad_k w, i.e. (cx^2 kx, cy^2 ky)) leaves the wavevector toward x. The speeds
    // along the axes come from the band at a small wavevector; the ellipse holds while k a is small.
    const UnitCell rect = circularInclusionCell(Lattice::rectangular(0.014, 0.03), 0.006, "air", "steel");
    BlochOptions options;
    options.bands = 3;
    options.convergence = false;
    const auto cx = longWaveSpeed(rect, materials(), Vec3::UnitX(), options);
    const auto cy = longWaveSpeed(rect, materials(), Vec3::UnitY(), options);
    ASSERT_TRUE(cx && cy);
    EXPECT_GT(cx.value(), 1.2 * cy.value());
    for (double angle : {30.0, 45.0, 60.0}) {
        const double t = angle * kDeg;
        const double ellipse = std::atan2(cy.value() * cy.value() * std::sin(t), cx.value() * cx.value() * std::cos(t)) - t;
        // 300 Hz: |k| a_y = 0.2. The deviation differs from the ellipse's by the crystal's dispersion, which
        // falls as f^2: measured 0.25, 0.063 and 0.015 degrees at 600, 300 and 150 Hz for 60 degrees (less
        // for the smaller angles), and the same with 9 harmonics instead of 7.
        const auto d = blochDirection(rect, materials(), 300.0, t, 0, options);
        ASSERT_TRUE(d) << d.message();
        EXPECT_LT(d.value().deviation / kDeg, -10.0) << angle;  // 10 to 13 degrees toward the rows
        EXPECT_NEAR(d.value().deviation / kDeg, ellipse / kDeg, 0.15) << angle;
        // A dispersion that is homogeneous of degree one in k has v_g . k^ = w / |k| (Euler): 0.9994 measured.
        EXPECT_NEAR(d.value().groupVelocity.dot(d.value().wavevector.normalized()) / d.value().phaseSpeed, 1.0, 0.002);
        // Another formulation of the same velocity: the mode's mean intensity over its mean energy density,
        // from its field sampled 96 x 96 on the cell (1e-3 measured, the sampling of the rods' edges).
        EXPECT_LT(d.value().velocityMismatch, 0.005) << angle;
    }
    // Inside a gap there is no Bloch wave to point anywhere; a chain has no directions to give.
    const UnitCell crystal = circularInclusionCell(Lattice::square(0.02), 0.008, "air", "steel");
    EXPECT_FALSE(blochDirection(crystal, materials(), 8000.0, 0.0, 0, options));
    EXPECT_FALSE(blochDirection(layeredCell(0.01, 0.01, "air", "steel"), materials(), 300.0, 0.0));
}
