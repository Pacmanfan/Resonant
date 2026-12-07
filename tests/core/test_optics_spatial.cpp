// Distributions without pictures, energy in a volume and spatial targets (REQ-CHAT-20261206-005,
// RES-COPT-025, RES-COPT-026, RES-COPT-027, demonstrations F and G). Set RESONANT_OPTICS_OUTPUT to
// a folder to keep the pictures and reports.
#include "optics/OpticalAnalysis.h"
#include "optics/SpatialDesign.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <memory>

using namespace resonant;
using namespace resonant::optics;
using nlohmann::json;

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kC = 299792458.0;

json example(const std::string& name)
{
    std::ifstream f(std::string(RESONANT_SOURCE_DIR) + "/examples/optics/" + name);
    return json::parse(f);
}

std::string examples()
{
    return std::string(RESONANT_SOURCE_DIR) + "/examples/optics";
}

const char* outputFolder()
{
    return std::getenv("RESONANT_OPTICS_OUTPUT");
}

CompiledScene compiled(const json& j)
{
    auto scene = OpticalScene::fromJson(j);
    EXPECT_TRUE(scene) << scene.message();
    auto c = compile(scene.value());
    EXPECT_TRUE(c) << c.message();
    return c.take();
}

json beam(double size, double power = 1.0)
{
    return {{"id", "beam"},
            {"kind", "directional"},
            {"power", power},
            {"spectrum", 550e-9},
            {"position", {0, 0, -0.1}},
            {"direction", {0, 0, 1}},
            {"aperture", {{"shape", "rectangle"}, {"width", size}, {"height", size}}}};
}

// Demonstration F at preview fidelity with `selected` as its target.
DesignResult designF(const std::string& selected)
{
    json j = example("f-focal-patterns.json");
    j["selected"] = selected;
    j["settings"]["fidelity"] = "preview";
    auto spec = DesignSpec::fromJson(j, examples());
    EXPECT_TRUE(spec) << spec.message();
    auto r = runDesign(spec.value());
    EXPECT_TRUE(r) << r.message();
    if (const char* out = outputFolder()) {
        EXPECT_TRUE(writeDesignOutputs(r.value(), std::string(out) + "/f-" + selected));
    }
    return r.take();
}

class OpticsSpatial : public ::testing::Test {
protected:
    // Demonstration G as given, at preview fidelity, designed once for the tests that read it.
    static void SetUpTestSuite()
    {
        json j = example("g-volumetric-caustics.json");
        j["settings"]["fidelity"] = "preview";
        auto spec = SpatialSpec::fromJson(j, examples());
        ASSERT_TRUE(spec) << spec.message();
        auto r = runSpatialDesign(spec.value());
        ASSERT_TRUE(r) << r.message();
        g_ = std::make_unique<SpatialResult>(r.take());
        if (const char* out = outputFolder()) {
            EXPECT_TRUE(writeSpatialOutputs(*g_, std::string(out) + "/g-volumetric-caustics"));
        }
    }
    static void TearDownTestSuite() { g_.reset(); }
    static const json& part(const std::string& id)
    {
        for (const SpatialPartResult& p : g_->parts)
            if (p.part.id == id)
                return p.metrics;
        static const json none;
        ADD_FAILURE() << "no part " << id;
        return none;
    }
    static std::unique_ptr<SpatialResult> g_;
};
std::unique_ptr<SpatialResult> OpticsSpatial::g_;
}  // namespace

