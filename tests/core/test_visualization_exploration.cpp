// Interactive exploration (REQ-CHAT-20261128-025, RES-VIS-065..070, ADR-000268): a probe reads
// every dataset with its units, components, magnitude and phase, time and source; profiles follow
// a path; series are read at a frame or interpolated in time when asked (and say so); linked
// views are told of changes; the timeline plays, loops, reverses, steps, scrubs and keeps
// bookmarks; differences, distances, angles, areas, volumes and integrals agree with closed forms.
#include "visualization/Exploration.h"

#include <gtest/gtest.h>

#include <cmath>
#include <functional>

using namespace resonant;
using namespace resonant::visualization;

namespace {

FieldDataset cube(int n, const std::string& id, const std::string& unit, int rank, const std::function<Vec3(const Vec3&, double)>& f,
                  const std::vector<double>& times = {0.0})
{
    StructuredGrid g;
    g.axisU = Vec3(1, 0, 0);
    g.axisV = Vec3(0, 1, 0);
    g.axisW = Vec3(0, 0, 1);
    g.nu = g.nv = g.nw = n;
    FieldDataset d;
    d.name = id;
    d.metadata.sourceSolver = "test.closed-form";
    d.metadata.sourceResult = "test";
    d.metadata.quantity = {id, id, unit};
    d.metadata.spacing = 1.0 / (n - 1);
    d.metadata.computedPrecision = "double";
    d.metadata.provenance = Provenance::Synthetic;
    d.metadata.declareUnknown("uncertainty", "constructed");
    if (times.size() > 1) {
        d.metadata.time.kind = TimeKind::Series;
        d.metadata.time.origin = "the start";
    }
    d.geometry = std::make_shared<const Geometry>(Geometry::ofGrid(g));
    d.layout = rank == 0 ? ComponentLayout::scalar() : ComponentLayout::vector();
    for (double t : times) {
        std::array<std::vector<double>, 3> c;
        for (std::size_t i = 0; i < g.pointCount(); ++i) {
            const Vec3 v = f(d.geometry->position(i), t);
            for (int k = 0; k < 3; ++k)
                c[static_cast<std::size_t>(k)].push_back(v(k));
        }
        FieldFrame frame;
        frame.time = t;
        for (int k = 0; k < (rank == 0 ? 1 : 3); ++k)
            frame.components.push_back(ValueView::own(c[static_cast<std::size_t>(k)]));
        d.frames.push_back(frame);
    }
    return d;
}

}  // namespace

TEST(VisualizationExploration, AProbeReadsEveryDatasetWithItsUnitsAndSource)
{
    const FieldDataset t = cube(5, "temperature", "K", 0, [](const Vec3& p, double time) { return Vec3(300.0 + 10.0 * p.x() + time, 0, 0); }, {0.0, 1.0});
    const FieldDataset v = cube(5, "velocity", "m/s", 1, [](const Vec3& p, double) { return Vec3(p.y(), -p.x(), 0.5); });
    const Probe p = probe({&t, &v}, Vec3(0.3, 0.6, 0.2), 0.5);
    ASSERT_EQ(p.readings.size(), 2u);
    EXPECT_TRUE(p.readings[0].valid);
    EXPECT_EQ(p.readings[0].unit, "K");
    EXPECT_NEAR(p.readings[0].values[0].real(), 303.0, 1e-12);  // the frame at t = 0 (at or before 0.5 s)
    EXPECT_DOUBLE_EQ(p.readings[0].time, 0.0);
    EXPECT_FALSE(p.readings[0].timeInterpolated);
    EXPECT_EQ(p.readings[1].labels, (std::vector<std::string>{"x", "y", "z"}));
    EXPECT_NEAR(p.readings[1].values[1].real(), -0.3, 1e-12);
    EXPECT_EQ(p.readings[1].source, "test.closed-form / test");
    EXPECT_FALSE(p.readings[1].uncertainty.empty());  // "not stated: constructed"
    const Probe interpolated = probe({&t}, Vec3(0.3, 0.6, 0.2), 0.5, TimeReading::LinearBetweenFrames);
    EXPECT_NEAR(interpolated.readings[0].values[0].real(), 303.5, 1e-12);
    EXPECT_TRUE(interpolated.readings[0].timeInterpolated);
    const Probe outside = probe({&t}, Vec3(2, 2, 2));
    EXPECT_FALSE(outside.readings[0].valid);
    EXPECT_FALSE(outside.readings[0].reason.empty());
    // A profile along a path.
    auto profile = profileAlong(t, {Vec3(0, 0.5, 0.5), Vec3(1, 0.5, 0.5)}, 0.1);
    ASSERT_TRUE(profile) << profile.message();
    EXPECT_EQ(profile.value().points.size(), 11u);
    EXPECT_NEAR(profile.value().values[4][0].real(), 304.0, 1e-12);
    EXPECT_NEAR(profile.value().distance.back(), 1.0, 1e-12);
}

