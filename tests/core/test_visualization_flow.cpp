// Flow lines and LIC (REQ-CHAT-20261128-017, RES-VIS-030..034, ADR-000260) against closed forms:
// the streamlines of a rigid rotation are circles (and the time of flight is the angle over the
// angular speed), Dormand-Prince meets its tolerance where fixed-step RK4 of a coarse step does
// not, a uniform field's streamline is straight and stops at the boundary, pathlines of a
// time-dependent uniform flow integrate the velocity exactly, a streakline of a flow that
// changes direction differs from the pathline, tracers move by the time of flight, and the LIC
// texture is correlated along the field and not across it.
#include "visualization/FlowLines.h"
#include "visualization/Performance.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>

using namespace resonant;
using namespace resonant::visualization;

namespace {

constexpr double kPiValue = 3.14159265358979323846;

Metadata metadata(const std::string& id, const std::string& unit)
{
    Metadata m;
    m.sourceSolver = "test.closed-form";
    m.sourceResult = "test";
    m.quantity = {id, id, unit};
    m.spacing = 0.1;
    m.computedPrecision = "double";
    m.provenance = Provenance::Synthetic;
    m.declareUnknown("uncertainty", "constructed values");
    return m;
}

// v(x, y, t) on an n x n grid over [-1, 1]^2 at the given times (a series when more than one).
template <typename F>
FieldDataset planeVector(int n, F&& v, const std::vector<double>& times = {0.0}, const std::string& unit = "m/s")
{
    StructuredGrid g;
    g.origin = Vec3(-1, -1, 0);
    g.axisU = Vec3(2, 0, 0);
    g.axisV = Vec3(0, 2, 0);
    g.nu = g.nv = n;
    FieldDataset d;
    d.name = "flow";
    d.metadata = metadata("velocity", unit);
    if (times.size() > 1) {
        d.metadata.time.kind = TimeKind::Series;
        d.metadata.time.origin = "the start";
    }
    d.geometry = std::make_shared<const Geometry>(Geometry::ofGrid(g));
    d.layout = ComponentLayout::vector();
    for (double t : times) {
        std::vector<double> x, y, z;
        for (std::size_t i = 0; i < g.pointCount(); ++i) {
            const Vec3 p = d.geometry->position(i);
            const Vec3 w = v(p, t);
            x.push_back(w.x());
            y.push_back(w.y());
            z.push_back(w.z());
        }
        d.frames.push_back({t, {ValueView::own(x), ValueView::own(y), ValueView::own(z)}});
    }
    return d;
}

}  // namespace

TEST(VisualizationFlow, TheStreamlinesOfARigidRotationAreCirclesWithTheirTimeOfFlight)
{
    // v = omega (-y, x): bilinear interpolation reproduces it exactly; the streamline through (r, 0) is the circle of radius r.
    const double omega = 2.0;
    const FieldDataset d = planeVector(21, [&](const Vec3& p, double) { return Vec3(-omega * p.y(), omega * p.x(), 0.0); });
    FlowOptions o;
    o.direction = FlowDirection::Forward;
    o.maximumLength = 2.0 * kPiValue * 0.5;  // one turn
    o.tolerance = 1e-6;
    auto set = streamlines(d, 0, {Vec3(0.5, 0, 0)}, o);
    ASSERT_TRUE(set) << set.message();
    const FlowLine& line = set.value().lines.front();
    ASSERT_GT(line.points.size(), 10u);
    double worst = 0.0;
    for (const Vec3& p : line.points)
        worst = std::max(worst, std::abs(p.head<2>().norm() - 0.5));
    EXPECT_LT(worst, 1e-5);
    EXPECT_EQ(line.forwardEnd, Termination::MaximumLength);
    // Time of flight: the angle travelled over omega (s = r theta, |v| = omega r: tau = s / (omega r)).
    const double s = line.parameter.back();
    EXPECT_NEAR(line.timeOfFlight.back(), s / (omega * 0.5), 1e-6);
    EXPECT_NE(set.value().notes.back().find("time a massless tracer needs"), std::string::npos);

    // A coarse fixed-step RK4 drifts more than the adaptive pair at its tolerance (both on the same circle).
    FlowOptions coarse = o;
    coarse.integrator = Integrator::RungeKutta4;
    coarse.step = 0.3;
    auto rk4 = streamlines(d, 0, {Vec3(0.5, 0, 0)}, coarse);
    ASSERT_TRUE(rk4);
    double drift = 0.0;
    for (const Vec3& p : rk4.value().lines.front().points)
        drift = std::max(drift, std::abs(p.head<2>().norm() - 0.5));
    EXPECT_GT(drift, worst);
    EXPECT_LT(drift, 1e-2);  // fourth order: still close
}