TEST(OpticsSpatialGenerators, GeneratorsMakeDistributionsWithoutPictures)
{
    const int n = 120;
    const double size = 0.12, cell = size / n;
    auto make = [&](const json& spec) {
        auto t = makeTargetDistribution(spec, n, n, size, size);
        EXPECT_TRUE(t) << t.message();
        return t.take();
    };
    auto at = [&](const TargetDistribution& t, double x, double y) {
        const int i = std::clamp(int(std::floor((x + 0.5 * size) / cell)), 0, n - 1);
        const int j = std::clamp(int(std::floor((y + 0.5 * size) / cell)), 0, n - 1);
        return t.values[std::size_t(j) * n + i];
    };
    // Focal points: each where it is asked to be, with its own power (the peak of a Gaussian spot of
    // power P and radius r is P / r^2).
    const TargetDistribution points = make(
        {{"kind", "points"},
         {"points", {{{"position", {-0.03, 0.02}}, {"power", 1.0}, {"radius", 0.004}}, {{"position", {0.03, -0.02}}, {"power", 0.5}, {"radius", 0.004}}}}});
    EXPECT_NEAR(at(points, -0.03, 0.02), 1.0, 0.05);
    EXPECT_NEAR(at(points, 0.03, -0.02), 0.5, 0.05);
    EXPECT_LT(at(points, 0.0, 0.0), 1e-3);
    // A grid of 3 x 3 spots: nine maxima at the pitch.
    const TargetDistribution grid = make({{"kind", "grid"}, {"rows", 3}, {"columns", 3}, {"center", {0, 0}}, {"pitch", {0.03, 0.03}}, {"radius", 0.003}});
    int maxima = 0;
    for (int j = 1; j < n - 1; ++j)
        for (int i = 1; i < n - 1; ++i) {
            const double v = grid.values[std::size_t(j) * n + i];
            bool isMax = v > 0.5;
            // A plateau (a spot centred on a cell corner) counts once: its first cell in scan order.
            for (int dj = -1; dj <= 1 && isMax; ++dj)
                for (int di = -1; di <= 1 && isMax; ++di) {
                    if (!di && !dj)
                        continue;
                    const double w = grid.values[std::size_t(j + dj) * n + i + di];
                    const bool before = dj < 0 || (dj == 0 && di < 0);
                    if (before ? w >= v : w > v)
                        isMax = false;
                }
            maxima += isMax ? 1 : 0;
        }
    EXPECT_EQ(maxima, 9);
    EXPECT_GT(at(grid, 0.03, -0.03), 0.9);
    EXPECT_NE(grid.description.find("grid"), std::string::npos);
    // A ring, a rectangle and a line: lit where drawn, in proportion to their areas.
    const TargetDistribution ring = make({{"kind", "shapes"}, {"shapes", {{{"type", "ring"}, {"center", {0, 0}}, {"radius", 0.04}, {"width", 0.008}}}}});
    EXPECT_NEAR(ring.litFraction(), kPi * (0.04 * 0.04 - 0.032 * 0.032) / (size * size), 0.01);
    EXPECT_GT(at(ring, 0.036, 0.0), 0.9);
    EXPECT_LT(at(ring, 0.0, 0.0), 1e-9);
    const TargetDistribution rect = make({{"kind", "shapes"}, {"shapes", {{{"type", "rectangle"}, {"center", {0, 0}}, {"size", {0.07, 0.045}}}}}});
    EXPECT_NEAR(rect.litFraction(), 0.07 * 0.045 / (size * size), 0.01);
    const TargetDistribution line =
        make({{"kind", "shapes"}, {"shapes", {{{"type", "line"}, {"points", {{-0.045, -0.02}, {0.045, 0.02}}}, {"width", 0.006}}}}});
    EXPECT_GT(at(line, 0.0, 0.0), 0.9);
    EXPECT_LT(at(line, 0.0, 0.03), 1e-9);
    // Separated regions of their own intensities, and a mask that says which cells are lit: the dim
    // region (0.3 of the peak) is below the automatic mask's half-peak threshold, but in the given one.
    json regions = {{"kind", "shapes"},
                    {"shapes",
                     {{{"type", "rectangle"}, {"center", {-0.03, 0.025}}, {"size", {0.035, 0.03}}, {"value", 1.0}},
                      {{"type", "rectangle"}, {"center", {0, -0.03}}, {"size", {0.07, 0.02}}, {"value", 0.3}}}}};
    const TargetDistribution automatic = make(regions);
    regions["mask"] = {{"shapes", {{{"type", "rectangle"}, {"center", {-0.03, 0.025}}, {"size", {0.035, 0.03}}},
                                   {{"type", "rectangle"}, {"center", {0, -0.03}}, {"size", {0.07, 0.02}}}}}};
    const TargetDistribution masked = make(regions);
    EXPECT_NEAR(at(masked, 0, -0.03), 0.3, 1e-9);
    EXPECT_NEAR(at(masked, -0.03, 0.025), 1.0, 1e-9);
    const std::size_t dim = std::size_t(std::floor((-0.03 + 0.06) / cell)) * n + std::size_t(n / 2);
    EXPECT_EQ(automatic.mask[dim], 0);
    EXPECT_EQ(masked.mask[dim], 1);
    EXPECT_NEAR(masked.litFraction(), (0.035 * 0.03 + 0.07 * 0.02) / (size * size), 0.01);
    // Errors say what is wrong.
    auto bad = makeTargetDistribution({{"kind", "grid"}, {"rows", 0}}, n, n, size, size);
    EXPECT_FALSE(bad);
}

