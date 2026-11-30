// Wave and phase visualization (REQ-CHAT-20261128-020, RES-VIS-042..046, ADR-000263) against
// closed forms: the local wave vector of a plane wave (its central-difference value sin(k h) / h
// along the propagation direction under e^{+j omega t}), the phase and group speeds of a
// non-dispersive wave (both c; the group speed only from two frequencies), the interference
// factor 2 cos^2(k x) of two counter-propagating waves and its nodes, and the animation and
// superposition in time of phasors.
#include "visualization/Contours.h"
#include "visualization/DerivedQuantities.h"
#include "visualization/WaveAnalysis.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>

using namespace resonant;
using namespace resonant::visualization;

namespace {

constexpr double kC = 343.0;

// P(x, y) on an n x n grid over [0, size]^2 at frequency f.
template <typename F>
FieldDataset phasors(int n, double size, double f, F&& p)
{
    StructuredGrid g;
    g.axisU = Vec3(size, 0, 0);
    g.axisV = Vec3(0, size, 0);
    g.nu = g.nv = n;
    FieldDataset d;
    d.name = "p";
    d.metadata.sourceSolver = "test.closed-form";
    d.metadata.sourceResult = "test";
    d.metadata.quantity = {"acoustic_pressure", "acoustic pressure", "Pa"};
    d.metadata.time = {TimeKind::Harmonic, f, "e^{+j omega t}", "peak", "", ""};
    d.metadata.spacing = size / (n - 1);
    d.metadata.computedPrecision = "double";
    d.metadata.provenance = Provenance::Synthetic;
    d.metadata.declareUnknown("uncertainty", "constructed");
    d.geometry = std::make_shared<const Geometry>(Geometry::ofGrid(g));
    d.complex = true;
    std::vector<std::complex<double>> v;
    for (std::size_t i = 0; i < g.pointCount(); ++i)
        v.push_back(p(d.geometry->position(i)));
    d.frames.push_back({0.0, {ValueView::own(v)}});
    return d;
}

}  // namespace

TEST(VisualizationWaves, ThePlaneWavesLocalWaveVectorAndPhaseSpeed)
{
    const double f = 1000.0, k = 2.0 * kPi * f / kC, h = 1.0 / 60;
    // A wave travelling along (cos a, sin a): P = e^{-j k (x cos a + y sin a)} under e^{+j omega t}.
    const double a = 0.4;
    const FieldDataset d = phasors(61, 1.0, f, [&](const Vec3& x) { return std::polar(1.0, -k * (x.x() * std::cos(a) + x.y() * std::sin(a))); });
    auto wave = localWavenumber(d);
    ASSERT_TRUE(wave) << wave.message();
    EXPECT_EQ(wave.value().metadata.quantity.unit, "1/m");
    // Interior samples: central differences give sin(k_i h) / h per axis.
    const std::size_t centre = 30 + 61 * 30;
    const Vec3 v = wave.value().vector(0, centre).real();
    EXPECT_NEAR(v.x(), std::sin(k * std::cos(a) * h) / h, 1e-9);
    EXPECT_NEAR(v.y(), std::sin(k * std::sin(a) * h) / h, 1e-9);
    EXPECT_GT(v.normalized().dot(Vec3(std::cos(a), std::sin(a), 0)), 0.9999);  // along the propagation
    // The discrete wavenumber of the central differences, and the speeds it gives (c to (k h)^2 / 6).
    const auto discrete = [&](double kk) { return std::hypot(std::sin(kk * std::cos(a) * h) / h, std::sin(kk * std::sin(a) * h) / h); };
    auto speed = localPhaseSpeed(d);
    ASSERT_TRUE(speed);
    EXPECT_NEAR(speed.value().real(0, centre), 2.0 * kPi * f / discrete(k), 1e-6);
    EXPECT_NEAR(speed.value().real(0, centre), kC, 0.02 * kC);
    EXPECT_NE(speed.value().metadata.derivation.back().find("not of energy"), std::string::npos);
    // A group speed needs two frequencies; for a non-dispersive wave it is c too.
    EXPECT_FALSE(groupSpeedBetween(d, d));
    const double f2 = 1100.0, k2 = 2.0 * kPi * f2 / kC;
    const FieldDataset d2 = phasors(61, 1.0, f2, [&](const Vec3& x) { return std::polar(1.0, -k2 * (x.x() * std::cos(a) + x.y() * std::sin(a))); });
    auto group = groupSpeedBetween(d, d2);
    ASSERT_TRUE(group) << group.message();
    EXPECT_NEAR(group.value().real(0, centre), 2.0 * kPi * (f2 - f) / (discrete(k2) - discrete(k)), 1e-4);
    EXPECT_NEAR(group.value().real(0, centre), kC, 0.06 * kC);  // the differencing error grows with k: still c to a few per cent
}