TEST(VisualizationExploration, LinkedViewsAndTheTimelineStayInStep)
{
    LinkedState state;
    std::vector<std::string> heard;
    const int a = state.listen([&](const std::string& what) { heard.push_back("a:" + what); });
    state.listen([&](const std::string& what) { heard.push_back("b:" + what); });
    state.setTime(1.5);
    state.setTime(1.5);  // no change, no notice
    state.forget(a);
    state.setSelection("layer-1");
    EXPECT_EQ(heard, (std::vector<std::string>{"a:time", "b:time", "b:selection"}));
    Timeline t(0.0, 2.0);
    t.setSpeed(0.5);
    t.play();
    EXPECT_DOUBLE_EQ(t.advance(1.0), 0.5);
    t.bookmark("focus");
    EXPECT_DOUBLE_EQ(t.advance(10.0), 2.0);  // the end without a loop: stops there
    EXPECT_FALSE(t.playing());
    t.setLoop(true);
    t.play();
    EXPECT_NEAR(t.advance(1.0), 0.5, 1e-12);  // 2.5 wraps to 0.5
    t.setReverse(true);
    EXPECT_NEAR(t.advance(2.0), 1.5, 1e-12);  // backwards by 1, wrapping below 0
    t.pause();
    const std::vector<double> frames = {0.0, 0.4, 0.8, 1.2, 1.6, 2.0};
    t.stepForward(frames);
    EXPECT_DOUBLE_EQ(t.time(), 1.6);
    t.stepBackward(frames);
    t.stepBackward(frames);
    EXPECT_DOUBLE_EQ(t.time(), 0.8);  // two recorded instants back
    EXPECT_DOUBLE_EQ(t.jumpTo("focus").value(), 0.5);
    EXPECT_FALSE(t.jumpTo("nowhere"));
    t.scrub(7.0);
    EXPECT_DOUBLE_EQ(t.time(), 2.0);
}