TEST(OpticsSpatialGenerators, FocalPatternsAreDesignedAndValidated)
{
    // Demonstration F: three distributions that are not pictures, each designed by inverse design
    // and measured in the forward simulation.
    {
        const DesignResult r = designF("focal-points");
        const auto spots = analyseSpots(*r.finalTrace.map(r.spec.target.id), spotsOf(r.spec.distribution, 0.002));
        ASSERT_EQ(spots.size(), 4u);
        double held = 0;
        for (const SpotMetrics& s : spots) {
            // Each spot holds most of its share (a Gaussian spot holds 86.5 % within its radius),
            // centred where asked.
            EXPECT_GT(s.fraction, 0.6 * 0.865 * s.share) << s.id;
            EXPECT_LT(s.error, 0.25 * s.radius) << s.id;
            held += s.fraction;
        }
        EXPECT_GT(held, 0.55);
        // The flat plate puts almost nothing there.
        const auto before = analyseSpots(*r.initialTrace.map(r.spec.target.id), spotsOf(r.spec.distribution, 0.002));
        double heldBefore = 0;
        for (const SpotMetrics& s : before)
            heldBefore += s.fraction;
        EXPECT_LT(heldBefore, 0.1);
        // Their powers in the asked proportions: the upper-right spot has half the upper-left's.
        EXPECT_NEAR(spots[1].power / spots[0].power, 0.5, 0.15);
    }
    {
        // A thin ring at preview fidelity: its shape, with a faint haze over the rest of the screen.
        const DesignResult r = designF("ring");
        EXPECT_GT(r.finalMetrics.ncc, 0.7);
        EXPECT_GT(r.finalMetrics.ncc, r.initialMetrics.ncc + 0.3);
        EXPECT_GT(r.finalMetrics.maskPower, 0.6);
    }
    {
        // One spot: a Gaussian of 4 mm holds 86.5 % within its radius; the design comes close.
        const DesignResult r = designF("single-focus");
        const auto spots = analyseSpots(*r.finalTrace.map(r.spec.target.id), spotsOf(r.spec.distribution, 0.002));
        ASSERT_EQ(spots.size(), 1u);
        EXPECT_GT(spots[0].fraction, 0.8);
        EXPECT_LT(spots[0].error, 2e-4);
        EXPECT_NEAR(spots[0].rmsRadius, 0.004 / std::sqrt(2.0), 0.0005);  // a Gaussian's rms radius is r / sqrt(2)
    }
    // Illumination patterns: a rectangle, a line and separated regions of their own intensities.
    for (const char* name : {"rectangle", "line", "regions"}) {
        const DesignResult r = designF(name);
        EXPECT_GT(r.finalMetrics.ncc, 0.9) << name;
        EXPECT_GT(r.finalMetrics.ncc, r.initialMetrics.ncc + 0.5) << name;
        EXPECT_GT(r.finalMetrics.maskPower, 0.8) << name;
    }
    {
        const DesignResult r = designF("grid");
        const auto spots = analyseSpots(*r.finalTrace.map(r.spec.target.id), spotsOf(r.spec.distribution, 0.002));
        ASSERT_EQ(spots.size(), 9u);
        for (const SpotMetrics& s : spots) {
            EXPECT_GT(s.fraction, 0.5 * 0.865 * s.share) << s.id;
            EXPECT_LT(s.error, 0.3 * s.radius) << s.id;
        }
    }
}