TEST(VisualizationFlow, AUniformFieldGivesStraightLinesThatStopAtTheBoundaryBothWays)
{
    const FieldDataset d = planeVector(11, [](const Vec3&, double) { return Vec3(3.0, 4.0, 0.0); }, {0.0}, "V/m");
    auto set = streamlines(d, 0, {Vec3(0, 0, 0)}, {});
    ASSERT_TRUE(set) << set.message();
    const FlowLine& line = set.value().lines.front();
    EXPECT_EQ(line.forwardEnd, Termination::LeftDomain);
    EXPECT_EQ(line.backwardEnd, Termination::LeftDomain);
    const Vec3 dir(0.6, 0.8, 0.0);
    for (const Vec3& p : line.points)
        EXPECT_NEAR((p - dir * p.dot(dir)).norm(), 0.0, 1e-12);
    // It ends within one step of the boundary y = +-1 (at x = +-0.75), on both sides of the seed.
    EXPECT_GT(line.points.back().y(), 1.0 - 0.06);
    EXPECT_LT(line.points.front().y(), -1.0 + 0.06);
    EXPECT_LT(line.points[line.seedIndex].norm(), 1e-12);
    EXPECT_LT(line.parameter.front(), 0.0);  // backward arc length is negative
    // An electric field is not a velocity: its time of flight is a parameter, and pathlines refuse it.
    EXPECT_NE(set.value().notes.back().find("is a parameter"), std::string::npos);
    // A seed outside the data gives an empty line with the reason.
    auto outside = streamlines(d, 0, {Vec3(3, 3, 0)}, {});
    ASSERT_TRUE(outside);
    EXPECT_TRUE(outside.value().lines.front().points.empty());
    EXPECT_EQ(outside.value().lines.front().forwardEnd, Termination::LeftDomain);
    // Stagnation stops a line.
    const FieldDataset sink = planeVector(11, [](const Vec3& p, double) { return Vec3(-p.x(), -p.y(), 0.0); });
    FlowOptions o;
    o.direction = FlowDirection::Forward;
    o.minimumSpeed = 0.05;
    auto toCentre = streamlines(sink, 0, {Vec3(0.8, 0, 0)}, o);
    ASSERT_TRUE(toCentre);
    EXPECT_EQ(toCentre.value().lines.front().forwardEnd, Termination::Stagnation);
    EXPECT_LT(toCentre.value().lines.front().points.back().norm(), 0.06);
}

