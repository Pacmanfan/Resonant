// Inverse caustic design (REQ-CHAT-20261206-003, RES-COPT-016..020): the Poisson solver, the
// transport map, the surface, and Sculpting Light A, B and C designed and then validated by the
// forward tracer. Set RESONANT_OPTICS_OUTPUT to a folder to keep each design's pictures and report.
#include "optics/CausticDesign.h"
#include "optics/NeumannPoisson.h"
#include "optics/SurfaceDesign.h"
#include "optics/TransportMap.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <numeric>

using namespace resonant;
using namespace resonant::optics;
using nlohmann::json;

namespace {
constexpr double kPi = 3.14159265358979323846;

json example(const std::string& name)
{
    std::ifstream f(std::string(RESONANT_SOURCE_DIR) + "/examples/optics/" + name);
    return json::parse(f);
}

std::string examples()
{
    return std::string(RESONANT_SOURCE_DIR) + "/examples/optics";
}

// A design at preview fidelity (fewer corrections), its pictures kept when asked.
DesignResult design(json j, const std::string& label, int corrections = 1, std::uint64_t rays = 0)
{
    j["settings"]["fidelity"] = "preview";
    j["settings"]["corrections"] = corrections;
    if (rays)
        j["settings"]["rays"] = rays;
    auto spec = DesignSpec::fromJson(j, examples());
    EXPECT_TRUE(spec) << spec.message();
    auto r = runDesign(spec.value());
    EXPECT_TRUE(r) << r.message();
    if (const char* out = std::getenv("RESONANT_OPTICS_OUTPUT")) {
        EXPECT_TRUE(writeDesignOutputs(r.value(), std::string(out) + "/" + label));
    }
    return r.take();
}

// The centroid (in cells) of a raster above its least value.
Eigen::Vector2d centroid(const Raster& r)
{
    const double lo = *std::min_element(r.v.begin(), r.v.end());
    double s = 0, x = 0, y = 0;
    for (int j = 0; j < r.ny; ++j)
        for (int i = 0; i < r.nx; ++i) {
            const double w = r.at(i, j) - lo;
            s += w;
            x += w * (i + 0.5);
            y += w * (j + 0.5);
        }
    return Eigen::Vector2d(x / s, y / s);
}

// Every watt is accounted for, and none is lost: a ray meeting a boundary from the wrong side
// (a wall standing above a face, a face clipped away) is counted as lost.
void expectLedgerCloses(const TraceResult& t)
{
    EXPECT_NEAR(t.ledger.closure(), 0.0, 1e-9 * t.ledger.incident);
    EXPECT_LT(t.ledger.lost, 1e-9 * t.ledger.incident);
}
}  // namespace

TEST(OpticsInverse, ThePoissonSolverInvertsTheGridLaplacianWithZeroFluxEdges)
{
    const int nx = 37, ny = 23;
    const double hx = 0.01, hy = 0.017;
    const NeumannPoisson p(nx, ny, hx, hy);
    std::vector<double> f(std::size_t(nx) * ny);
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i)
            f[std::size_t(j) * nx + i] = std::sin(0.3 * i) * std::cos(0.7 * j) + 0.1 * i - 0.05 * j * j;
    const double mean = std::accumulate(f.begin(), f.end(), 0.0) / double(f.size());
    const std::vector<double> u = p.solve(f);
    const std::vector<double> back = p.apply(u);
    for (std::size_t k = 0; k < f.size(); ++k)
        ASSERT_NEAR(back[k], f[k] - mean, 1e-9 * (1 + std::abs(f[k])));
    EXPECT_NEAR(std::accumulate(u.begin(), u.end(), 0.0), 0.0, 1e-9);
    // Least-squares integration of an exact gradient recovers the field (up to a constant).
    std::vector<double> h(f.size()), rhs(f.size(), 0.0);
    auto H = [&](double x, double y) { return 0.002 * std::sin(40 * x) + 0.1 * x * y; };
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i)
            h[std::size_t(j) * nx + i] = H(i * hx, j * hy);
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i) {
            const std::size_t k = std::size_t(j) * nx + i;
            if (i + 1 < nx) {
                const double e = (h[k + 1] - h[k]) / hx;
                rhs[k] += e / hx;
                rhs[k + 1] -= e / hx;
            }
            if (j + 1 < ny) {
                const double e = (h[k + nx] - h[k]) / hy;
                rhs[k] += e / hy;
                rhs[k + nx] -= e / hy;
            }
        }
    const std::vector<double> g = p.solve(rhs);
    const double hm = std::accumulate(h.begin(), h.end(), 0.0) / double(h.size());
    for (std::size_t k = 0; k < h.size(); ++k)
        ASSERT_NEAR(g[k], h[k] - hm, 1e-12) << k;
}