TEST(OpticsSpatialVolume, TheFluenceOfACollimatedBeamIsItsIrradiance)
{
    // A 1 W beam, 40 x 40 mm, through a volume in vacuum: every voxel inside the beam has fluence
    // rate P/A and energy density P/(A c); the volume holds P L / c.
    const double P = 1.0, a = 0.04, L = 0.1;
    const json scene = {{"ambient", "vacuum"},
                        {"sources", {beam(a, P)}},
                        {"volumes", {{{"id", "box"}, {"center", {0, 0, 0.05}}, {"size", {0.02, 0.02, L}}, {"cells", {4, 4, 10}}}}},
                        {"targets", json::array()},
                        {"settings", {{"rays", 200000}}}};
    const TraceResult r = trace(compiled(scene));
    const FluenceGrid* g = r.volume("box");
    ASSERT_NE(g, nullptr);
    double worst = 0;
    for (std::size_t c = 0; c < g->cells(); ++c) {
        worst = std::max(worst, std::abs(g->fluenceRate(c) / (P / (a * a)) - 1));
        EXPECT_NEAR(g->energyDensity(c), g->fluenceRate(c) / kC, 1e-12 * g->fluenceRate(c) / kC);
        EXPECT_LT(g->relativeError(c), 0.05);
    }
    EXPECT_LT(worst, 0.06);  // 1/sqrt(the rays per voxel column, about 12 500) is 0.9 %
    // The whole volume's energy: the beam's power through its cross-section for L/c.
    EXPECT_NEAR(g->totalEnergy(), P * (0.02 * 0.02) / (a * a) * L / kC, 0.02 * P * (0.02 * 0.02) / (a * a) * L / kC);
    const json s = r.summary(compiled(scene));
    EXPECT_NE(s.at("volumes").at(0).at("quantities").get<std::string>().find("not irradiance"), std::string::npos);
    // In a medium of index n the same fluence carries n times the energy (it travels slower).
    json glass = scene;
    glass["ambient"] = "glass";
    glass["media"] = {{{"id", "glass"}, {"n", 1.5}, {"k", 0.0}}};
    const TraceResult rg = trace(compiled(glass));
    const FluenceGrid* gg = rg.volume("box");
    ASSERT_NE(gg, nullptr);
    EXPECT_NEAR(gg->totalEnergy() / g->totalEnergy(), 1.5, 0.01);
    // Slices and projections have the voxels' shape.
    EXPECT_EQ(g->slice('z', 3).nx, 4);
    EXPECT_EQ(g->slice('x', 0).ny, 10);
    EXPECT_EQ(g->projection('y').nx, 4);
}