TEST(VisualizationWaves, CounterPropagatingWavesInterfereWithNodesWhereTheClosedFormSaysSo)
{
    const double f = 1715.0, k = 2.0 * kPi * f / kC;  // wavelength 0.2 m
    const FieldDataset right = phasors(81, 0.8, f, [&](const Vec3& x) { return std::polar(1.0, -k * x.x()); });
    const FieldDataset left = phasors(81, 0.8, f, [&](const Vec3& x) { return std::polar(1.0, k * x.x()); });
    auto factor = interferenceFactor({&right, &left});
    ASSERT_TRUE(factor) << factor.message();
    for (std::size_t t = 0; t < factor.value().tupleCount(); t += 37) {
        const double x = factor.value().geometry->position(t).x();
        EXPECT_NEAR(factor.value().real(0, t), 2.0 * std::cos(k * x) * std::cos(k * x), 1e-9);
    }
    auto sum = superpose({&right, &left});
    ASSERT_TRUE(sum);
    auto profile = standingWave(sum.value(), {Vec3(0, 0.4, 0), Vec3(0.8, 0.4, 0)}, 0.001);
    ASSERT_TRUE(profile) << profile.message();
    // Nodes of 2 cos(k x) at x = 0.05, 0.15, ... (every half wavelength), antinodes at 0.1, 0.2, ...
    ASSERT_GE(profile.value().nodes.size(), 7u);
    for (std::size_t i = 0; i < profile.value().nodes.size(); ++i)
        EXPECT_NEAR(profile.value().nodes[i], 0.05 + 0.1 * i, 0.002);
    EXPECT_NEAR(profile.value().antinodes.front(), 0.1, 0.002);
    EXPECT_GT(profile.value().ratio, 20.0);
    // Different frequencies do not interfere in a steady pattern.
    const FieldDataset other = phasors(81, 0.8, 2 * f, [&](const Vec3& x) { return std::polar(1.0, k * x.x()); });
    EXPECT_FALSE(interferenceFactor({&right, &other}));
}

TEST(VisualizationWaves, AnimationAndSuperpositionInTimeUseEachComponentsOwnPhasors)
{
    const FieldDataset d = phasors(3, 1.0, 50.0, [](const Vec3&) { return std::polar(2.0, 0.3); });
    auto animation = harmonicAnimation(d, 8);
    ASSERT_TRUE(animation) << animation.message();
    ASSERT_EQ(animation.value().frameCount(), 8u);
    for (int k = 0; k < 8; ++k) {
        EXPECT_NEAR(animation.value().frames[static_cast<std::size_t>(k)].time, k / (8 * 50.0), 1e-15);
        EXPECT_NEAR(animation.value().real(static_cast<std::size_t>(k), 4), 2.0 * std::cos(0.3 + 2.0 * kPi * k / 8), 1e-12);
    }
    EXPECT_EQ(animation.value().metadata.time.kind, TimeKind::Series);
    const FieldDataset e = phasors(3, 1.0, 130.0, [](const Vec3&) { return std::polar(0.5, -1.0); });
    auto both = superposeInTime({&d, &e}, {0.0, 0.001, 0.0137});
    ASSERT_TRUE(both) << both.message();
    for (std::size_t f = 0; f < 3; ++f) {
        const double t = both.value().frames[f].time;
        EXPECT_NEAR(both.value().real(f, 0), 2.0 * std::cos(2 * kPi * 50 * t + 0.3) + 0.5 * std::cos(2 * kPi * 130 * t - 1.0), 1e-12);
    }
}

