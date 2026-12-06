// Target distributions and image comparison (REQ-CHAT-20261206-003, RES-COPT-016, RES-COPT-019):
// text, drawings, pictures and shapes become the irradiance a design aims at.
#include "optics/ImageFile.h"
#include "optics/ImageMetrics.h"
#include "optics/StrokeFont.h"
#include "optics/SvgShapes.h"
#include "optics/TargetDistribution.h"

#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <numeric>

using namespace resonant;
using namespace resonant::optics;
using nlohmann::json;

namespace {
constexpr double kPi = 3.14159265358979323846;

// Connected parts of the mask (4-neighbours).
int components(const std::vector<unsigned char>& mask, int nx, int ny)
{
    std::vector<int> label(mask.size(), 0);
    int count = 0;
    for (std::size_t s = 0; s < mask.size(); ++s) {
        if (!mask[s] || label[s])
            continue;
        ++count;
        std::vector<std::size_t> stack{s};
        label[s] = count;
        while (!stack.empty()) {
            const std::size_t k = stack.back();
            stack.pop_back();
            const int i = int(k % std::size_t(nx)), j = int(k / std::size_t(nx));
            const int di[] = {1, -1, 0, 0}, dj[] = {0, 0, 1, -1};
            for (int d = 0; d < 4; ++d) {
                const int a = i + di[d], b = j + dj[d];
                if (a < 0 || b < 0 || a >= nx || b >= ny)
                    continue;
                const std::size_t q = std::size_t(b) * nx + a;
                if (mask[q] && !label[q]) {
                    label[q] = count;
                    stack.push_back(q);
                }
            }
        }
    }
    return count;
}

std::string scratch(const std::string& name)
{
    const auto dir = std::filesystem::temp_directory_path() / ("resonant-optics-targets-" + std::to_string(::getpid()));
    std::filesystem::create_directories(dir);
    return (dir / name).string();
}
}  // namespace

TEST(OpticsTargets, TextBecomesOneLitShapePerLetter)
{
    auto t = makeTargetDistribution({{"kind", "text"}, {"text", "RESONANT"}, {"weight", "bold"}}, 256, 128, 0.3, 0.15);
    ASSERT_TRUE(t) << t.message();
    const TargetDistribution& d = t.value();
    EXPECT_EQ(components(d.mask, d.nx, d.ny), 8);  // R E S O N A N T
    EXPECT_GT(d.litFraction(), 0.05);
    EXPECT_LT(d.litFraction(), 0.4);
    EXPECT_DOUBLE_EQ(*std::max_element(d.values.begin(), d.values.end()), 1.0);
    // Left to right as seen from the light's side: the R (first letter) lies at negative x.
    double first = 0, last = 0;
    for (int j = 0; j < d.ny; ++j)
        for (int i = 0; i < d.nx / 8; ++i) {
            first += d.values[std::size_t(j) * d.nx + i + d.nx / 16];
            last += d.values[std::size_t(j) * d.nx + d.nx - 1 - i - d.nx / 16];
        }
    EXPECT_GT(first, 0);
    EXPECT_GT(last, 0);
    // Lower case is drawn as capitals; an unknown character as '?'; weights change the pen.
    auto lower = makeTargetDistribution({{"kind", "text"}, {"text", "resonant"}}, 256, 128, 0.3, 0.15);
    ASSERT_TRUE(lower);
    EXPECT_EQ(lower.value().values, d.values);
    auto light = makeTargetDistribution({{"kind", "text"}, {"text", "RESONANT"}, {"weight", "light"}}, 256, 128, 0.3, 0.15);
    ASSERT_TRUE(light);
    EXPECT_LT(light.value().litFraction(), d.litFraction());
    const TextLayout odd = layoutText("~", TextStyle());
    const TextLayout question = layoutText("?", TextStyle());
    EXPECT_EQ(odd.strokes.size(), question.strokes.size());
    // Two lines, and a cap height given in metres.
    auto two = makeTargetDistribution({{"kind", "text"}, {"text", "SCULPTING\nLIGHT"}}, 256, 256, 0.3, 0.3);
    ASSERT_TRUE(two);
    EXPECT_EQ(components(two.value().mask, 256, 256), 9 + 5);
    auto sized = makeTargetDistribution({{"kind", "text"}, {"text", "I"}, {"capHeight", 0.1}}, 300, 300, 0.3, 0.3);
    ASSERT_TRUE(sized);
    int rows = 0;
    for (int j = 0; j < 300; ++j)
        rows += sized.value().mask[std::size_t(j) * 300 + 150] ? 1 : 0;
    EXPECT_NEAR(rows, 100 * (1 + penWidth("bold")), 3);  // the cap height plus the round pen's ends
}

