// Focusing measures (RES-META-026) on fields with known answers: the energy density and intensity of a plane
// and of a standing wave, the peak, focal position and widths of a Gaussian spot, the target integral and
// mean against their closed forms, the concentration ratio, the operating range of a resonance curve, and
// the regions as inspectable data.
#include "acoustics/FocusMetrics.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::acoustics;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kRho = 1.2, kC = 343.0;

CellFluids air(int n)
{
    CellFluids f;
    f.density.assign(static_cast<size_t>(n), kRho);
    f.bulkModulus.assign(static_cast<size_t>(n), kRho * kC * kC);
    return f;
}

ScalarMap gaussian(int nx, int ny, double dx, const Vec3& centre, double a, double b, double floor = 0.0)
{
    ScalarMap m;
    m.nx = nx;
    m.ny = ny;
    m.dx = dx;
    m.values.resize(static_cast<size_t>(nx) * static_cast<size_t>(ny));
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i) {
            const Vec3 d = m.centre(i, j) - centre;
            m.values[static_cast<size_t>(i) + static_cast<size_t>(nx) * static_cast<size_t>(j)] =
                floor + 3.0 * std::exp(-(d.x() * d.x() / (a * a) + d.y() * d.y() / (b * b)));
        }
    return m;
}

MeasureRegion circle(const std::string& label, const Vec3& centre, double radius)
{
    MeasureRegion r;
    r.label = label;
    r.centre = centre;
    r.radius = radius;
    return r;
}

MeasureRegion rectangle(const std::string& label, const Vec3& centre, double hx, double hy)
{
    MeasureRegion r;
    r.label = label;
    r.shape = "rectangle";
    r.centre = centre;
    r.halfSize = Vec3(hx, hy, 0.0);
    return r;
}

}  // namespace

TEST(FocusMetrics, EnergyDensityAndIntensityOfPlaneAndStandingWaves)
{
    const int nx = 200, ny = 6;
    const double dx = 1e-3, f = 4000.0, k = 2.0 * kPi * f / kC, K = kRho * kC * kC;
    std::vector<std::complex<double>> plane(static_cast<size_t>(nx * ny)), standing(plane.size());
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i) {
            const double x = (i + 0.5) * dx;
            plane[static_cast<size_t>(i + nx * j)] = 2.0 * std::polar(1.0, -k * x);
            standing[static_cast<size_t>(i + nx * j)] = 2.0 * std::cos(k * x);
        }
    // A plane wave of amplitude P: w = P^2 / (2 K) everywhere, I = P^2 / (2 rho c) along its direction.
    auto w = energyDensityMap(nx, ny, dx, Vec3::Zero(), plane, air(nx * ny), f);
    ASSERT_TRUE(w) << w.message();
    auto intensity = intensityMap(nx, ny, dx, Vec3::Zero(), plane, air(nx * ny), f);
    ASSERT_TRUE(intensity) << intensity.message();
    for (int i : {1, 50, 120, 198}) {
        // Central differences of exp(-jkx): sin(k dx) / (k dx) = 0.9991 at 86 cells per wavelength.
        EXPECT_NEAR(w.value().at(i, 3), 4.0 / (2.0 * K), 1e-3 * 4.0 / (2.0 * K)) << i;
        EXPECT_NEAR(intensity.value().x[static_cast<size_t>(i + nx * 3)], 4.0 / (2.0 * kRho * kC), 1e-3 * 4.0 / (2.0 * kRho * kC)) << i;
        EXPECT_NEAR(intensity.value().y[static_cast<size_t>(i + nx * 3)], 0.0, 1e-12);
    }
    // A standing wave P cos(kx): potential P^2 cos^2 / (4 K), kinetic P^2 sin^2 / (4 K): uniform P^2 / (4 K), and no net flow.
    w = energyDensityMap(nx, ny, dx, Vec3::Zero(), standing, air(nx * ny), f);
    ASSERT_TRUE(w);
    intensity = intensityMap(nx, ny, dx, Vec3::Zero(), standing, air(nx * ny), f);
    ASSERT_TRUE(intensity);
    for (int i : {5, 37, 90, 150}) {
        EXPECT_NEAR(w.value().at(i, 2), 4.0 / (4.0 * K), 2e-3 * 4.0 / (4.0 * K)) << i;
        EXPECT_NEAR(intensity.value().x[static_cast<size_t>(i + nx * 2)], 0.0, 1e-12);
    }
    EXPECT_EQ(w.value().unit, "J/m^3");
    // A cell that is not fluid carries no energy and is not differenced across.
    CellFluids withWall = air(nx * ny);
    for (int j = 0; j < ny; ++j)
        withWall.density[static_cast<size_t>(100 + nx * j)] = 0.0;
    w = energyDensityMap(nx, ny, dx, Vec3::Zero(), plane, withWall, f);
    ASSERT_TRUE(w);
    EXPECT_EQ(w.value().at(100, 3), 0.0);
    EXPECT_GT(w.value().at(99, 3), 0.0);
    // Refusals.
    EXPECT_FALSE(energyDensityMap(nx, ny, dx, Vec3::Zero(), plane, air(10), f));
    EXPECT_FALSE(energyDensityMap(nx, ny, dx, Vec3::Zero(), plane, air(nx * ny), 0.0));
    EXPECT_FALSE(intensityMap(1, ny, dx, Vec3::Zero(), plane, air(nx * ny), f));
}