TEST(OpticsSpatialVolume, ALensConcentratesEnergyAtItsFocus)
{
    // A biconvex N-BK7 lens (R = 50 mm both sides) in a 20 mm beam: thin-lens focal length
    // f = R / (2 (n - 1)), about 48 mm from the lens. The energy density peaks there, far above
    // its mean in the volume.
    const json scene = {{"ambient", "air"},
                        {"elements", {{{"type", "lens"}, {"id", "l"}, {"medium", "n-bk7"}, {"frontRadius", 0.05}, {"backRadius", 0.05}, {"center", {0, 0, 0}},
                                       {"diameter", 0.025}}}},
                        {"sources", {beam(0.02)}},
                        {"volumes", {{{"id", "v"}, {"center", {0, 0, 0.05}}, {"size", {0.01, 0.01, 0.06}}, {"cells", {21, 21, 60}}}}},
                        {"probes", {{{"id", "focus"}, {"position", {0, 0, 0.048}}, {"radius", 0.0015}}, {{"id", "aside"}, {"position", {0.004, 0, 0.048}}, {"radius", 0.0005}}}},
                        {"targets", json::array()},
                        {"settings", {{"rays", 200000}}}};
    const CompiledScene c = compiled(scene);
    const TraceResult r = trace(c);
    const FluenceGrid* g = r.volume("v");
    ASSERT_NE(g, nullptr);
    const long peak = g->peak();
    ASSERT_GE(peak, 0);
    const std::size_t pc = std::size_t(peak);
    const int k = int(pc / (std::size_t(g->nx) * g->ny));
    const Vec3 at = g->cellCentre(int(pc % std::size_t(g->nx)), int((pc / std::size_t(g->nx)) % std::size_t(g->ny)), k);
    const double n = c.media[c.medium("n-bk7")].index(550e-9).real();
    const double f = 0.05 / (2 * (n - 1));
    EXPECT_NEAR(at.x(), 0.0, 1e-3);
    EXPECT_NEAR(at.y(), 0.0, 1e-3);
    EXPECT_NEAR(at.z(), f, 0.006);  // spherical aberration moves the densest voxel toward the lens
    double mean = 0;
    for (std::size_t q = 0; q < g->cells(); ++q)
        mean += g->energyDensity(q);
    mean /= double(g->cells());
    EXPECT_GT(g->energyDensity(pc), 20 * mean);
    // Nearly all the power that passes the lens crosses the focal probe; little crosses beside it.
    const ProbeResult* focus = r.probe("focus");
    const ProbeResult* aside = r.probe("aside");
    ASSERT_NE(focus, nullptr);
    ASSERT_NE(aside, nullptr);
    EXPECT_GT(focus->power, 0.8 * (1 - 2 * 0.04));  // two Fresnel losses of about 4 %
    EXPECT_LT(aside->power, 0.05 * focus->power);
}

TEST(OpticsSpatialVolume, ProbesCountThePowerThatPasses)
{
    // A 1 W beam, 40 x 40 mm, along z: a probe of radius r on its axis receives the power of the rays
    // within r of it, P pi r^2 / A; one outside the beam receives nothing; two probes on one line each
    // receive the same rays.
    const double r0 = 0.005;
    const json scene = {{"ambient", "vacuum"},
                        {"sources", {beam(0.04)}},
                        {"probes",
                         {{{"id", "a"}, {"position", {0, 0, 0.05}}, {"radius", r0}},
                          {{"id", "b"}, {"position", {0, 0, 0.2}}, {"radius", r0}},
                          {{"id", "outside"}, {"position", {0.05, 0, 0.1}}, {"radius", r0}}}},
                        {"targets", json::array()},
                        {"settings", {{"rays", 200000}}}};
    const TraceResult r = trace(compiled(scene));
    const double expected = kPi * r0 * r0 / (0.04 * 0.04);
    ASSERT_NE(r.probe("a"), nullptr);
    EXPECT_NEAR(r.probe("a")->power, expected, 0.05 * expected);
    EXPECT_DOUBLE_EQ(r.probe("a")->power, r.probe("b")->power);
    EXPECT_EQ(r.probe("a")->branches, r.probe("b")->branches);
    EXPECT_DOUBLE_EQ(r.probe("outside")->power, 0.0);
    // Deterministic for any number of threads.
    json one = scene;
    one["settings"]["threads"] = 1;
    EXPECT_DOUBLE_EQ(trace(compiled(one)).probe("a")->power, r.probe("a")->power);
    // A probe needs a positive radius; volumes and probes have unique ids.
    json bad = scene;
    bad["probes"][0]["radius"] = 0.0;
    EXPECT_FALSE(OpticalScene::fromJson(bad));
    bad = scene;
    bad["probes"][1]["id"] = "a";
    auto parsed = OpticalScene::fromJson(bad);
    ASSERT_TRUE(parsed);
    EXPECT_FALSE(compile(parsed.value()));
}