TEST(OpticsInverse, TheTransportMapPutsTheSourcesPowerWhereTheTargetWantsIt)
{
    // A bright square holding three quarters of the power, from a uniform and from a Gaussian source.
    const int n = 64;
    std::vector<double> square(std::size_t(n) * n, 1.0);
    const int i0 = 26, i1 = 54, j0 = 16, j1 = 40;
    for (int j = j0; j < j1; ++j)
        for (int i = i0; i < i1; ++i)
            square[std::size_t(j) * n + i] = 16.0;
    const double want = std::accumulate(square.begin() + 0, square.end(), 0.0);
    double inside = 0;
    for (int j = j0; j < j1; ++j)
        for (int i = i0; i < i1; ++i)
            inside += square[std::size_t(j) * n + i];
    std::vector<double> gauss(square.size());
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
            const double x = (i + 0.5) / n - 0.5, y = (j + 0.5) / n - 0.5;
            gauss[std::size_t(j) * n + i] = std::exp(-2 * (x * x + y * y) / 0.36);
        }
    for (const std::vector<double>& source : {std::vector<double>(), gauss}) {
        auto m = computeTransportMap(square, n, n, source);
        ASSERT_TRUE(m) << m.message();
        const TransportMap& t = m.value();
        double in = 0, all = 0;
        for (int j = 0; j < n; ++j)
            for (int i = 0; i < n; ++i) {
                const double w = source.empty() ? 1.0 : source[std::size_t(j) * n + i];
                const Eigen::Vector2d p = t.map[std::size_t(j) * n + i] * n;
                all += w;
                if (p.x() >= i0 && p.x() < i1 && p.y() >= j0 && p.y() < j1)
                    in += w;
            }
        EXPECT_NEAR(in / all, inside / want, 0.02);  // cells on the square's edge count whole: about 1/n
        // The map is the gradient of a convex function: monotone along each axis.
        for (int j = 0; j < n; ++j)
            for (int i = 1; i < n; ++i) {
                ASSERT_GE(t.map[std::size_t(j) * n + i].x(), t.map[std::size_t(j) * n + i - 1].x() - 1e-12);
                ASSERT_GE(t.map[std::size_t(i) * n + j].y(), t.map[std::size_t(i - 1) * n + j].y() - 1e-12);
            }
        // Resampled onto surface nodes edge to edge, it spans the target.
        const auto r = t.resample(65, 65);
        EXPECT_NEAR(r.front().x(), 0.0, 0.02);
        EXPECT_NEAR(r.back().y(), 1.0, 0.02);
    }
    // A smooth target is matched to within the push-forward estimate's own sampling floor, and the
    // dual functional converges.
    std::vector<double> blob(std::size_t(n) * n);
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
            const double x = (i + 0.5) / n - 0.6, y = (j + 0.5) / n - 0.45;
            blob[std::size_t(j) * n + i] = 0.2 + std::exp(-(x * x + y * y) / 0.02);
        }
    auto smooth = computeTransportMap(blob, n, n);
    ASSERT_TRUE(smooth);
    EXPECT_LT(smooth.value().l1Error, 0.05);
    EXPECT_TRUE(smooth.value().converged);
    EXPECT_LT(smooth.value().history.size(), 100u);
    EXPECT_FALSE(computeTransportMap(std::vector<double>(16, 0.0), 4, 4));
    EXPECT_FALSE(computeTransportMap(std::vector<double>(15, 1.0), 4, 4));
    EXPECT_FALSE(computeTransportMap(std::vector<double>(16, 1.0), 4, 4, std::vector<double>(16, -1.0)));
}

TEST(OpticsInverse, SnellsLawInVectorFormRefractsAndReflectsTotally)
{
    const Vec3 n(0, 0, 1);  // facing the incoming light (travelling -z)
    const double a = 30 * kPi / 180;
    const Vec3 d(std::sin(a), 0, -std::cos(a));
    auto r = refractDirection(d, n, 1.0, 1.5);
    ASSERT_TRUE(r);
    EXPECT_NEAR(std::sin(std::acos(-r->z())), std::sin(a) / 1.5, 1e-12);
    EXPECT_FALSE(refractDirection(Vec3(std::sin(0.8), 0, -std::cos(0.8)), n, 1.5, 1.0));  // beyond 41.8 degrees
}

