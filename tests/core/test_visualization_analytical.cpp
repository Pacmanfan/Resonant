// Analytical visualization (REQ-CHAT-20261128-022, RES-VIS-052..056, ADR-000265) against closed
// forms: the phase portrait of a harmonic oscillator is a circle whose Poincare section returns
// every period, a damped one spirals to a rest point, the spectrogram of a sinusoid at a bin
// centre has the sinusoid's amplitude in that bin, the scalogram of a cosine has its amplitude at
// the matching scale and masks the edges, and the MAC of a mode set with itself is the identity
// for orthogonal modes.
#include "visualization/Analytical.h"
#include "visualization/FieldSampling.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::visualization;

namespace {

constexpr double kTwoPi = 6.283185307179586;

FieldDataset series(const std::string& id, const std::string& unit, double dt, const std::vector<double>& values)
{
    SampledAxis axis;
    axis.quantity = {"time", "time", "s"};
    axis.count = values.size();
    axis.step = dt;
    FieldDataset d;
    d.id = d.name = id;
    d.metadata.sourceSolver = "test.closed-form";
    d.metadata.sourceResult = "test";
    d.metadata.quantity = {id, id, unit};
    d.metadata.spacing = dt;
    d.metadata.computedPrecision = "double";
    d.metadata.provenance = Provenance::Synthetic;
    d.metadata.interpolation = Interpolation::None;
    d.metadata.declareUnknown("uncertainty", "constructed");
    d.geometry = std::make_shared<const Geometry>(Geometry::ofAxis(axis));
    d.frames.push_back({0.0, {ValueView::own(values)}});
    return d;
}

}  // namespace

TEST(VisualizationAnalytical, AHarmonicOscillatorsPortraitIsACircleThatReturnsEveryPeriod)
{
    const double dt = 0.001, omega = 2.0;
    std::vector<double> x, v, xd, vd;
    for (int i = 0; i <= 20000; ++i) {
        const double t = i * dt;
        x.push_back(std::cos(omega * t));
        v.push_back(-omega * std::sin(omega * t));
        xd.push_back(std::exp(-0.5 * t) * std::cos(omega * t));
        vd.push_back(std::exp(-0.5 * t) * (-0.5 * std::cos(omega * t) - omega * std::sin(omega * t)));
    }
    const FieldDataset px = series("position", "m", dt, x), pv = series("velocity", "m/s", dt, v);
    const FieldDataset dx = series("position", "m", dt, xd), dv = series("velocity", "m/s", dt, vd);
    auto portrait = phasePortrait({{&px, &pv}, {&dx, &dv}});
    ASSERT_TRUE(portrait) << portrait.message();
    ASSERT_EQ(portrait.value().trajectories.size(), 2u);
    EXPECT_EQ(portrait.value().axisUnits[1], "m/s");
    const PhaseTrajectory& t = portrait.value().trajectories[0];
    for (std::size_t i = 0; i < t.points.size(); i += 997)
        EXPECT_NEAR(std::hypot(t.points[i].x(), t.points[i].y() / omega), 1.0, 1e-12);
    EXPECT_EQ(t.directionMarks.size(), 8u);
    // The section x = 0 crossed towards +x: once per period, 2 pi / omega apart.
    const PoincareSection s = poincareSection(t, Vec3(1, 0, 0), 0.0);
    ASSERT_GE(s.returnTimes.size(), 4u);
    for (double r : s.returnTimes)
        EXPECT_NEAR(r, kTwoPi / omega, 1e-5);
    EXPECT_TRUE(s.periodic);
    EXPECT_FALSE(poincareSection(portrait.value().trajectories[1], Vec3(1, 0, 0), 0.0).periodic);  // a spiral is not an orbit
    // The damped trajectory comes to rest at the origin.
    const auto rest = restPointEstimates(portrait.value().trajectories[1], 0.01);
    ASSERT_FALSE(rest.empty());
    EXPECT_LT(rest.back().norm(), 0.02);
}

