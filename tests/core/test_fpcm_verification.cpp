// Field-programmable materials, numerical verification of what the earlier stages did not test
// (Prompt 36 stage 10, REQ-CHAT-20261128-162, RES-FPCM-041): a plate's resonance converging with its
// mesh, a region of patches reflecting and transmitting a plane wave without creating energy,
// the patches' shunts moving a plate's resonances according to the curvature each mode has, and an
// inverse design reproduced from its seed. The expectations are closed forms (the laminate's twisting
// and dilatational stiffness ratios), passivity (|r|^2 + T <= 1) and the run itself.
#include "coupling/FpcmOperations.h"
#include "coupling/FpcmWaves.h"
#include "fpcm/FieldProgrammableMaterial.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

std::unique_ptr<Project> example()
{
    auto loaded = loadProjectFile(std::string(RESONANT_SOURCE_DIR) + "/examples/fpcm/programmable-plate.resonant");
    EXPECT_TRUE(loaded) << loaded.message();
    return std::move(loaded.value().project);
}

FpcmPlate aluminium(double length, double width, double regionX, double regionY, int elementsPerCell, double border)
{
    FpcmPlate p;
    p.length = length;
    p.width = width;
    p.regionX = regionX;
    p.regionY = regionY;
    p.youngsModulus = 70e9;
    p.poissonRatio = 0.33;
    p.density = 2700.0;
    p.thickness = 1e-3;
    p.lossFactor = 0.002;
    p.elementsPerCell = elementsPerCell;
    p.border = border;
    p.borderLoss = 2.0;
    return p;
}

FpcmConfiguration uniform(const std::string& kind, double frequency)
{
    FpcmConfiguration c;
    c.region = "lens";
    c.frequency = frequency;
    c.cells.assign(64, {{}, FpcmShunt{kind, 0.0, 0.0}});
    return c;
}

// The resonances of a free plate the size of the region, fully covered by patches in one state and
// driven at a corner: the local maxima of its kinetic energy over a frequency grid, each refined by a
// parabola through the logarithms of its three samples.
std::vector<double> resonances(const fpcm::Workspace& w, const std::string& kind, int elementsPerCell, double from, double to, double step)
{
    FpcmPlate plate = aluminium(0.08, 0.08, 0.0, 0.0, elementsPerCell, 0.0);
    plate.lossFactor = 0.05;  // broad peaks the grid resolves; the frequencies barely depend on it
    std::vector<double> f, e;
    for (double x = from; x <= to + 1e-9; x += step) {
        auto fld = solvePlateWave(w, uniform(kind, x), plate, {"point", 0.0, 0.0, 1.0}, {}, x);
        EXPECT_TRUE(fld.ok()) << fld.message();
        f.push_back(x);
        e.push_back(fld.ok() ? std::log(fld.value().totalEnergy) : 0.0);
    }
    std::vector<double> peaks;
    for (size_t i = 1; i + 1 < e.size(); ++i)
        if (e[i] > e[i - 1] && e[i] > e[i + 1]) {
            const double curvature = e[i - 1] - 2.0 * e[i] + e[i + 1];
            peaks.push_back(f[i] + 0.5 * step * (e[i - 1] - e[i + 1]) / curvature);
        }
    return peaks;
}

}  // namespace

TEST(FpcmVerification, APlatesResonanceConvergesWithTheMesh)
{
    auto p = example();
    const fpcm::Workspace w = fpcm::workspaceOf(*p).value();
    // The lowest resonance with 1, 2 and 4 elements per cell: the changes shrink as the mesh refines.
    std::vector<double> f;
    for (int epc : {1, 2, 4}) {
        const auto peaks = resonances(w, "short", epc, 400.0, 800.0, 4.0);
        ASSERT_FALSE(peaks.empty()) << epc;
        f.push_back(peaks.front());
    }
    EXPECT_LT(std::abs(f[2] - f[1]), std::abs(f[1] - f[0])) << f[0] << " " << f[1] << " " << f[2];
    EXPECT_LT(std::abs(f[2] - f[1]) / f[2], 0.005);
}