TEST(OpticsInverse, AUniformTargetGivesAUniformlyLitScreenByRefractionAndByReflection)
{
    // A target that is uniform over the whole screen: the surface is a diverging lens (or a convex
    // mirror), and the forward trace lights the screen evenly from edge to edge.
    for (const char* file : {"a-refractive-typography.json", "c-reflective-caustics.json"}) {
        json j = example(file);
        j.erase("targets");
        j.erase("selected");
        j["distribution"] = {{"kind", "shapes"}, {"shapes", {{{"type", "rectangle"}, {"center", {0.0, 0.0}}, {"size", {0.3, 0.3}}}}}};
        j["source"]["spectrum"] = {{"kind", "monochromatic"}, {"wavelength", 550e-9}};
        const DesignResult r = design(j, std::string("uniform-") + file, 0, 400000);
        const Raster R = r.finalRaster();
        // Inner cells (away from the edges the sun's blur softens): within 15 % of their mean.
        double s = 0, s2 = 0;
        int count = 0;
        for (int jj = 6; jj < R.ny - 6; ++jj)
            for (int i = 6; i < R.nx - 6; ++i) {
                s += R.at(i, jj);
                s2 += R.at(i, jj) * R.at(i, jj);
                ++count;
            }
        const double mean = s / count, cv = std::sqrt(std::max(0.0, s2 / count - mean * mean)) / mean;
        EXPECT_LT(cv, 0.15) << file;
        EXPECT_GT(r.finalEfficiency, 0.85) << file;
        EXPECT_EQ(r.surface.invalidNodes, 0) << file;
        expectLedgerCloses(r.finalTrace);
    }
}

TEST(OpticsDemonstrations, ARefractiveTypographyProjectsAReadableResonant)
{
    const DesignResult r = design(example("a-refractive-typography.json"), "a-refractive-typography");
    // The flat plate lights a square; the designed plate writes the word.
    EXPECT_LT(r.initialMetrics.ncc, 0.3);
    EXPECT_GT(r.finalMetrics.ncc, 0.85);
    EXPECT_GT(r.finalMetrics.ssim, 0.8);
    EXPECT_GT(r.finalMetrics.contrast, 8.0);                      // letters at least 8 x their background
    EXPECT_GT(r.finalMetrics.maskPower, 2 * r.initialMetrics.maskPower);
    EXPECT_GT(r.finalEfficiency, 0.8);                            // Fresnel losses at two faces, little else
    expectLedgerCloses(r.initialTrace);
    expectLedgerCloses(r.finalTrace);
    // The surface stands on the 5 mm base; its relief and slopes are reported.
    EXPECT_GT(r.surface.sag, 0.001);
    EXPECT_LT(r.surface.sag, 0.03);
    EXPECT_EQ(r.surface.invalidNodes, 0);
    const json& rep = r.report;
    for (const char* key : {"target", "element", "forward", "improvement", "convergence", "sampling", "energy", "constraints", "limitations"})
        EXPECT_TRUE(rep.contains(key)) << key;
    EXPECT_EQ(rep["sampling"]["rays"].get<std::uint64_t>(), 100000u);
    EXPECT_EQ(rep["convergence"]["iterations"].size(), 2u);
    EXPECT_NEAR(rep["element"]["final"]["baseThickness"].get<double>(), 0.005, 1e-12);
}