TEST(VisualizationExploration, DifferencesAndMeasurementsAgreeWithClosedForms)
{
    const FieldDataset a = cube(5, "pressure", "Pa", 0, [](const Vec3& p, double) { return Vec3(2.0 * p.x(), 0, 0); });
    const FieldDataset b = cube(9, "pressure", "kPa", 0, [](const Vec3& p, double) { return Vec3(0.001 * (p.x() + p.y()), 0, 0); });
    auto d = difference(a, b);
    ASSERT_TRUE(d) << d.message();
    for (std::size_t t = 0; t < d.value().tupleCount(); t += 7) {
        const Vec3 p = d.value().geometry->position(t);
        EXPECT_NEAR(d.value().real(0, t), 2.0 * p.x() - (p.x() + p.y()), 1e-9);
    }
    EXPECT_EQ(d.value().metadata.provenance, Provenance::Derived);
    // Two runs recorded at the same instants are compared instant by instant; different instants are refused.
    const auto run = [](double k, std::vector<double> times) {
        return cube(3, "pressure", "Pa", 0, [k](const Vec3& p, double t) { return Vec3(k * (1.0 + t) * p.x(), 0, 0); }, times);
    };
    auto series = difference(run(1.0, {0.0, 1.0, 2.0}), run(0.5, {0.0, 1.0, 2.0}));
    ASSERT_TRUE(series) << series.message();
    ASSERT_EQ(series.value().frames.size(), 3u);
    EXPECT_EQ(series.value().metadata.time.kind, TimeKind::Series);
    EXPECT_DOUBLE_EQ(series.value().frames[2].time, 2.0);
    EXPECT_NEAR(series.value().real(2, 2), 0.5 * 3.0 * 1.0, 1e-12);  // the sample at x = 1 of the instant t = 2
    EXPECT_FALSE(difference(run(1.0, {0.0, 1.0, 2.0}), run(0.5, {0.0, 1.5, 2.0})));
    EXPECT_DOUBLE_EQ(distance(Vec3(0, 0, 0), Vec3(3, 4, 0)), 5.0);
    EXPECT_NEAR(angle(Vec3(1, 0, 0), Vec3::Zero(), Vec3(0, 2, 0)), 1.5707963267948966, 1e-15);
    EXPECT_NEAR(polygonArea({Vec3(0, 0, 1), Vec3(2, 0, 1), Vec3(2, 3, 1), Vec3(0, 3, 1)}).value(), 6.0, 1e-12);
    EXPECT_FALSE(polygonArea({Vec3(0, 0, 0), Vec3(1, 0, 0), Vec3(1, 1, 0), Vec3(0, 1, 1)}));
    // The unit cube as 12 outward triangles encloses 1 m^3.
    const std::vector<Vec3> c = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}};
    const std::vector<std::array<std::uint32_t, 3>> faces = {{0, 2, 1}, {0, 3, 2}, {4, 5, 6}, {4, 6, 7}, {0, 1, 5}, {0, 5, 4},
                                                            {1, 2, 6}, {1, 6, 5}, {2, 3, 7}, {2, 7, 6}, {3, 0, 4}, {3, 4, 7}};
    EXPECT_NEAR(enclosedVolume(c, faces).value(), 1.0, 1e-12);
    EXPECT_FALSE(enclosedVolume(c, {faces.begin(), faces.end() - 1}));  // not closed
    // F = (y, x, 0) = grad(x y): the line integral from (0,0) to (1,1) is 1 along any path.
    const FieldDataset gradient = cube(5, "field", "V/m", 1, [](const Vec3& p, double) { return Vec3(p.y(), p.x(), 0); });
    EXPECT_NEAR(lineIntegral(gradient, 0, {Vec3(0, 0, 0.5), Vec3(1, 0, 0.5), Vec3(1, 1, 0.5)}, 0.05).value(), 1.0, 1e-12);
    EXPECT_NEAR(lineIntegral(gradient, 0, {Vec3(0, 0, 0.5), Vec3(1, 1, 0.5)}, 0.05).value(), 1.0, 1e-3);  // trapezoid on x^2-like terms
    // The flux of F = (x, 0, 0) through the cube's surface is its divergence (1) times the volume.
    const FieldDataset radial = cube(5, "flux", "W/m^2", 1, [](const Vec3& p, double) { return Vec3(p.x(), 0, 0); });
    std::vector<Vec3> inside = c;
    for (Vec3& p : inside)
        p = 0.25 * Vec3::Ones() + 0.5 * p;  // a cube of 0.5 m inside the data
    EXPECT_NEAR(surfaceIntegral(radial, 0, inside, faces).value(), 0.125, 1e-12);
    // The integral of 2 x over the unit cube is 1.
    EXPECT_NEAR(volumeIntegral(a, 0).value(), 1.0, 1e-12);
}