TEST(OpticsTargets, ATrueTypeFontCanBeNamed)
{
    const std::string font = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf";
    if (!std::filesystem::exists(font))
        GTEST_SKIP() << "no DejaVu Sans Bold on this machine";
    auto t = makeTargetDistribution({{"kind", "text"}, {"text", "RESONANT"}, {"font", font}}, 256, 128, 0.3, 0.15);
    ASSERT_TRUE(t) << t.message();
    EXPECT_EQ(components(t.value().mask, 256, 128), 8);
    EXPECT_FALSE(makeTargetDistribution({{"kind", "text"}, {"text", "X"}, {"font", "/no/such/font.ttf"}}, 64, 64, 0.1, 0.1));
}

TEST(OpticsTargets, SvgPathsArcsTransformsAndFillRulesAreRead)
{
    // A 100 x 100 drawing: a square with a square hole (even-odd), a circle drawn as two arcs, a
    // translated rectangle, a stroked line; text and gradients are ignored and counted.
    const std::string svg = R"svg(<?xml version="1.0"?>
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100">
  <defs><linearGradient id="g"/></defs>
  <path d="M10 10 H40 V40 H10 Z M20 20 h10 v10 h-10 z" fill-rule="evenodd"/>
  <path d="M60 25 a15 15 0 1 0 30 0 a15 15 0 1 0 -30 0"/>
  <g transform="translate(50 50)"><rect x="5" y="20" width="30" height="10" style="fill-opacity:0.5"/></g>
  <line x1="5" y1="95" x2="95" y2="95" stroke="black" stroke-width="2"/>
  <text x="0" y="0">ignored</text>
</svg>)svg";
    auto d = parseSvg(svg);
    ASSERT_TRUE(d) << d.message();
    EXPECT_EQ(d.value().width, 100);
    EXPECT_GE(d.value().ignored, 2);
    auto t = makeTargetDistribution({{"kind", "svg"}, {"svg", svg}, {"margin", 0.0}, {"fit", "stretch"}}, 100, 100, 0.1, 0.1);
    ASSERT_TRUE(t) << t.message();
    auto at = [&](double x, double y) {  // drawing coordinates (y down) -> the target's cell
        const int i = int(x), j = 99 - int(y);
        return t.value().values[std::size_t(j) * 100 + i];
    };
    EXPECT_NEAR(at(12, 12), 1.0, 1e-9);   // the square
    EXPECT_NEAR(at(25, 25), 0.0, 1e-9);   // its hole
    EXPECT_NEAR(at(75, 25), 1.0, 1e-9);   // the circle's centre
    EXPECT_NEAR(at(75, 8), 0.0, 1e-9);    // above the circle
    EXPECT_NEAR(at(70, 75), 0.5, 1e-9);   // the translated half-opaque rectangle
    EXPECT_GT(at(50, 95), 0.4);           // the stroked line
    // The circle's area is pi r^2 (arcs flattened finely).
    double area = 0;
    for (int j = 0; j < 100; ++j)
        for (int i = 50; i < 100; ++i)
            if (99 - j < 45)
                area += t.value().values[std::size_t(j) * 100 + i];
    EXPECT_NEAR(area, kPi * 15 * 15, 0.01 * kPi * 15 * 15);
    EXPECT_FALSE(parseSvg("<html><body/></html>"));
    EXPECT_FALSE(parseSvg("<svg viewBox='0 0 10 10'><text>no shapes</text></svg>"));
}