TEST(VisualizationFlow, PathlinesIntegrateATimeDependentFlowAndDifferFromStreaklines)
{
    // u = (0.5, t) m/s on frames t = 0, 0.25, ... 1: linear in time, so the frames' linear interpolation is exact.
    std::vector<double> times;
    for (int k = 0; k <= 4; ++k)
        times.push_back(0.25 * k);
    const FieldDataset d = planeVector(11, [](const Vec3&, double t) { return Vec3(0.5, t, 0.0); }, times);
    auto paths = pathlines(d, {Vec3(-0.8, -0.8, 0)}, 0.0, 1.0, {});
    ASSERT_TRUE(paths) << paths.message();
    const FlowLine& p = paths.value().lines.front();
    EXPECT_EQ(p.forwardEnd, Termination::MaximumTime);
    // x(t) = -0.8 + 0.5 t, y(t) = -0.8 + t^2 / 2.
    for (std::size_t i = 0; i < p.points.size(); ++i) {
        const double t = p.parameter[i];
        EXPECT_NEAR(p.points[i].x(), -0.8 + 0.5 * t, 1e-9);
        EXPECT_NEAR(p.points[i].y(), -0.8 + 0.5 * t * t, 1e-6);
    }
    EXPECT_NEAR(p.parameter.back(), 1.0, 1e-12);
    // The streakline at t = 1 from the same seed: the particle released at tau is at
    // (-0.8 + 0.5 (1 - tau), -0.8 + (1 - tau^2) / 2) - a different curve from the pathline.
    auto streak = streaklines(d, {Vec3(-0.8, -0.8, 0)}, 0.0, 1.0, 0.1, {});
    ASSERT_TRUE(streak) << streak.message();
    const FlowLine& s = streak.value().lines.front();
    ASSERT_EQ(s.points.size(), 11u);
    for (std::size_t i = 0; i + 1 < s.points.size(); ++i) {
        const double tau = s.parameter[i];
        EXPECT_NEAR(s.points[i].x(), -0.8 + 0.5 * (1.0 - tau), 1e-9);
        EXPECT_NEAR(s.points[i].y(), -0.8 + 0.5 * (1.0 - tau * tau), 1e-6);
    }
    EXPECT_GT((s.points[5] - p.points[p.points.size() / 2]).norm(), 0.01);
    // Pathlines need a series and a velocity.
    const FieldDataset steady = planeVector(11, [](const Vec3&, double) { return Vec3(1, 0, 0); });
    auto refused = pathlines(steady, {Vec3(0, 0, 0)}, 0.0, 1.0, {});
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("streamlines, not pathlines"), std::string::npos);
    const FieldDataset field = planeVector(11, [](const Vec3&, double t) { return Vec3(1, t, 0); }, times, "V/m");
    EXPECT_FALSE(pathlines(field, {Vec3(0, 0, 0)}, 0.0, 1.0, {}));
}

TEST(VisualizationFlow, TracersMoveAlongStreamlinesByTheirTimeOfFlight)
{
    // Uniform 0.5 m/s along x from x = -1: a tracer advances 0.5 m per second of animation.
    const FieldDataset d = planeVector(11, [](const Vec3&, double) { return Vec3(0.5, 0.0, 0.0); });
    FlowOptions o;
    o.direction = FlowDirection::Forward;
    auto set = streamlines(d, 0, {Vec3(-1.0, 0.0, 0)}, o);
    ASSERT_TRUE(set);
    auto tracers = streamlineTracers(set.value(), "flow", 1, 3, 0.4);
    ASSERT_TRUE(tracers) << tracers.message();
    EXPECT_FALSE(tracers.value().simulated);
    EXPECT_EQ(tracers.value().tracedField, "flow");
    ASSERT_EQ(tracers.value().frames.size(), 3u);
    const double x0 = tracers.value().position(0, 0).x();
    EXPECT_NEAR(tracers.value().position(1, 0).x() - x0, 0.2, 1e-6);
    EXPECT_NEAR(tracers.value().position(2, 0).x() - x0, 0.4, 1e-6);
    EXPECT_NE(tracers.value().metadata.derivation.front().find("time of flight"), std::string::npos);
}