TEST_F(OpticsSpatial, PointsAtSeveralDepthsAreReached)
{
    // Three focal points at 300, 450 and 600 mm, each served by its own tile of the plate: the probe
    // there receives most of the tile's power, far more than probes a quarter of the throw before and
    // after it along the beam (the light is concentrated at that depth), and across the beam the
    // energy density peaks at the point.
    const FluenceGrid& g = g_->trace.volumes.front();
    const double cell = std::max({g.cell.x(), g.cell.y(), g.cell.z()});
    for (const char* id : {"near", "middle", "far"}) {
        const json& m = part(id);
        ASSERT_TRUE(m.contains("probePower")) << id;
        EXPECT_GT(m.at("ofItsShare").get<double>(), 0.6) << id << ": " << m.dump();
        const json& depth = m.at("depth");
        EXPECT_GT(depth.at("at").get<double>(), 2.0 * depth.at("before").get<double>()) << id << ": " << depth.dump();
        EXPECT_GT(depth.at("at").get<double>(), 2.0 * depth.at("after").get<double>()) << id << ": " << depth.dump();
        ASSERT_TRUE(m.contains("peak")) << id;
        EXPECT_LT(m.at("peak").at("lateralDistance").get<double>(), cell) << id << ": " << m.at("peak").dump();
        EXPECT_GT(m.at("peak").at("concentration").get<double>(), 5.0) << id;
    }
    // The helix: a non-planar arrangement of points, each reached.
    int helix = 0;
    for (const SpatialPartResult& p : g_->parts) {
        if (p.part.curve != "helix")
            continue;
        ++helix;
        EXPECT_GT(p.metrics.at("ofItsShare").get<double>(), 0.5) << p.part.id;
    }
    EXPECT_EQ(helix, 5);
    // The tiles were joined, and the steps left at their seams are reported.
    EXPECT_GE(g_->seamRms, 0.0);
    EXPECT_TRUE(g_->report.at("element").contains("seamMax"));
    EXPECT_NE(g_->report.at("meaning").get<std::string>().find("not a three-dimensional image"), std::string::npos);
}

TEST_F(OpticsSpatial, AFocalLineIsConcentratedAlongItsLength)
{
    // The focal line along the axis from 350 to 550 mm: every probe along it receives light, none
    // far less than the others, and the energy density along it is well above the volume's mean.
    const json& m = part("focal-line");
    ASSERT_TRUE(m.contains("probePowers"));
    for (const json& w : m.at("probePowers"))
        EXPECT_GT(w.get<double>(), 0.0);
    EXPECT_GT(m.at("probeUniformity").get<double>(), 0.3) << m.dump();
    EXPECT_GT(m.at("concentration").get<double>(), 3.0) << m.dump();
}

TEST_F(OpticsSpatial, TwoPlanesReceiveTheirOwnDistributions)
{
    // Two detector planes at 350 and 600 mm, a ring and a cross: each plane's irradiance matches its
    // own distribution, and not the other's.
    const SpatialPartResult* nearPlane = nullptr;
    const SpatialPartResult* farPlane = nullptr;
    for (const SpatialPartResult& p : g_->parts) {
        if (p.part.id == "near-plane")
            nearPlane = &p;
        if (p.part.id == "far-plane")
            farPlane = &p;
    }
    ASSERT_NE(nearPlane, nullptr);
    ASSERT_NE(farPlane, nullptr);
    const double nccNear = nearPlane->metrics.at("metrics").at("ncc").get<double>();
    const double nccFar = farPlane->metrics.at("metrics").at("ncc").get<double>();
    EXPECT_GT(nccNear, 0.6) << nearPlane->metrics.dump();
    EXPECT_GT(nccFar, 0.6) << farPlane->metrics.dump();
    // Against the other plane's distribution (on the same grid size) each matches far less.
    const TargetDistribution swapped = farPlane->target.resampled(nearPlane->result.nx, nearPlane->result.ny);
    const ImageComparison cross = compareImages(nearPlane->result, swapped.raster(), swapped.mask);
    EXPECT_LT(cross.ncc, nccNear - 0.2);
}