TEST(OpticsDemonstrations, ATiltedSunMovesTheWordAsGeometryPredicts)
{
    const DesignResult r = design(example("a-refractive-typography.json"), "a-tilt");
    ASSERT_TRUE(r.finalScene.sources.size() == 1);
    const double tilt = 2.0 * kPi / 180;
    auto traced = [&](double angle) {
        OpticalScene sc = r.finalScene;
        sc.sources[0].direction = Vec3(std::sin(angle), 0, std::cos(angle));
        auto c = compile(sc);
        EXPECT_TRUE(c) << c.message();
        return irradianceRaster(trace(c.value()), "screen");
    };
    const Raster straight = traced(0), tilted = traced(tilt);
    const Eigen::Vector2d shift = centroid(tilted) - centroid(straight);
    // A thin plate deviates a tilted beam by about the same angle: the image moves by L tan(tilt)
    // towards +X in the world, which is the screen's -x (it faces the plate).
    const double cell = 0.3 / straight.nx, expected = 0.5 * std::tan(tilt) / cell;
    EXPECT_NEAR(-shift.x(), expected, 0.25 * expected);
    EXPECT_NEAR(shift.y(), 0.0, 0.5);
    // The word stays readable: the tilted image matches the target moved by the same amount.
    const Raster T = r.targetRaster();
    Raster moved(T.nx, T.ny, T.v.front());
    const int s = int(std::lround(-shift.x()));
    for (int j = 0; j < T.ny; ++j)
        for (int i = 0; i < T.nx; ++i)
            if (i + s >= 0 && i + s < T.nx)
                moved.at(i, j) = T.at(i + s, j);
    EXPECT_GT(compareImages(tilted, moved, {}).ncc, 0.7);
    EXPECT_GT(compareImages(tilted, moved, {}).ncc, compareImages(tilted, T, {}).ncc + 0.1);
}

TEST(OpticsDemonstrations, BGrayscaleImagesAreReproducedWithMeasuredImprovement)
{
    json j = example("b-grayscale-caustics.json");
    // The portrait, and the abstract image whose grey levels are known.
    j["selected"] = "portrait";
    const DesignResult portrait = design(j, "b-portrait");
    EXPECT_LT(portrait.initialMetrics.ncc, 0.3);
    EXPECT_GT(portrait.finalMetrics.ncc, 0.85);
    EXPECT_GT(portrait.finalMetrics.ssim, portrait.initialMetrics.ssim + 0.3);
    expectLedgerCloses(portrait.finalTrace);
    // Energy: what the target receives is what the ledger says reached it; nothing is created.
    const Raster R = portrait.finalRaster();
    EXPECT_NEAR(std::accumulate(R.v.begin(), R.v.end(), 0.0), portrait.finalTrace.ledger.onTarget.at("screen"), 1e-9);
    EXPECT_LE(portrait.finalTrace.ledger.onTarget.at("screen"), portrait.finalTrace.ledger.incident);

    j["selected"] = "abstract";
    const DesignResult abstract = design(j, "b-abstract");
    EXPECT_GT(abstract.finalMetrics.ncc, 0.9);
    // Several intensity levels (the dark disc, the squares, the triangle): the result's mean over each
    // level's region follows the level.
    const Raster T = abstract.targetRaster(), A = abstract.finalRaster();
    auto levelAt = [&](double x, double y) {  // the target's value at a point (metres) on the 0.2 m screen
        return T.at(int((x + 0.1) / 0.2 * T.nx), int((y + 0.1) / 0.2 * T.ny));
    };
    const double levels[] = {levelAt(0, 0), levelAt(-0.07, 0.07), levelAt(0, -0.03)};
    EXPECT_LT(levels[0], levels[1]);
    EXPECT_LT(levels[1], levels[2]);
    std::vector<double> means;
    for (double level : levels) {
        double s = 0;
        int count = 0;
        for (int y = 1; y < T.ny - 1; ++y)
            for (int x = 1; x < T.nx - 1; ++x) {
                bool all = true;  // the cell and its neighbours at this level (away from edges)
                for (int dy = -1; dy <= 1 && all; ++dy)
                    for (int dx = -1; dx <= 1 && all; ++dx)
                        all = std::abs(T.at(x + dx, y + dy) - level) < 0.02;
                if (all) {
                    s += A.at(x, y);
                    ++count;
                }
            }
        ASSERT_GT(count, 0) << level;
        means.push_back(s / count);
    }
    for (std::size_t k = 1; k < means.size(); ++k)
        EXPECT_GT(means[k], means[k - 1]) << "level " << levels[k];
}

