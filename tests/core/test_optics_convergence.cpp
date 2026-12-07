// Numerical convergence of the optical engine (REQ-CHAT-20261206-010, RES-COPT-036): the tracer's
// irradiance converges to the closed form as the rays increase, the transport map and the Poisson
// solver converge as their grids are refined, and an inverse design does not get worse with more
// corrections or a finer grid. The perf lane's benchmark times the tracer and the eight designs.
#include "coupling/OpticsOperations.h"
#include "optics/CausticDesign.h"
#include "optics/NeumannPoisson.h"
#include "optics/Tracer.h"
#include "optics/TransportMap.h"

#include <gtest/gtest.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <numeric>

using namespace resonant;
using namespace resonant::optics;
using nlohmann::json;

namespace {
constexpr double kPi = 3.14159265358979323846;

CompiledScene compiled(const json& j)
{
    auto scene = OpticalScene::fromJson(j);
    EXPECT_TRUE(scene) << scene.message();
    auto c = compile(scene.value());
    EXPECT_TRUE(c) << c.message();
    return c.take();
}

// An isotropic lamp of 1 W/sr at height h above a square screen of side `size`, n x n cells.
json lampOverScreen(double h, double size, int n, std::uint64_t rays, std::uint64_t seed)
{
    return {{"ambient", "vacuum"},
            {"sources", {{{"id", "lamp"}, {"kind", "point"}, {"power", 4 * kPi}, {"position", {0, 0, 0}}, {"direction", {0, 0, 1}}}}},
            {"targets",
             {{{"id", "screen"},
               {"surface", {{"shape", "plane"}, {"center", {0, 0, h}}, {"normal", {0, 0, -1}}, {"up", {0, 1, 0}}, {"width", size}, {"height", size}}},
               {"nx", n},
               {"ny", n},
               {"absorbs", true}}}},
            {"settings", {{"rays", rays}, {"seed", seed}}}};
}

// The exact mean irradiance over each cell of that screen: E = I cos^3(theta) / h^2, averaged over
// the cell (16 x 16 midpoints, far finer than the curvature of E over a cell).
std::vector<double> lampCellAverages(double h, double size, int n)
{
    std::vector<double> e(std::size_t(n) * n);
    const double c = size / n;
    const int m = 16;
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
            double s = 0;
            for (int b = 0; b < m; ++b)
                for (int a = 0; a < m; ++a) {
                    const double x = -0.5 * size + (i + (a + 0.5) / m) * c, y = -0.5 * size + (j + (b + 0.5) / m) * c;
                    const double r2 = x * x + y * y + h * h;
                    s += h * h * h / (r2 * std::sqrt(r2)) / (h * h);  // cos^3 / h^2 with I = 1 W/sr
                }
            e[std::size_t(j) * n + i] = s / (m * m);
        }
    return e;
}

double rms(const std::vector<double>& a, const std::vector<double>& b)
{
    double s = 0;
    for (std::size_t k = 0; k < a.size(); ++k)
        s += (a[k] - b[k]) * (a[k] - b[k]);
    return std::sqrt(s / double(a.size()));
}

double mean(const std::vector<double>& a)
{
    return std::accumulate(a.begin(), a.end(), 0.0) / double(a.size());
}

// The least-squares slope of log(error) against log(n).
double logSlope(const std::vector<double>& n, const std::vector<double>& error)
{
    double sx = 0, sy = 0, sxx = 0, sxy = 0;
    for (std::size_t k = 0; k < n.size(); ++k) {
        const double x = std::log(n[k]), y = std::log(error[k]);
        sx += x;
        sy += y;
        sxx += x * x;
        sxy += x * y;
    }
    const double m = double(n.size());
    return (m * sxy - sx * sy) / (m * sxx - sx * sx);
}
}  // namespace