TEST(OpticsTargets, PicturesRoundTripThroughPngAndBecomeTargets)
{
    Raster ramp(64, 32);
    for (int j = 0; j < 32; ++j)
        for (int i = 0; i < 64; ++i)
            ramp.at(i, j) = (i + 0.5) / 64.0 * (j < 16 ? 1.0 : 0.5);
    const std::string path = scratch("ramp.png");
    ASSERT_TRUE(writeGrayPng(path, ramp, 1.0));
    auto img = readImage(path);
    ASSERT_TRUE(img) << img.message();
    ASSERT_EQ(img.value().width, 64);
    ASSERT_EQ(img.value().height, 32);
    for (int j = 0; j < 32; ++j)
        for (int i = 0; i < 64; ++i)
            ASSERT_NEAR(img.value().luminance(i, j), ramp.at(i, j), 0.01) << i << " " << j;  // 8-bit sRGB
    // As a target: the picture stretched over the target, bottom row first.
    auto t = makeTargetDistribution({{"kind", "image"}, {"path", path}, {"margin", 0.0}, {"fit", "stretch"}}, 64, 32, 0.2, 0.1);
    ASSERT_TRUE(t) << t.message();
    EXPECT_NEAR(t.value().values[std::size_t(5) * 64 + 63], 1.0, 0.02);
    EXPECT_NEAR(t.value().values[std::size_t(25) * 64 + 63], 0.5, 0.02);
    // "linear": false keeps the stored (sRGB) values; a channel can be chosen.
    auto stored = makeTargetDistribution({{"kind", "image"}, {"path", path}, {"linear", false}, {"margin", 0.0}, {"fit", "stretch"}}, 64, 32, 0.2, 0.1);
    ASSERT_TRUE(stored);
    EXPECT_GT(stored.value().values[std::size_t(25) * 64 + 32], t.value().values[std::size_t(25) * 64 + 32]);
    EXPECT_FALSE(makeTargetDistribution({{"kind", "image"}, {"path", path}, {"channel", "alpha"}}, 64, 32, 0.2, 0.1));
    EXPECT_FALSE(makeTargetDistribution({{"kind", "image"}, {"path", scratch("missing.png")}}, 64, 32, 0.2, 0.1));
    EXPECT_FALSE(decodeImage({1, 2, 3, 4}));
    // The bundled portrait (public domain) reads.
    auto portrait = readImage(std::string(RESONANT_SOURCE_DIR) + "/examples/optics/assets/fresnel-portrait.png");
    ASSERT_TRUE(portrait) << portrait.message();
    EXPECT_EQ(portrait.value().width, 512);
}

TEST(OpticsTargets, ShapesPaintInOrderAndProcessingFollowsItsOrder)
{
    const json square = {{"type", "rectangle"}, {"center", {0.0, 0.0}}, {"size", {0.06, 0.06}}, {"value", 1.0}};
    const json hole = {{"type", "disc"}, {"center", {0.0, 0.0}}, {"radius", 0.01}, {"value", 0.25}};
    auto t = makeTargetDistribution({{"kind", "shapes"}, {"shapes", {square, hole}}}, 100, 100, 0.1, 0.1);
    ASSERT_TRUE(t) << t.message();
    const auto& v = t.value().values;
    EXPECT_NEAR(v[std::size_t(50) * 100 + 50], 0.25, 1e-9);  // the later, darker disc over the square
    EXPECT_NEAR(v[std::size_t(50) * 100 + 70], 1.0, 1e-9);
    EXPECT_NEAR(v[std::size_t(10) * 100 + 10], 0.0, 1e-9);
    EXPECT_EQ(t.value().mask[std::size_t(50) * 100 + 70], 1);
    EXPECT_EQ(t.value().mask[std::size_t(50) * 100 + 50], 0);
    // invert, threshold, floor and background.
    auto inv = makeTargetDistribution({{"kind", "shapes"}, {"shapes", {square}}, {"processing", {{"invert", true}}}}, 100, 100, 0.1, 0.1);
    ASSERT_TRUE(inv);
    EXPECT_NEAR(inv.value().values[std::size_t(10) * 100 + 10], 1.0, 1e-9);
    EXPECT_NEAR(inv.value().values[std::size_t(50) * 100 + 50], 0.0, 1e-9);
    auto bin = makeTargetDistribution({{"kind", "shapes"}, {"shapes", {square, hole}}, {"processing", {{"threshold", 0.5}}}}, 100, 100, 0.1, 0.1);
    ASSERT_TRUE(bin);
    for (double x : bin.value().values)
        ASSERT_TRUE(x == 0.0 || x == 1.0);
    auto floored = makeTargetDistribution({{"kind", "shapes"}, {"shapes", {square}}, {"processing", {{"floor", 0.1}}}}, 100, 100, 0.1, 0.1);
    ASSERT_TRUE(floored);
    EXPECT_NEAR(floored.value().values[std::size_t(10) * 100 + 10], 0.1, 1e-9);
    auto background = makeTargetDistribution({{"kind", "shapes"}, {"shapes", {square}}, {"processing", {{"background", 1.0}}}}, 100, 100, 0.1, 0.1);
    ASSERT_TRUE(background);
    EXPECT_NEAR(background.value().values[std::size_t(10) * 100 + 10], 0.5, 1e-9);
    // Blur spreads but keeps the total (before the peak is set to 1).
    auto blurredT = makeTargetDistribution({{"kind", "shapes"}, {"shapes", {square}}, {"processing", {{"blur", 2.0}}}}, 100, 100, 0.1, 0.1);
    ASSERT_TRUE(blurredT);
    EXPECT_GT(blurredT.value().values[std::size_t(50) * 100 + 21], 0.05);
    // Points, gradients, values; resampling keeps the mask.
    auto pts = makeTargetDistribution({{"kind", "points"}, {"points", {{{"position", {0.02, 0.0}}, {"radius", 0.004}}, {{"position", {-0.02, 0.0}}, {"power", 0.5}, {"radius", 0.004}}}}}, 100, 100, 0.1, 0.1);
    ASSERT_TRUE(pts);
    EXPECT_NEAR(pts.value().values[std::size_t(50) * 100 + 70], 1.0, 0.05);
    EXPECT_NEAR(pts.value().values[std::size_t(50) * 100 + 30], 0.5, 0.05);
    auto grid = makeTargetDistribution({{"kind", "values"}, {"nx", 2}, {"ny", 1}, {"values", {1.0, 3.0}}}, 4, 2, 0.1, 0.1);
    ASSERT_TRUE(grid);
    EXPECT_NEAR(grid.value().values[0], 1.0 / 3.0, 1e-9);
    EXPECT_NEAR(grid.value().values[3], 1.0, 1e-9);
    const TargetDistribution half = t.value().resampled(50, 50);
    EXPECT_EQ(half.mask.size(), 2500u);
    EXPECT_NEAR(half.sum() * 4, t.value().sum(), 1e-6 * t.value().sum());
}