TEST(VisualizationWaves, ThePhaseAndMagnitudeLegendStatesHueBrightnessAndReference)
{
    const double k = 2.0 * kPi * 1000.0 / kC;
    FieldDataset d = phasors(11, 1.0, 1000.0, [&](const Vec3& x) { return std::polar(1.0, -k * x.x()); });
    ColorScale magnitude;
    magnitude.automaticRange = false;
    magnitude.minimum = 0.0;
    magnitude.maximum = 2.0;
    auto l = phaseMagnitudeLegend(d, magnitude, *findColorMap("phase-circle"), kPi / 2.0, true);
    ASSERT_TRUE(l) << l.message();
    EXPECT_EQ(l.value().unit, "rad");
    EXPECT_EQ(l.value().kind, ColorMapKind::Cyclic);
    ASSERT_EQ(l.value().ticks.size(), 5u);
    EXPECT_EQ(l.value().ticks.front().label, "-pi");
    // With the offset of pi/2 the bar's colour at phase 0 is the map's colour of pi/2.
    const Rgb mid = l.value().colors[32], expected = findColorMap("phase-circle")->at((kPi / 2.0 + kPi) / (2.0 * kPi));
    EXPECT_NEAR(mid.r, expected.r, 0.03);
    EXPECT_NEAR(mid.g, expected.g, 0.03);
    EXPECT_NEAR(mid.b, expected.b, 0.03);
    bool brightness = false, opacity = false, reference = false;
    for (const std::string& n : l.value().notes) {
        brightness = brightness || n.find("brightness") != std::string::npos;
        opacity = opacity || n.find("opacity") != std::string::npos;
        reference = reference || n.find("shifted") != std::string::npos;
    }
    EXPECT_TRUE(brightness && opacity && reference);
    // Real data has no phase; a sequential map is not a phase map.
    FieldDataset real = d;
    real.complex = false;
    EXPECT_FALSE(phaseMagnitudeLegend(real, magnitude, *findColorMap("phase-circle")));
    EXPECT_FALSE(phaseMagnitudeLegend(d, magnitude, *findColorMap("viridis")));
}

TEST(VisualizationWaves, WavefrontsAreTheZeroCrossingsOfTheInstantaneousField)
{
    // A plane wave along x, P = e^{-j k x} under e^{+j omega t}: at omega t = phi the field is
    // cos(phi - k x), whose zero crossings - the wavefronts - are at k x = phi - pi/2 + n pi.
    const double f = 1000.0, k = 2.0 * kPi * f / kC, phi = 0.7;
    const FieldDataset d = phasors(81, 1.0, f, [&](const Vec3& x) { return std::polar(1.0, -k * x.x()); });
    auto instant = instantaneous(d, phi);
    ASSERT_TRUE(instant) << instant.message();
    auto fronts = contourLines(instant.value(), 0, {0.0});
    ASSERT_TRUE(fronts) << fronts.message();
    ASSERT_EQ(fronts.value().lines.size(), 1u);
    std::vector<double> expected;
    for (int n = -2; n < 10; ++n) {
        const double x = (phi - 0.5 * kPi + n * kPi) / k;
        if (x > 0.0 && x < 1.0)
            expected.push_back(x);
    }
    ASSERT_GE(expected.size(), 5u);
    // Every segment is a vertical line piece at one of the expected positions (to the grid's linear interpolation).
    const double h = 1.0 / 80.0, tolerance = 0.02 * h + (k * h) * (k * h) * h;
    for (const auto& seg : fronts.value().lines[0].segments) {
        EXPECT_NEAR(seg[0].x(), seg[1].x(), 1e-9);
        double nearest = 1e9;
        for (double x : expected)
            nearest = std::min(nearest, std::abs(seg[0].x() - x));
        EXPECT_LT(nearest, tolerance) << seg[0].x();
    }
    // The fronts move with time: at a later phase they are k^-1 (phi' - phi) further along.
    auto later = instantaneous(d, phi + 0.5);
    ASSERT_TRUE(later);
    auto moved = contourLines(later.value(), 0, {0.0});
    ASSERT_TRUE(moved);
    double first = 1e9, firstLater = 1e9;
    for (const auto& seg : fronts.value().lines[0].segments)
        first = std::min(first, seg[0].x());
    for (const auto& seg : moved.value().lines[0].segments)
        firstLater = std::min(firstLater, seg[0].x());
    EXPECT_NEAR(firstLater - first, 0.5 / k, 2.0 * tolerance);
}