TEST(FpcmVerification, ARegionOfPatchesReflectsAndTransmitsAndCreatesNoEnergy)
{
    auto p = example();
    fpcm::Workspace w = fpcm::workspaceOf(*p).value();
    const double f = 5000.0;
    // The region spans the plate's width between the side borders: a plane wave meets a slab of patches.
    const FpcmPlate plate = aluminium(0.62, 0.26, 0.28, 0.09, 2, 0.09);  // borders of two wavelengths
    const FpcmWaveSource source{"line", 0.12, 0.0, 1.0};
    fpcm::Workspace bare = w;
    bare.regions[1].thickness = 1e-6;
    auto incident = solvePlateWave(bare, uniform("short", f), plate, source, {}, f);
    auto slab = solvePlateWave(w, uniform("short", f), plate, source, {}, f);
    ASSERT_TRUE(incident.ok() && slab.ok()) << incident.message() << slab.message();
    // Upstream (between the source and the slab) the reflected wave makes a standing-wave ratio; the
    // reflection coefficient from it, |r| = (s - 1) / (s + 1).
    auto swr = [](const FpcmWaveField& fld, double x0, double x1) {
        const int row = fld.nodesY / 2;
        double lo = 1e300, hi = 0.0;
        for (int i = int(std::round(x0 / fld.dx)); i <= int(std::round(x1 / fld.dx)); ++i) {
            lo = std::min(lo, std::abs(fld.at(i, row)));
            hi = std::max(hi, std::abs(fld.at(i, row)));
        }
        return hi / lo;
    };
    const double sBare = swr(incident.value(), 0.15, 0.26), sSlab = swr(slab.value(), 0.15, 0.26);
    const double r = (sSlab - 1.0) / (sSlab + 1.0);
    EXPECT_LT(sBare, 1.25);  // the bare plate: only the border's residual reflection
    EXPECT_GT(sSlab, sBare + 0.05);
    // Downstream, in the same substrate, the energy density measures the transmitted power.
    auto meanEnergy = [](const FpcmWaveField& fld, double x0, double x1) {  // over the slab's width, away from the borders
        double sum = 0.0;
        int n = 0;
        for (int j = int(std::round(0.10 / fld.dy)); j <= int(std::round(0.16 / fld.dy)); ++j)
            for (int i = int(std::round(x0 / fld.dx)); i <= int(std::round(x1 / fld.dx)); ++i, ++n)
                sum += fld.energyDensity[size_t(j * fld.nodesX + i)];
        return sum / n;
    };
    const double T = meanEnergy(slab.value(), 0.39, 0.50) / meanEnergy(incident.value(), 0.39, 0.50);
    EXPECT_LT(T, 0.98);
    // A passive slab creates no energy: what it reflects and transmits is at most what arrives. (The
    // balance does not close to 1: the slab is finite in width between lossy borders, so part of the
    // wave is scattered into them - not a one-dimensional transmission problem.)
    EXPECT_LT(r * r + T, 1.0) << "r " << r << " T " << T;
    EXPECT_GT(r * r + T, 0.75) << "r " << r << " T " << T;
}

TEST(FpcmVerification, OpeningThePatchesRaisesAPlatesResonancesByTheirKindOfCurvature)
{
    auto p = example();
    const fpcm::Workspace w = fpcm::workspaceOf(*p).value();
    const auto shortPeaks = resonances(w, "short", 2, 300.0, 1700.0, 4.0), openPeaks = resonances(w, "open", 2, 300.0, 1700.0, 4.0);
    ASSERT_EQ(shortPeaks.size(), 3u);
    ASSERT_EQ(openPeaks.size(), 3u);
    // The shunt adds to the patch's dilatational stiffness only: D11 and D12 rise together and D66 = (D11 - D12) / 2
    // barely. A mode's frequency rises by between the square roots of the twisting and the dilatational stiffness
    // ratios, and the lowest mode of a free square plate, its twisting mode, by the twisting one's.
    const FpcmPlate plate = aluminium(0.08, 0.08, 0.0, 0.0, 2, 0.0);
    const auto s = cellLaminate(w.materials[1], plate, 0.5e-3, 1e-4, {"short", 0, 0}, 600.0).value();
    const auto o = cellLaminate(w.materials[1], plate, 0.5e-3, 1e-4, {"open", 0, 0}, 600.0).value();
    const double twist = std::sqrt((o.d11.real() - o.d12.real()) / (s.d11.real() - s.d12.real()));
    const double dilatation = std::sqrt((o.d11.real() + o.d12.real()) / (s.d11.real() + s.d12.real()));
    for (size_t k = 0; k < 3; ++k) {
        const double ratio = openPeaks[k] / shortPeaks[k];
        EXPECT_GT(ratio, 1.0) << k;
        EXPECT_GE(ratio, twist - 0.005) << k;
        EXPECT_LE(ratio, dilatation + 0.005) << k;
    }
    EXPECT_NEAR(openPeaks[0] / shortPeaks[0], twist, 0.005) << shortPeaks[0] << " -> " << openPeaks[0];
}

TEST(FpcmVerification, AnInverseDesignIsReproducibleFromItsSeed)
{
    auto p = example();
    const json request{{"operation", "inverseDesign"},
                       {"region", "lens"},
                       {"frequency", 5000.0},
                       {"plate",
                        {{"length", 0.26}, {"width", 0.16}, {"regionX", 0.09}, {"regionY", 0.04}, {"youngsModulus", 70e9}, {"poissonRatio", 0.33},
                         {"density", 2700.0}, {"thickness", 1e-3}, {"lossFactor", 0.002}, {"elementsPerCell", 1}, {"border", 0.04}, {"borderLoss", 2.0}}},
                       {"source", {{"kind", "line"}, {"position", 0.05}, {"amplitude", 1.0}}},
                       {"targets", json::array({{{"id", "upper"}, {"x0", 0.18}, {"y0", 0.08}, {"x1", 0.22}, {"y1", 0.12}}})},
                       {"objective", "target.upper.energy"},
                       {"choices", json::array({"short", "open"})},
                       {"budget", 5},
                       {"algorithm", "random"},
                       {"seed", 11}};
    auto a = evaluateFpcm(request, p.get());
    auto b = evaluateFpcm(request, p.get());
    ASSERT_TRUE(a.ok()) << a.message();
    ASSERT_TRUE(b.ok()) << b.message();
    EXPECT_EQ(a.value()["result"]["history"], b.value()["result"]["history"]);
    EXPECT_EQ(a.value()["result"]["bindings"], b.value()["result"]["bindings"]);
    EXPECT_EQ(a.value()["result"]["evaluations"], 5u);
    json other = request;
    other["seed"] = 12;
    auto c = evaluateFpcm(other, p.get());
    ASSERT_TRUE(c.ok()) << c.message();
    EXPECT_NE(a.value()["result"]["bindings"], c.value()["result"]["bindings"]);
}