TEST(OpticsTargets, BadSpecificationsAreRefused)
{
    EXPECT_FALSE(makeTargetDistribution({{"kind", "hologram"}}, 64, 64, 0.1, 0.1));
    EXPECT_FALSE(makeTargetDistribution({{"kind", "text"}}, 64, 64, 0.1, 0.1));
    EXPECT_FALSE(makeTargetDistribution({{"kind", "text"}, {"text", "A"}, {"weight", "heavy"}}, 64, 64, 0.1, 0.1));
    EXPECT_FALSE(makeTargetDistribution({{"kind", "text"}, {"text", "A"}, {"processing", {{"gamma", 0.0}}}}, 64, 64, 0.1, 0.1));
    EXPECT_FALSE(makeTargetDistribution({{"kind", "shapes"}, {"shapes", json::array()}}, 64, 64, 0.1, 0.1));
    EXPECT_FALSE(makeTargetDistribution({{"kind", "shapes"}, {"shapes", {{{"type", "star"}}}}}, 64, 64, 0.1, 0.1));
    EXPECT_FALSE(makeTargetDistribution({{"kind", "shapes"}, {"shapes", {{{"type", "disc"}, {"value", 0.0}}}}}, 64, 64, 0.1, 0.1));  // dark everywhere
    EXPECT_FALSE(makeTargetDistribution({{"kind", "values"}, {"nx", 2}, {"ny", 2}, {"values", {1.0, -1.0, 0.0, 0.0}}}, 64, 64, 0.1, 0.1));
    EXPECT_FALSE(makeTargetDistribution({{"kind", "text"}, {"text", "A"}}, 1, 64, 0.1, 0.1));
}

TEST(OpticsTargets, ComparisonMetricsMeasureTheDistributionNotItsScale)
{
    auto t = makeTargetDistribution({{"kind", "text"}, {"text", "AB"}, {"processing", {{"floor", 0.05}}}}, 64, 64, 0.1, 0.1);
    ASSERT_TRUE(t);
    const Raster T = t.value().raster();
    Raster scaled = T;
    for (double& v : scaled.v)
        v *= 7.5;
    const ImageComparison same = compareImages(scaled, T, t.value().mask);
    EXPECT_NEAR(same.ncc, 1.0, 1e-12);
    EXPECT_NEAR(same.ssim, 1.0, 1e-12);
    EXPECT_NEAR(same.rmse, 0.0, 1e-12);
    EXPECT_NEAR(same.maskPower, same.targetMaskPower, 1e-12);
    EXPECT_NEAR(same.contrast, same.targetContrast, 1e-9);
    Raster inverted = T;
    for (double& v : inverted.v)
        v = 1.0 - v;
    EXPECT_LT(compareImages(inverted, T).ncc, -0.99);
    Raster uniform(64, 64, 1.0);
    const ImageComparison flat = compareImages(uniform, T, t.value().mask);
    EXPECT_NEAR(flat.ncc, 0.0, 1e-9);
    EXPECT_NEAR(flat.contrast, 1.0, 1e-12);
    EXPECT_LT(flat.ssim, 0.5);
    const Raster diff = differenceMap(scaled, T);
    for (double v : diff.v)
        ASSERT_NEAR(v, 0.0, 1e-12);
}