TEST(OpticsConvergence, TheIrradianceConvergesToTheClosedFormAsTheRaysIncrease)
{
    // The lamp's cos^3 law over a screen: the error against the exact cell averages falls at least
    // as fast as Monte Carlo's 1/sqrt(N) (the emission is quasi-random, so faster), and the error
    // each result states per cell is not smaller than the error it makes.
    const double h = 0.1, size = 0.2;
    const int n = 20;
    const std::vector<double> exact = lampCellAverages(h, size, n);
    std::vector<double> rays, error;
    for (std::uint64_t N : {50000ull, 200000ull, 800000ull, 3200000ull}) {
        const TraceResult r = trace(compiled(lampOverScreen(h, size, n, N, 11)));
        const IrradianceMap* m = r.map("screen");
        ASSERT_NE(m, nullptr);
        const std::vector<double> e = m->irradiance();
        const double relative = rms(e, exact) / mean(exact);
        double stated = 0;
        for (std::size_t c = 0; c < m->cells(); ++c)
            stated += m->relativeError(c) * m->relativeError(c);
        stated = std::sqrt(stated / double(m->cells()));
        std::printf("%9llu rays: rms error %.5f of the mean irradiance, stated %.5f\n", static_cast<unsigned long long>(N), relative, stated);
        EXPECT_LE(relative, 1.2 * stated) << N << " rays: the stated error is too small";
        if (!error.empty()) {
            EXPECT_LT(relative, error.back()) << N << " rays: the error did not fall";
        }
        rays.push_back(double(N));
        error.push_back(relative);
    }
    const double slope = logSlope(rays, error);
    std::printf("error ~ N^%.3f\n", slope);
    EXPECT_LT(slope, -0.45) << "slower than Monte Carlo's 1/sqrt(N)";
    EXPECT_LT(error.back(), 0.01);
}

TEST(OpticsConvergence, ThePoissonSolverIsSecondOrderInTheGridSpacing)
{
    // u = cos(pi x / L) cos(pi y / L) has zero flux through the edges of [0, L]^2, and
    // laplacian(u) = -2 (pi / L)^2 u. The cell-centred solver's error falls four times per halving of
    // the spacing.
    const double L = 0.1;
    std::vector<double> spacing, error;
    for (int n : {16, 32, 64, 128}) {
        const double hh = L / n;
        std::vector<double> f(std::size_t(n) * n), exact(f.size());
        for (int j = 0; j < n; ++j)
            for (int i = 0; i < n; ++i) {
                const double x = (i + 0.5) * hh, y = (j + 0.5) * hh;
                exact[std::size_t(j) * n + i] = std::cos(kPi * x / L) * std::cos(kPi * y / L);
                f[std::size_t(j) * n + i] = -2 * (kPi / L) * (kPi / L) * exact[std::size_t(j) * n + i];
            }
        const std::vector<double> u = NeumannPoisson(n, n, hh, hh).solve(f);
        const double e = rms(u, exact);
        std::printf("%4d x %-4d: rms error %.3e\n", n, n, e);
        spacing.push_back(hh);
        error.push_back(e);
    }
    const double order = logSlope(spacing, error);
    std::printf("error ~ h^%.3f\n", order);
    EXPECT_NEAR(order, 2.0, 0.1);
}

TEST(OpticsConvergence, TheTransportMapConvergesInItsIterationsAndUnderRefinement)
{
    // A smooth target: the iterations bring the pushed-forward density to it (the residual falls to the
    // push-forward estimate's own sampling floor of a few percent, the dual functional rises to the
    // transport cost), and the map converges, to first order, as its grid is refined. The iteration
    // stops when the residual stops falling, before the dual functional's strict criterion is met, so
    // `converged` is not asserted (docs/optics/VERIFICATION.md).
    auto blob = [](int n) {
        std::vector<double> v(std::size_t(n) * n);
        for (int j = 0; j < n; ++j)
            for (int i = 0; i < n; ++i) {
                const double x = (i + 0.5) / n - 0.6, y = (j + 0.5) / n - 0.45;
                v[std::size_t(j) * n + i] = 0.2 + std::exp(-(x * x + y * y) / 0.02);
            }
        return v;
    };
    std::vector<TransportMap> maps;
    for (int n : {16, 32, 64, 128}) {
        auto m = computeTransportMap(blob(n), n, n);
        ASSERT_TRUE(m) << m.message();
        const TransportMap& t = m.value();
        ASSERT_GE(t.history.size(), 2u);
        EXPECT_LT(t.l1Error, 0.05) << n;
        EXPECT_LT(t.l1Error, 0.15 * t.history.front().l1Error) << n;
        EXPECT_GE(t.history.back().dualValue, t.history.front().dualValue) << n;
        std::printf("%4d x %-4d: %zu iterations, L1 residual %.4f -> %.4f (best %.4f), %s, %.3f s\n", n, n, t.history.size(),
                    t.history.front().l1Error, t.history.back().l1Error, t.l1Error, t.converged ? "converged" : "stopped on the floor",
                    t.seconds);
        maps.push_back(m.take());
    }
    // The map at fixed points of the aperture, against the finest grid's.
    std::vector<double> cells, difference;
    for (std::size_t k = 0; k + 1 < maps.size(); ++k) {
        double s = 0;
        int count = 0;
        for (int b = 1; b < 16; ++b)
            for (int a = 1; a < 16; ++a) {
                const double u = a / 16.0, v = b / 16.0;
                s += (maps[k].at(u, v) - maps.back().at(u, v)).squaredNorm();
                ++count;
            }
        cells.push_back(maps[k].nx);
        difference.push_back(std::sqrt(s / count));
        std::printf("%4d cells: the map differs from the 128-cell map by %.5f of the target's side\n", maps[k].nx, difference.back());
    }
    EXPECT_GT(difference[0], difference[1]);
    EXPECT_GT(difference[1], difference[2]);
    EXPECT_LT(difference[2], 0.01);
    const double order = -logSlope(cells, difference);
    std::printf("the map converges as cells^-%.2f\n", order);
    EXPECT_GT(order, 0.8);
}

