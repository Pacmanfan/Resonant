// The irradiance quality measures (REQ-CHAT-20261206-016, RES-LUMA-013) against closed forms: a
// perfect result, a step spread linearly over w cells (sharpness 2 / w, a 10-90 % width near
// 0.8 w), half-covered lit cells, a shifted and a widened result, and a grey target's regions.
#include "optics/IrradianceQuality.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant::optics;

namespace {

Raster fill(int nx, int ny, double (*f)(int, int))
{
    Raster r(nx, ny);
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i)
            r.at(i, j) = f(i, j);
    return r;
}

Raster gaussian(int n, double cx, double cy, double sigma)
{
    Raster r(n, n);
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i)
            r.at(i, j) = std::exp(-0.5 * ((i + 0.5 - cx) * (i + 0.5 - cx) + (j + 0.5 - cy) * (j + 0.5 - cy)) / (sigma * sigma));
    return r;
}

}  // namespace

TEST(IrradianceQuality, APerfectResultScoresOneEverywhere)
{
    const Raster t = fill(32, 16, [](int i, int j) { return (i > 8 && i < 24 && j > 4 && j < 12) ? 1.0 : 0.0; });
    Raster r = t;
    for (double& v : r.v)
        v *= 7.0;  // only the distribution counts
    const IrradianceQuality q = assessIrradiance(r, t);
    EXPECT_NEAR(q.edgeSharpness, 1.0, 1e-12);
    EXPECT_NEAR(q.coverage, 1.0, 1e-12);
    EXPECT_NEAR(q.uniformity, 1.0, 1e-12);
    EXPECT_NEAR(q.shiftX, 0.0, 1e-12);
    EXPECT_NEAR(q.shiftY, 0.0, 1e-12);
    EXPECT_NEAR(q.spreadX, 1.0, 1e-12);
    EXPECT_EQ(q.litCells, 15 * 7);
    for (const RegionError& e : q.regions)
        EXPECT_NEAR(e.meanAbsoluteError, 0.0, 1e-12) << e.name;
}

TEST(IrradianceQuality, ALinearTransitionOfWCellsHasSharpnessTwoOverWAndItsWidth)
{
    // Dark left half, lit right half; the result rises linearly over 8 cells about the edge.
    const Raster t = fill(64, 8, [](int i, int) { return i >= 32 ? 1.0 : 0.0; });
    const Raster r = fill(64, 8, [](int i, int) { return std::clamp((i + 0.5 - 32.0) / 8.0 + 0.5, 0.0, 1.0); });
    const IrradianceQuality q = assessIrradiance(r, t);
    EXPECT_EQ(q.edgeCells, 16);
    EXPECT_NEAR(q.edgeSharpness, 2.0 / 8.0, 1e-9);
    // 0.8 * (lit mean - dark mean) / slope = 0.8 * (31/32 - 1/32) * 8 = 6.0; a full-range ramp's is 6.4.
    EXPECT_NEAR(q.edgeWidth, 6.0, 1e-9);
    // The light spilled onto the dark side draws the centroid a little towards it.
    EXPECT_LT(q.shiftX, 0.0);
    EXPECT_GT(q.shiftX, -0.2);
}

TEST(IrradianceQuality, CoverageAndUniformityCountTheLitCellsShare)
{
    // A lit band; the result gives its left half 0.4 of its share and its right half 1.6.
    const Raster t = fill(40, 4, [](int i, int) { return i >= 10 && i < 30 ? 1.0 : 0.0; });
    const Raster r = fill(40, 4, [](int i, int) { return i >= 10 && i < 20 ? 0.4 : (i >= 20 && i < 30 ? 1.6 : 0.0); });
    const IrradianceQuality q = assessIrradiance(r, t);
    EXPECT_NEAR(q.coverage, 0.5, 1e-12);
    EXPECT_NEAR(q.uniformity, 1.0 - 0.6, 1e-12);  // ratios 0.4 and 1.6: mean 1, standard deviation 0.6
}

TEST(IrradianceQuality, AShiftedAndAWiderResultAreMeasuredInCells)
{
    const Raster t = gaussian(128, 64, 64, 4);
    const IrradianceQuality shifted = assessIrradiance(gaussian(128, 67, 62, 4), t);
    EXPECT_NEAR(shifted.shiftX, 3.0, 1e-6);
    EXPECT_NEAR(shifted.shiftY, -2.0, 1e-6);
    EXPECT_NEAR(shifted.spreadX, 1.0, 1e-6);
    const IrradianceQuality wider = assessIrradiance(gaussian(128, 64, 64, 8), t);
    EXPECT_NEAR(wider.spreadX, 2.0, 1e-3);
    EXPECT_NEAR(wider.spreadY, 2.0, 1e-3);
    EXPECT_NEAR(wider.shiftX, 0.0, 1e-9);
}

TEST(IrradianceQuality, AGreyTargetsRegionsReportTheirOwnErrors)
{
    // Three equal bands at 0.1, 0.5 and 1.0; the result lifts the dark band and lowers the bright
    // one by the same amount, so the totals agree and no scaling hides it.
    const Raster t = fill(30, 2, [](int i, int) { return i < 10 ? 0.1 : (i < 20 ? 0.5 : 1.0); });
    const Raster r = fill(30, 2, [](int i, int) { return i < 10 ? 0.2 : (i < 20 ? 0.5 : 0.9); });
    const IrradianceQuality q = assessIrradiance(r, t);
    ASSERT_EQ(q.regions.size(), 3u);
    EXPECT_EQ(q.regions[0].name, "dark");
    EXPECT_NEAR(q.regions[0].bias, 0.1, 1e-12);
    EXPECT_NEAR(q.regions[0].meanAbsoluteError, 0.1, 1e-12);
    EXPECT_NEAR(q.regions[1].bias, 0.0, 1e-12);
    EXPECT_NEAR(q.regions[2].bias, -0.1, 1e-12);
    EXPECT_EQ(q.regions[2].cells, 20);
    const auto j = q.toJson();
    EXPECT_EQ(j["regions"].size(), 3u);
    EXPECT_TRUE(j.contains("edgeSharpness"));
}

TEST(IrradianceQuality, EmptyOrMismatchedRastersGiveNothing)
{
    const IrradianceQuality q = assessIrradiance(Raster(4, 4), Raster(5, 4));
    EXPECT_EQ(q.litCells, 0);
    EXPECT_EQ(assessIrradiance(Raster(4, 4), Raster(4, 4)).litCells, 0) << "a dark target";
}