TEST(FocusMetrics, PeakPositionWidthsIntegralAndConcentrationOfAGaussianSpot)
{
    // w = 0.01 + 3 exp(-(x^2 / a^2 + y^2 / b^2)) about a centre that is not on a cell centre.
    const double dx = 5e-4, a = 0.004, b = 0.007;
    const Vec3 centre(0.0502, 0.0399, 0.0);
    const ScalarMap map = gaussian(200, 160, dx, centre, a, b, 0.01);
    const MeasureRegion target = circle("target", centre, 0.003);
    const MeasureRegion reference = rectangle("reference", Vec3(0.012, 0.012, 0.0), 0.01, 0.01);
    const auto metrics = focusMetrics(map, target, reference);
    ASSERT_TRUE(metrics) << metrics.message();
    const FocusMetrics& m = metrics.value();
    EXPECT_NEAR(m.peak, 3.01, 0.01);
    EXPECT_NEAR(m.peakPosition.x(), centre.x(), 0.05 * dx);
    EXPECT_NEAR(m.peakPosition.y(), centre.y(), 0.05 * dx);
    EXPECT_LT(m.focalOffset.norm(), 0.1 * dx);
    // Full width at half maximum of the peak above zero: the floor shifts the half level slightly;
    // 2 a sqrt(ln(3 / (1.505 - 0.01))) for the level 1.505.
    EXPECT_NEAR(m.spotWidthX, 2.0 * a * std::sqrt(std::log(3.0 / (0.5 * 3.01 - 0.01))), 0.02 * dx + 1e-5);
    EXPECT_NEAR(m.spotWidthY, 2.0 * b * std::sqrt(std::log(3.0 / (0.5 * 3.01 - 0.01))), 0.02 * dx + 1e-5);
    EXPECT_TRUE(m.spotBoundedX);
    EXPECT_TRUE(m.spotBoundedY);
    // The reference region sees only the floor.
    EXPECT_NEAR(m.referenceMean, 0.01, 1e-6);
    EXPECT_EQ(m.referenceCells, 40u * 40u);
    EXPECT_NEAR(m.concentrationRatio, m.targetMean / m.referenceMean, 1e-12);
    EXPECT_NEAR(m.peakRatio, m.peak / 0.01, 0.1);
    EXPECT_NEAR(m.targetArea, kPi * 9e-6, 0.02 * kPi * 9e-6);  // cells whose centres lie in the circle
    EXPECT_NEAR(m.targetIntegral, m.targetMean * m.targetArea, 1e-15);

    // An isotropic spot has a closed form for the mean over a concentric circle of radius R:
    // 3 (a^2 / R^2) (1 - exp(-R^2 / a^2)).
    const ScalarMap round = gaussian(240, 240, 2.5e-4, Vec3(0.03, 0.03, 0.0), a, a);
    const double R = 0.005;
    const auto iso = focusMetrics(round, circle("t", Vec3(0.03, 0.03, 0.0), R), rectangle("r", Vec3(0.03, 0.03, 0.0), 0.03, 0.03));
    ASSERT_TRUE(iso) << iso.message();
    const double expectedMean = 3.0 * a * a / (R * R) * (1.0 - std::exp(-R * R / (a * a)));
    EXPECT_NEAR(iso.value().targetMean, expectedMean, 0.01 * expectedMean);
    EXPECT_NEAR(iso.value().targetIntegral, 3.0 * kPi * a * a * (1.0 - std::exp(-R * R / (a * a))), 0.01 * 3.0 * kPi * a * a);
    EXPECT_NEAR(iso.value().spotWidthX, 2.0 * a * std::sqrt(std::log(2.0)), 1e-5);

    // A spot that runs out of the map is reported as not bounded, and a search region restricts the peak.
    const ScalarMap wide = gaussian(40, 40, 1e-3, Vec3(0.02, 0.02, 0.0), 0.5, 0.004);
    const auto unbounded = focusMetrics(wide, circle("t", Vec3(0.02, 0.02, 0.0), 0.003), rectangle("r", Vec3(0.02, 0.02, 0.0), 0.02, 0.02));
    ASSERT_TRUE(unbounded);
    EXPECT_FALSE(unbounded.value().spotBoundedX);
    EXPECT_TRUE(unbounded.value().spotBoundedY);
    const MeasureRegion corner = rectangle("search", Vec3(0.09, 0.07, 0.0), 0.005, 0.005);
    const auto restricted = focusMetrics(map, target, reference, &corner);
    ASSERT_TRUE(restricted);
    EXPECT_LT(restricted.value().peak, 0.02);
    EXPECT_TRUE(corner.contains(restricted.value().peakCellCentre));

    // Refusals: a region outside the map, an empty reference, a negative map.
    EXPECT_FALSE(focusMetrics(map, circle("t", Vec3(1.0, 1.0, 0.0), 0.003), reference));
    EXPECT_FALSE(focusMetrics(map, target, circle("r", Vec3(1.0, 1.0, 0.0), 0.003)));
    EXPECT_FALSE(focusMetrics(map, circle("t", centre, 0.0), reference));
    ScalarMap zero = map;
    std::fill(zero.values.begin(), zero.values.end(), 0.0);
    EXPECT_FALSE(focusMetrics(zero, target, reference));
    ScalarMap negative = map;
    negative.values[5] = -1.0;
    EXPECT_FALSE(focusMetrics(negative, target, reference));
}