TEST(OpticsConvergence, ADesignDoesNotGetWorseWithMoreCorrectionsOrAFinerGrid)
{
    // Sculpting Light A at preview fidelity: each correction round is kept only if it measures
    // better, so more rounds never measure worse, and a finer transport grid reproduces the word
    // at least as well.
    auto design = [](int corrections, int cells) {
        auto doc = coupling::opticsExample("a-refractive-typography");
        EXPECT_TRUE(doc) << doc.message();
        json j = doc.value().document;
        j["settings"]["fidelity"] = "preview";
        j["settings"]["corrections"] = corrections;
        if (cells)
            j["settings"]["transportCells"] = cells;
        auto spec = DesignSpec::fromJson(j, doc.value().baseDirectory);
        EXPECT_TRUE(spec) << spec.message();
        auto r = runDesign(spec.value());
        EXPECT_TRUE(r) << r.message();
        return r.take();
    };
    const DesignResult none = design(0, 0), two = design(2, 0), coarse = design(0, 24);
    std::printf("NCC: 0 corrections %.4f, 2 corrections %.4f, 24-cell grid %.4f\n", none.finalMetrics.ncc, two.finalMetrics.ncc,
                coarse.finalMetrics.ncc);
    EXPECT_GE(two.finalMetrics.ncc, none.finalMetrics.ncc - 1e-9);
    EXPECT_GT(none.finalMetrics.ncc, coarse.finalMetrics.ncc);
    EXPECT_GT(none.finalMetrics.ncc, none.initialMetrics.ncc);
}

TEST(OpticsBenchmark, DISABLED_BenchmarkTheTracerAndTheEightDesigns)
{
    // The tracer's rays per second on the lamp scene, then each example's inverse design at standard
    // fidelity through the operations funnel (as the workspace and the API run it). Set
    // RESONANT_BENCHMARK_OUTPUT to a file to keep the numbers as JSON.
    json out{{"tracer", json::object()}, {"designs", json::array()}};
    {
        const std::uint64_t N = 4000000;
        const TraceResult r = trace(compiled(lampOverScreen(0.1, 0.2, 64, N, 5)));
        out["tracer"] = {{"rays", r.rays}, {"seconds", r.seconds}, {"threads", r.threads}, {"raysPerSecond", double(r.rays) / r.seconds}};
        std::printf("tracer: %llu rays in %.3f s on %d threads: %.3g rays/s\n", static_cast<unsigned long long>(r.rays), r.seconds, r.threads,
                    double(r.rays) / r.seconds);
        EXPECT_GT(r.rays, 0u);
    }
    for (const char* id : {"a-refractive-typography", "b-grayscale-caustics", "c-reflective-caustics", "d-angular-multiplexing",
                           "e-chromatic-caustics", "f-focal-patterns", "g-volumetric-caustics", "h-beam-shaping"}) {
        const auto start = std::chrono::steady_clock::now();
        auto r = coupling::runOptics({{"operation", "design"}, {"example", id}, {"fidelity", "standard"}}, {});
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        ASSERT_TRUE(r) << id << ": " << r.message();
        out["designs"].push_back({{"example", id}, {"fidelity", "standard"}, {"seconds", seconds}});
        std::printf("%-26s designed in %7.2f s\n", id, seconds);
    }
    if (const char* file = std::getenv("RESONANT_BENCHMARK_OUTPUT"))
        std::ofstream(file) << out.dump(1) << "\n";
}