TEST(VisualizationFlow, TheLicTextureIsCorrelatedAlongTheFieldAndNotAcrossIt)
{
    const FieldDataset d = planeVector(9, [](const Vec3&, double) { return Vec3(1.0, 0.0, 0.0); });
    LicOptions o;
    o.width = o.height = 64;
    o.kernelLength = 0.3;
    auto lic = lineIntegralConvolution(d, 0, o);
    ASSERT_TRUE(lic) << lic.message();
    EXPECT_EQ(lic.value().metadata.quantity.unit, "1");
    EXPECT_EQ(lic.value().metadata.provenance, Provenance::Derived);
    const auto value = [&](int i, int j) { return lic.value().real(0, static_cast<std::size_t>(i) + 64u * static_cast<std::size_t>(j)); };
    // Correlation between neighbours two texels apart, along x (the field) and along y (across it).
    const auto correlation = [&](int di, int dj) {
        double sab = 0, sa = 0, sb = 0, saa = 0, sbb = 0;
        int n = 0;
        for (int j = 8; j < 56; ++j)
            for (int i = 8; i < 56; ++i) {
                const double a = value(i, j), b = value(i + di, j + dj);
                sab += a * b;
                sa += a;
                sb += b;
                saa += a * a;
                sbb += b * b;
                ++n;
            }
        const double cov = sab / n - sa / n * sb / n;
        return cov / std::sqrt((saa / n - sa * sa / n / n) * (sbb / n - sb * sb / n / n));
    };
    EXPECT_GT(correlation(2, 0), 0.8);
    EXPECT_LT(std::abs(correlation(0, 2)), 0.3);
    // The same noise seed gives the same texture; animated frames (phases) differ.
    auto again = lineIntegralConvolution(d, 0, o);
    EXPECT_EQ(again.value().real(0, 1000), lic.value().real(0, 1000));
    o.periodicKernel = true;
    o.phase = 0.25;
    auto a = lineIntegralConvolution(d, 0, o);
    o.phase = 0.5;
    auto b = lineIntegralConvolution(d, 0, o);
    ASSERT_TRUE(a && b);
    double change = 0.0;
    for (std::size_t t = 0; t < 4096; ++t)
        change += std::abs(a.value().real(0, t) - b.value().real(0, t));
    EXPECT_GT(change / 4096, 0.005);
}