TEST(OpticsDemonstrations, BGrayscaleBeatsBinaryAndResolutionAndRaysAreCompared)
{
    json j = example("b-grayscale-caustics.json");
    j["selected"] = "portrait";
    const DesignResult gray = design(j, "b-compare-gray", 0);
    json binary = j;
    binary["targets"]["portrait"]["processing"]["threshold"] = 0.25;
    const DesignResult bin = design(binary, "b-compare-binary", 0);
    // Measured against the grayscale portrait, the grayscale design reproduces it better.
    const ImageComparison binaryVsGray = compareImages(bin.finalRaster(), gray.targetRaster(), gray.target.mask);
    EXPECT_GT(gray.finalMetrics.ncc, binaryVsGray.ncc + 0.05);
    // A coarser transport grid resolves less of the portrait.
    json coarse = j;
    coarse["settings"]["transportCells"] = 24;
    coarse["settings"]["nodes"] = 25;
    const DesignResult low = design(coarse, "b-compare-coarse", 0);
    EXPECT_GT(gray.finalMetrics.ncc, low.finalMetrics.ncc);
    // Fewer rays: the same surface measured with more sampling noise.
    OpticalScene few = gray.finalScene;
    few.settings.rays = 10000;
    auto c = compile(few);
    ASSERT_TRUE(c);
    const ImageComparison noisy = compareImages(irradianceRaster(trace(c.value()), "screen"), gray.targetRaster(), gray.target.mask);
    EXPECT_GT(gray.finalMetrics.ncc, noisy.ncc);
}

TEST(OpticsDemonstrations, CAReflectiveSurfaceWritesAWordWithItsReflectivityLosses)
{
    const DesignResult r = design(example("c-reflective-caustics.json"), "c-reflective-word");
    EXPECT_LT(r.initialMetrics.ncc, 0.4);
    EXPECT_GT(r.finalMetrics.ncc, 0.85);
    EXPECT_GT(r.finalMetrics.contrast, 8.0);
    expectLedgerCloses(r.initialTrace);
    expectLedgerCloses(r.finalTrace);
    // Specular reflection: the flat mirror sends the beam along the law of reflection, to the screen's centre.
    const Eigen::Vector2d c0 = centroid(r.initialRaster());
    EXPECT_NEAR(c0.x(), 0.5 * r.initialRaster().nx, 0.5);
    EXPECT_NEAR(c0.y(), 0.5 * r.initialRaster().ny, 0.5);
    // Reflectivity: aluminium at 550 nm keeps about nine tenths; the rest is absorbed at the mirror.
    const double absorbed = r.finalTrace.ledger.absorbedAtSurface.at("mirror") / r.finalTrace.ledger.incident;
    EXPECT_GT(absorbed, 0.05);
    EXPECT_LT(absorbed, 0.12);
    // The rest: what the steep edges of the relief or the beam's edge send past the screen, in the ledger.
    const auto& L = r.finalTrace.ledger;
    const double escaped = (L.escapedForward + L.escapedBackward + L.truncated) / L.incident;
    EXPECT_NEAR(r.finalEfficiency + absorbed + escaped, 1.0, 1e-9);
    EXPECT_LT(escaped, 0.05);
    EXPECT_GT(r.surface.sag, 0.0005);
}

TEST(OpticsDemonstrations, CCoatingsDifferInReflectanceAndColour)
{
    // One designed surface, the three metals, under broadband sunlight: the image's shape is the
    // same (reflection does not depend on wavelength), its power and colour are not.
    json j = example("c-reflective-caustics.json");
    j["selected"] = "symbol";
    const DesignResult r = design(j, "c-symbol", 0);
    EXPECT_GT(r.finalMetrics.ncc, 0.85);
    std::map<std::string, std::pair<double, double>> seen;  // efficiency, red / blue
    for (const char* coating : {"aluminium", "stainless-steel", "gold"}) {
        OpticalScene sc = r.finalScene;
        sc.elements[0]["coating"] = coating;
        sc.sources[0].spectrum = Spectrum::blackbody(5778);
        auto c = compile(sc);
        ASSERT_TRUE(c) << c.message();
        const TraceResult t = trace(c.value());
        const IrradianceMap* m = t.map("screen");
        ASSERT_TRUE(m);
        ASSERT_EQ(m->bandPower.size(), 3u);
        const double blue = std::accumulate(m->bandPower[0].begin(), m->bandPower[0].end(), 0.0);
        const double red = std::accumulate(m->bandPower[2].begin(), m->bandPower[2].end(), 0.0);
        seen[coating] = {t.ledger.onTarget.at("screen") / t.ledger.incident, red / blue};
        EXPECT_GT(compareImages(irradianceRaster(t, "screen"), r.targetRaster(), r.target.mask).ncc, 0.8) << coating;
    }
    EXPECT_GT(seen["aluminium"].first, seen["stainless-steel"].first);
    EXPECT_GT(seen["gold"].second, 1.3 * seen["aluminium"].second);  // gold reflects red far better than blue
}