TEST(FocusMetrics, RegionsAreDataAndTheOperatingRangeFollowsAResonanceCurve)
{
    const MeasureRegion r = rectangle("box", Vec3(0.1, 0.2, 0.0), 0.01, 0.02);
    EXPECT_NEAR(r.area(), 8e-4, 1e-15);
    EXPECT_TRUE(r.contains(Vec3(0.105, 0.185, 0.0)));
    EXPECT_FALSE(r.contains(Vec3(0.115, 0.2, 0.0)));
    const auto back = MeasureRegion::fromJson(r.toJson());
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().toJson(), r.toJson());
    const MeasureRegion c = circle("disc", Vec3(0.0, 0.0, 0.0), 0.01);
    EXPECT_NEAR(c.area(), kPi * 1e-4, 1e-15);
    EXPECT_EQ(MeasureRegion::fromJson(c.toJson()).value().toJson(), c.toJson());
    EXPECT_FALSE(MeasureRegion::fromJson({{"shape", "star"}, {"centre", {0.0, 0.0}}, {"radius", 1.0}}));
    EXPECT_FALSE(MeasureRegion::fromJson({{"shape", "circle"}, {"radius", 1.0}}));
    EXPECT_FALSE(MeasureRegion::fromJson({{"shape", "circle"}, {"centre", {0.0, 0.0}}, {"radius", 0.0}}));

    // A Lorentzian 1 / (1 + ((f - f0) / g)^2) is at half its peak at f0 -+ g.
    std::vector<double> f, v;
    for (int n = 0; n <= 400; ++n) {
        f.push_back(900.0 + 0.5 * n);
        v.push_back(7.0 / (1.0 + std::pow((f.back() - 1000.0) / 25.0, 2.0)));
    }
    const auto range = operatingRange(f, v, 0.5);
    ASSERT_TRUE(range) << range.message();
    EXPECT_NEAR(range.value().bestFrequencyHz, 1000.0, 1e-9);
    EXPECT_NEAR(range.value().bestValue, 7.0, 1e-12);
    EXPECT_NEAR(range.value().lowHz, 975.0, 0.01);
    EXPECT_NEAR(range.value().highHz, 1025.0, 0.01);
    EXPECT_NEAR(range.value().relativeBandwidth(), 0.05, 1e-4);
    EXPECT_TRUE(range.value().boundedLow && range.value().boundedHigh);
    // Sampled over too narrow a band the range is not bounded, and says so.
    const auto narrow = operatingRange({990.0, 1000.0, 1010.0}, {6.0, 7.0, 6.0}, 0.5);
    ASSERT_TRUE(narrow);
    EXPECT_FALSE(narrow.value().boundedLow);
    EXPECT_FALSE(narrow.value().boundedHigh);
    EXPECT_FALSE(operatingRange({1.0}, {1.0}));
    EXPECT_FALSE(operatingRange({2.0, 1.0}, {1.0, 1.0}));
    EXPECT_FALSE(operatingRange({1.0, 2.0}, {0.0, 0.0}));
    EXPECT_FALSE(operatingRange({1.0, 2.0}, {1.0, 1.0}, 1.5));
    EXPECT_GE(focusMetricDefinitions().size(), 9u);
}