TEST(VisualizationAnalytical, ASpectrogramShowsTheSinusoidsAmplitudeInItsBin)
{
    // 2 sin(2 pi 125 t) at 1 kHz: with 256-sample frames the bin width is 3.90625 Hz, 125 Hz is bin 32.
    const double fs = 1000.0;
    std::vector<double> x;
    for (int i = 0; i < 4096; ++i)
        x.push_back(2.0 * std::sin(kTwoPi * 125.0 * i / fs));
    const FieldDataset d = series("voltage", "V", 1.0 / fs, x);
    auto s = spectrogram(d, {"hann", 256, 0.5});
    ASSERT_TRUE(s) << s.message();
    const auto& g = s.value().geometry->grid;
    EXPECT_EQ(g.nu, static_cast<int>((4096 - 256) / 128 + 1));
    EXPECT_EQ(g.nv, 129);
    EXPECT_EQ(s.value().metadata.quantity.unit, "V");
    for (int f = 0; f < g.nu; f += 5) {
        EXPECT_NEAR(s.value().real(0, g.index(f, 32, 0)), 2.0, 1e-9);
        EXPECT_LT(s.value().real(0, g.index(f, 40, 0)), 1e-6);  // far from the line: nothing
    }
    EXPECT_NE(s.value().metadata.resolution.find("3.906 Hz apart"), std::string::npos);
    EXPECT_FALSE(spectrogram(d, {"kaiser", 256, 0.5}));
    EXPECT_FALSE(spectrogram(series("short", "V", 0.001, std::vector<double>(100, 0.0)), {"hann", 256, 0.5}));
}

TEST(VisualizationAnalytical, AScalogramFindsTheCosinesAmplitudeAtItsScale)
{
    const double fs = 200.0;
    std::vector<double> x;
    for (int i = 0; i < 2000; ++i)
        x.push_back(1.5 * std::cos(kTwoPi * 10.0 * i / fs));
    const FieldDataset d = series("pressure", "Pa", 1.0 / fs, x);
    ScalogramOptions o;
    o.lowestHz = 2.5;
    o.highestHz = 40.0;
    o.scales = 5;  // 2.5, 5, 10, 20, 40 Hz
    auto w = scalogram(d, o);
    ASSERT_TRUE(w) << w.message();
    const auto& g = w.value().geometry->grid;
    const std::size_t middle = g.index(1000, 2, 0);
    EXPECT_NEAR(w.value().real(0, middle), 1.5, 0.02);
    EXPECT_LT(w.value().real(0, g.index(1000, 4, 0)), 0.1);  // 40 Hz: nothing there
    EXPECT_FALSE(w.value().valid(g.index(2, 0, 0)));         // the edge, outside the cone of influence
    EXPECT_TRUE(w.value().valid(middle));
}

TEST(VisualizationAnalytical, TheModalAssuranceCriterionOfOrthogonalModesIsTheIdentity)
{
    Eigen::MatrixXcd modes(4, 2);
    modes << 1, 1, 1, -1, 1, 1, 1, -1;
    auto mac = modalAssurance(modes, modes);
    ASSERT_TRUE(mac);
    EXPECT_NEAR(mac.value()(0, 0), 1.0, 1e-12);
    EXPECT_NEAR(mac.value()(0, 1), 0.0, 1e-12);
    // Scaled and phase-rotated shapes are the same mode.
    Eigen::MatrixXcd rotated = modes * std::complex<double>(0.0, -3.0);
    EXPECT_NEAR(modalAssurance(modes, rotated).value()(1, 1), 1.0, 1e-12);
    EXPECT_FALSE(modalAssurance(modes, Eigen::MatrixXcd::Zero(3, 1)));
    // As a dataset to draw: one cell per pair, read at the mode numbers.
    auto d = modalAssuranceDataset(mac.value(), "simulation", "measurement");
    ASSERT_TRUE(d) << d.message();
    EXPECT_EQ(d.value().metadata.frame, "modes: x is mode of simulation, y mode of measurement");
    EXPECT_EQ(d.value().tupleCount(), static_cast<std::size_t>(mac.value().size()));
    auto diagonal = sampleAt(d.value(), 0, Vec3(2.0, 2.0, 0.0));
    ASSERT_TRUE(diagonal && diagonal.value().valid);
    EXPECT_NEAR(diagonal.value().values[0].real(), mac.value()(1, 1), 1e-15);
    EXPECT_FALSE(modalAssuranceDataset(Eigen::MatrixXd::Constant(2, 2, 1.5), "a", "b"));
}