TEST(OpticsDemonstrations, TheSameWordByRefractionAndByReflection)
{
    json a = example("a-refractive-typography.json"), c = example("c-reflective-caustics.json");
    a["distribution"] = c["targets"]["word"];
    const DesignResult byLens = design(a, "compare-refractive", 1);
    const DesignResult byMirror = design(c, "compare-reflective", 1);
    EXPECT_GT(byLens.finalMetrics.ncc, 0.8);
    EXPECT_GT(byMirror.finalMetrics.ncc, 0.8);
    // A mirror turns light by twice its tilt; a PMMA face by about half of it: the mirror is the flatter.
    EXPECT_LT(byMirror.surface.maxSlope, byLens.surface.maxSlope);
}

TEST(OpticsDemonstrations, SlopeAndSagLimitsAreAppliedAndReportedAndADesignCanBeCancelled)
{
    // The slope limit is applied to every node's wanted normal; the integrated surface follows them in
    // the least-squares sense, so its slope is measured and reported against the limit. The sag limit
    // is checked and reported.
    json j = example("a-refractive-typography.json");
    const DesignResult free = design(j, "a-free", 0);
    j["settings"]["maxSlope"] = 0.2;
    j["settings"]["maxSag"] = 0.001;
    const DesignResult r = design(j, "a-limited", 0);
    EXPECT_GT(r.surface.limitedSlopes, 0);
    EXPECT_LT(r.surface.maxSlope, 0.6 * free.surface.maxSlope);
    EXPECT_LT(r.surface.maxSlope, 0.2 * 1.25);
    const json& c = r.report["constraints"];
    EXPECT_EQ(c["maxSlope"]["limit"].get<double>(), 0.2);
    EXPECT_EQ(c["maxSlope"]["met"].get<bool>(), r.surface.maxSlope <= 0.2 * 1.0001);
    EXPECT_FALSE(c["maxSag"]["met"].get<bool>());
    EXPECT_TRUE(free.report["constraints"]["maxSlope"]["met"].get<bool>());  // no limit given
    bool limited = false;
    for (const auto& line : r.report["limitations"])
        limited = limited || line.get<std::string>().find("limited to the maximum slope") != std::string::npos;
    EXPECT_TRUE(limited);
    // Progress rises over the whole design to 1, and a cancelled design returns no result.
    j["settings"]["fidelity"] = "preview";
    j["settings"]["corrections"] = 1;
    auto spec = DesignSpec::fromJson(j, examples());
    ASSERT_TRUE(spec);
    double last = 0;
    int calls = 0;
    TraceControl control;
    control.progress = [&](double f) {
        EXPECT_GE(f, last - 1e-12);
        last = f;
        ++calls;
    };
    ASSERT_TRUE(runDesign(spec.value(), control));
    EXPECT_GT(calls, 6);
    EXPECT_DOUBLE_EQ(last, 1.0);
    last = 0;
    calls = 0;
    control.cancelled = [&] { return last > 0.4; };  // during the first round's trace
    auto cancelled = runDesign(spec.value(), control);
    ASSERT_FALSE(cancelled);
    EXPECT_EQ(cancelled.message(), "cancelled");
    EXPECT_LT(last, 0.7);
}

TEST(OpticsDemonstrations, DesignSpecificationsRoundTripAndBadOnesAreRefused)
{
    auto spec = DesignSpec::fromJson(example("b-grayscale-caustics.json"), examples());
    ASSERT_TRUE(spec) << spec.message();
    EXPECT_EQ(spec.value().selected, "portrait");
    auto again = DesignSpec::fromJson(spec.value().toJson(), examples());
    ASSERT_TRUE(again) << again.message();
    EXPECT_EQ(again.value().toJson(), spec.value().toJson());
    json bad = example("a-refractive-typography.json");
    bad["kind"] = "reflective";
    EXPECT_FALSE(DesignSpec::fromJson(bad));
    bad = example("b-grayscale-caustics.json");
    bad["selected"] = "landscape";
    EXPECT_FALSE(DesignSpec::fromJson(bad));
    bad = example("a-refractive-typography.json");
    bad["settings"]["corrections"] = 99;
    EXPECT_FALSE(DesignSpec::fromJson(bad));
    bad = example("a-refractive-typography.json");
    bad["source"]["direction"] = {0, 0, -1};  // towards the plate's front: not designed for
    auto s = DesignSpec::fromJson(bad, examples());
    ASSERT_TRUE(s);
    EXPECT_FALSE(runDesign(s.value()));
}