// REQ-CHAT-20261203-003: a streamline layer seeded over a whole two-dimensional field had no point
// budget - every 4th sample seeded, each line traced up to ten times the field's extent both ways -
// so a large field ran without bound and hung the application. Seeds over a whole dataset are
// limited to a line budget (seedsAcross) and a set to a point budget (FlowOptions::maximumPoints):
// the work is bounded whatever the field's size, a budgeted line is exactly the beginning of the
// line the field gives, and the set says what it left out.
TEST(VisualizationFlow, AStreamlineSetKeepsWithinItsBudgetsWhateverTheFieldsSizeAndSaysWhatItLeftOut)
{
    // A rigid rotation on 801 x 801 samples: every streamline is a closed circle, so without a budget
    // each one runs to its maximum length (ten times the extent) both ways.
    const FieldDataset d = planeVector(801, [](const Vec3& p, double) { return Vec3(-p.y(), p.x(), 0.0); });
    const Budget budget;
    // The line budget: every 4th sample would give 201 x 201 seeds; the stride is raised until at most
    // the budget's lines remain, and the seeding says so.
    const Seeding seeding = seedsAcross(*d.geometry, 4, budget.streamlines);
    EXPECT_EQ(seeding.requested, 201u * 201u);
    EXPECT_LE(seeding.seeds.size(), budget.streamlines);
    EXPECT_GT(seeding.seeds.size(), budget.streamlines / 2);  // the smallest stride that fits, not a coarser one
    EXPECT_GT(seeding.stride, 4);
    EXPECT_NE(seeding.notice.find("line budget"), std::string::npos) << seeding.notice;
    EXPECT_TRUE(seedsAcross(*d.geometry, 4, 0).notice.empty());  // no limit, nothing to say
    EXPECT_EQ(seedsAcross(*d.geometry, 400, budget.streamlines).seeds.size(), 9u);  // within the budget: as asked

    // The point budget: the lines share it evenly, so the set keeps within it, every seed is traced,
    // and the lines cut at their share end with that reason.
    FlowOptions o;
    o.maximumPoints = budget.streamlinePoints;
    auto set = streamlines(d, 0, seeding.seeds, o);
    ASSERT_TRUE(set) << set.message();
    EXPECT_LE(set.value().pointCount(), budget.streamlinePoints);
    EXPECT_EQ(set.value().seeds, seeding.seeds.size());
    EXPECT_EQ(set.value().traced, seeding.seeds.size());
    EXPECT_GT(set.value().cut, 0u);
    EXPECT_TRUE(set.value().truncated());
    std::size_t cut = 0;
    for (const FlowLine& l : set.value().lines) {
        EXPECT_LE(l.points.size(), budget.streamlinePoints / seeding.seeds.size());
        cut += l.forwardEnd == Termination::PointBudget || l.backwardEnd == Termination::PointBudget;
        // Truncated, not distorted: the points stay on the seed's circle.
        for (const Vec3& p : l.points)
            ASSERT_NEAR(p.norm(), l.seed.norm(), 1e-3 * std::max(l.seed.norm(), 0.01));
    }
    EXPECT_EQ(cut, set.value().cut);
    EXPECT_NE(set.value().budgetNotice.find("their share of"), std::string::npos) << set.value().budgetNotice;
    EXPECT_NE(std::find(set.value().notes.begin(), set.value().notes.end(), set.value().budgetNotice), set.value().notes.end());

    // A budgeted line is the beginning of the full line: the same points around the seed (seeds whose
    // circles lie inside the field, so the full lines run to their maximum length).
    const std::vector<Vec3> three{Vec3(0.2, 0.0, 0.0), Vec3(0.5, 0.1, 0.0), Vec3(-0.3, 0.4, 0.0)};
    FlowOptions small;
    small.maximumPoints = 3 * 101;  // 50 steps each way
    auto cutLines = streamlines(d, 0, three, small);
    auto fullLines = streamlines(d, 0, three, FlowOptions{});
    ASSERT_TRUE(cutLines && fullLines);
    EXPECT_FALSE(fullLines.value().truncated());
    EXPECT_TRUE(fullLines.value().budgetNotice.empty());
    for (std::size_t i = 0; i < three.size(); ++i) {
        const FlowLine& c = cutLines.value().lines[i];
        const FlowLine& f = fullLines.value().lines[i];
        EXPECT_EQ(f.forwardEnd, Termination::MaximumLength);
        ASSERT_EQ(c.points.size(), 101u);
        EXPECT_EQ(c.forwardEnd, Termination::PointBudget);
        EXPECT_EQ(c.backwardEnd, Termination::PointBudget);
        for (std::size_t k = 0; k < c.points.size(); ++k)
            EXPECT_TRUE(c.points[k].isApprox(f.points[f.seedIndex - c.seedIndex + k], 1e-12)) << i << " " << k;
    }

    // More seeds than the budget gives lines of kMinimumPointsPerLine: every n-th seed is traced, and said so.
    FlowOptions tight;
    tight.maximumPoints = 10 * kMinimumPointsPerLine;
    const std::vector<Vec3> hundred(seeding.seeds.begin(), seeding.seeds.begin() + 100);
    auto few = streamlines(d, 0, hundred, tight);
    ASSERT_TRUE(few);
    EXPECT_EQ(few.value().traced, 10u);
    EXPECT_EQ(few.value().lines.size(), 10u);
    EXPECT_LE(few.value().pointCount(), tight.maximumPoints);
    EXPECT_NE(few.value().budgetNotice.find("every 10th seed traced (10 lines of 100 seeds)"), std::string::npos) << few.value().budgetNotice;
    // The budgets are part of the view's budget and its configuration.
    Budget changed;
    changed.streamlines = 12;
    changed.streamlinePoints = 345;
    const Budget back = budgetFromJson(toJson(changed));
    EXPECT_EQ(back.streamlines, 12u);
    EXPECT_EQ(back.streamlinePoints, 345u);
}
