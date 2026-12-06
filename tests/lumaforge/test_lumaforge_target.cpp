// The target (REQ-CHAT-20261206-015, RES-LUMA-009): each processing step against its definition,
// the order of the recorded steps, black-and-white and grey targets, the refusals that name the
// step; the pipeline through the optical engine (text, patterns, custom definitions, PNG and SVG
// read by the engine, processed, fitted, the engine's distribution); the window's adjustments;
// the achievable-target assessment; the service's target operations.
#include "ChoiceCatalog.h"
#include "LumaForgeService.h"
#include "LumaProject.h"
#include "TargetAssessment.h"
#include "TargetPipeline.h"
#include "TargetProcessing.h"

#include "optics/ImageFile.h"

#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>

using namespace lumaforge;
using nlohmann::json;

namespace {

// A grey ramp: value (i + 2 j) / (nx + 2 ny), distinct everywhere.
GrayRaster ramp(int nx, int ny)
{
    GrayRaster r(nx, ny);
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i)
            r.at(i, j) = double(i + 2 * j) / double(nx + 2 * ny);
    return r;
}

double sum(const GrayRaster& r)
{
    double s = 0;
    for (double v : r.v)
        s += v;
    return s;
}

GrayRaster run(const GrayRaster& r, const json& steps, const std::string& mode = "grayscale")
{
    auto out = applyProcessing(r, steps, mode);
    EXPECT_TRUE(out) << out.message();
    return out ? out.take() : GrayRaster();
}

}  // namespace

TEST(LumaTarget, QuarterTurnsAndMirrorsAreExact)
{
    const GrayRaster r = ramp(5, 3);
    const GrayRaster q = rotated(r, 90);
    ASSERT_EQ(q.nx, 3);
    ASSERT_EQ(q.ny, 5);
    // Counter-clockwise in a picture whose rows run upwards: the bottom row becomes the right column.
    for (int i = 0; i < 5; ++i)
        EXPECT_DOUBLE_EQ(q.at(2, i), r.at(i, 0));
    EXPECT_EQ(rotated(rotated(r, 180), 180).v, r.v);
    EXPECT_EQ(rotated(rotated(r, 90), -90).v, r.v);
    EXPECT_EQ(rotated(r, 360).v, r.v);
    const GrayRaster h = run(r, json::array({{{"op", "flip"}, {"axis", "horizontal"}}}));
    EXPECT_DOUBLE_EQ(h.at(0, 1), r.at(4, 1));
    const GrayRaster v = run(r, json::array({{{"op", "flip"}, {"axis", "vertical"}}}));
    EXPECT_DOUBLE_EQ(v.at(3, 0), r.at(3, 2));
}

TEST(LumaTarget, AnOddAngleGrowsTheCanvasAndKeepsTheLight)
{
    GrayRaster square(40, 40, 0.0);
    for (int j = 10; j < 30; ++j)
        for (int i = 10; i < 30; ++i)
            square.at(i, j) = 1.0;
    const GrayRaster r = rotated(square, 45);
    EXPECT_EQ(r.nx, int(std::ceil(40 * std::sqrt(2.0) - 1e-9)));
    EXPECT_EQ(r.nx, r.ny);
    EXPECT_NEAR(sum(r), sum(square), 0.02 * sum(square)) << "rotation moves the light, it does not make or lose it";
    // The corners of the grown canvas are outside the picture: dark.
    EXPECT_DOUBLE_EQ(r.at(0, 0), 0.0);
    EXPECT_NEAR(r.at(r.nx / 2, r.ny / 2), 1.0, 1e-12);
}

TEST(LumaTarget, CropResizeAndAspectFollowTheirDefinitions)
{
    const GrayRaster r = ramp(10, 8);
    const GrayRaster c = cropped(r, 0.2, 0.25, 0.7, 1.0);
    ASSERT_EQ(c.nx, 5);
    ASSERT_EQ(c.ny, 6);
    EXPECT_DOUBLE_EQ(c.at(0, 0), r.at(2, 2));
    // Area-weighted resizing keeps the mean exactly when the sizes divide, and averages blocks.
    const GrayRaster half = resampledArea(r, 5, 4);
    EXPECT_NEAR(half.mean(), r.mean(), 1e-15);
    EXPECT_NEAR(half.at(1, 1), 0.25 * (r.at(2, 2) + r.at(3, 2) + r.at(2, 3) + r.at(3, 3)), 1e-15);
    const GrayRaster odd = resampledArea(r, 7, 3);
    EXPECT_NEAR(odd.mean(), r.mean(), 1e-12);
    // Aspect: a 10 x 8 picture made square, by cropping the sides or padding the top and bottom.
    const GrayRaster square = run(r, json::array({{{"op", "aspect"}, {"ratio", 1.0}, {"fit", "crop"}}}));
    EXPECT_EQ(square.nx, 8);
    EXPECT_EQ(square.ny, 8);
    EXPECT_DOUBLE_EQ(square.at(0, 0), r.at(1, 0));
    const GrayRaster padded = run(r, json::array({{{"op", "aspect"}, {"ratio", 1.0}, {"fit", "pad"}}}));
    EXPECT_EQ(padded.nx, 10);
    EXPECT_EQ(padded.ny, 10);
    EXPECT_DOUBLE_EQ(padded.at(4, 0), 0.0);
    EXPECT_DOUBLE_EQ(padded.at(4, 1), r.at(4, 0));
}

TEST(LumaTarget, ToneStepsAndTheTwoTargetTypes)
{
    GrayRaster r(4, 1);
    r.v = {0.0, 0.25, 0.5, 0.9};
    EXPECT_EQ(run(r, json::array({{{"op", "invert"}}})).v, (std::vector<double>{1.0, 0.75, 0.5, 1.0 - 0.9}));
    const GrayRaster bright = run(r, json::array({{{"op", "brightness"}, {"amount", 0.2}}}));
    EXPECT_DOUBLE_EQ(bright.v[1], 0.45);
    EXPECT_DOUBLE_EQ(bright.v[3], 1.0) << "clamped";
    const GrayRaster contrast = run(r, json::array({{{"op", "contrast"}, {"amount", 2.0}}}));
    EXPECT_DOUBLE_EQ(contrast.v[1], 0.0);
    EXPECT_DOUBLE_EQ(contrast.v[2], 0.5);
    const GrayRaster gamma = run(r, json::array({{{"op", "gamma"}, {"gamma", 2.0}}}));
    EXPECT_DOUBLE_EQ(gamma.v[1], 0.0625);
    EXPECT_EQ(run(r, json::array({{{"op", "threshold"}, {"level", 0.3}}})).v, (std::vector<double>{0, 0, 1, 1}));
    // Black and white without a threshold step: at one half. Grey keeps its levels.
    EXPECT_EQ(run(r, json::array(), "binary").v, (std::vector<double>{0, 0, 1, 1}));
    EXPECT_EQ(run(r, json::array(), "grayscale").v, r.v);
    // The order of the steps is the order recorded.
    const json a = json::array({{{"op", "brightness"}, {"amount", 0.3}}, {{"op", "gamma"}, {"gamma", 2.0}}});
    const json b = json::array({{{"op", "gamma"}, {"gamma", 2.0}}, {{"op", "brightness"}, {"amount", 0.3}}});
    EXPECT_NE(run(r, a).v, run(r, b).v);
}

TEST(LumaTarget, ColourBecomesGreyByTheChosenChannel)
{
    ColorPicture p;
    p.nx = 2;
    p.ny = 1;
    p.rgb = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};  // red, blue
    auto lum = applyProcessing(p, json::array(), "grayscale");
    ASSERT_TRUE(lum);
    EXPECT_NEAR(lum.value().v[0], 0.2126, 1e-7);
    EXPECT_NEAR(lum.value().v[1], 0.0722, 1e-7);
    auto red = applyProcessing(p, json::array({{{"op", "grayscale"}, {"channel", "red"}}}), "grayscale");
    ASSERT_TRUE(red);
    EXPECT_EQ(red.value().v, (std::vector<double>{1.0, 0.0}));
    EXPECT_FALSE(applyProcessing(ColorPicture{}, json::array(), "binary"));
}

TEST(LumaTarget, ARecordedPipelineIsCheckedStepByStep)
{
    EXPECT_TRUE(validateProcessing(json::array()));
    auto message = [](const json& steps) {
        const Status s = validateProcessing(steps);
        EXPECT_FALSE(s) << steps.dump();
        return s.message();
    };
    EXPECT_NE(message(json::object()).find("a list"), std::string::npos);
    EXPECT_NE(message(json::array({{{"op", "sharpen"}}})).find("unknown operation 'sharpen'"), std::string::npos);
    EXPECT_NE(message(json::array({{{"op", "invert"}}, {{"op", "grayscale"}}})).find("comes first"), std::string::npos);
    EXPECT_NE(message(json::array({{{"op", "gamma"}, {"gamma", 50}}})).find("from 0.1 to 10"), std::string::npos);
    EXPECT_NE(message(json::array({{{"op", "rotate"}}})).find("'degrees' is required"), std::string::npos);
    EXPECT_NE(message(json::array({{{"op", "resize"}, {"nx", 10.5}, {"ny", 4}}})).find("whole number"), std::string::npos);
    EXPECT_NE(message(json::array({{{"op", "invert"}, {"strength", 1}}})).find("unknown parameter 'strength'"), std::string::npos);
    EXPECT_NE(message(json::array({{{"op", "flip"}, {"axis", "diagonal"}}})).find("unknown value"), std::string::npos);
    EXPECT_NE(message(json::array({{{"op", "crop"}, {"left", 0.6}, {"bottom", 0}, {"right", 0.4}, {"top", 1}}})).find("right edge"),
              std::string::npos);
    EXPECT_NE(message(json::array({{{"op", "invert"}}, {{"op", "rotate"}, {"degrees", "ninety"}}})).find("processing step 2"),
              std::string::npos);
    // Every operation is described in words.
    EXPECT_EQ(describeStep({{"op", "rotate"}, {"degrees", 90}}), "Rotate 90°");
    EXPECT_EQ(describeStep({{"op", "threshold"}, {"level", 0.4}}), "Black and white at 40%");
    EXPECT_EQ(processingOperations().size(), 11u);
}

namespace {

// A black-and-white target of vertical bars `width` cells wide with gaps as wide, over 100 x 100.
GrayRaster bars(int width)
{
    GrayRaster r(100, 100, 0.0);
    for (int j = 0; j < 100; ++j)
        for (int i = 10; i < 90; ++i)
            r.at(i, j) = ((i - 10) / width) % 2 == 0 ? 1.0 : 0.0;
    return r;
}

bool hasAdjustment(const TargetAssessment& a, const std::string& id)
{
    for (const auto& adj : a.adjustments)
        if (adj.id == id)
            return true;
    return false;
}

}  // namespace

TEST(LumaTarget, TheLightsAngularSizeComesFromTheEnginesSource)
{
    LumaProject p = LumaProject::create("Light");
    auto sun = lightAngularSize(p);
    ASSERT_TRUE(sun) << sun.message();
    EXPECT_NEAR(sun.value(), 2 * 4.65e-3, 1e-12) << "the solar disc";
    p.light.preset = "laser";
    auto laser = lightAngularSize(p);
    ASSERT_TRUE(laser);
    EXPECT_LT(laser.value(), 1e-3);
    p.light.preset = "ambient";
    auto ambient = lightAngularSize(p);
    ASSERT_TRUE(ambient);
    EXPECT_NEAR(ambient.value(), 2 * M_PI / 3, 1e-9) << "cos: half intensity at 60 degrees";
}

TEST(LumaTarget, TheAssessmentStatesWhatAPassiveOpticCannotDo)
{
    LumaProject p = LumaProject::create("Assess");
    p.projection.distance = 1.0;
    p.projection.size = 0.20;  // 2 mm per cell over 100 cells
    // Sunlight at 1 m blurs by about 9.3 mm: 1-cell (2 mm) bars are lost, 10-cell (20 mm) bars are not.
    const TargetAssessment fine = assessTarget(bars(1), p);
    EXPECT_EQ(fine.verdict, "limited");
    EXPECT_NEAR(fine.blur, 2 * std::tan(4.65e-3) * 1.0, 1e-12);
    EXPECT_NEAR(fine.finestFeature, 0.002, 1e-12);
    EXPECT_GT(fine.lostDetail, 0.9);
    EXPECT_TRUE(hasAdjustment(fine, "larger-image"));
    EXPECT_TRUE(hasAdjustment(fine, "closer"));
    // Energy: a 0.1 m optic, a 0.2 m image, 40% of it lit: the bright parts get 0.25 / 0.4 of the
    // irradiance on the optic, which is dim.
    const TargetAssessment wide = assessTarget(bars(10), p);
    EXPECT_NEAR(wide.litFraction, 0.4, 1e-12);
    EXPECT_NEAR(wide.concentration, (0.1 * 0.1) / (0.2 * 0.2) / 0.4, 1e-12);
    EXPECT_TRUE(hasAdjustment(wide, "smaller-image"));
    // A 0.1 m image (1 mm cells): 10 mm bars are wider than the blur, and the light is concentrated.
    p.projection.size = 0.10;
    const TargetAssessment coarse = assessTarget(bars(10), p);
    EXPECT_EQ(coarse.lostDetail, 0.0);
    EXPECT_NEAR(coarse.concentration, 1.0 / 0.4, 1e-12);
    EXPECT_EQ(coarse.verdict, "achievable") << coarse.toJson().dump();
    p.projection.size = 0.20;
    // A laser keeps even the fine bars.
    p.light.preset = "laser";
    EXPECT_EQ(assessTarget(bars(1), p).lostDetail, 0.0);
    // Ambient light cannot form an image.
    p.light.preset = "ambient";
    const TargetAssessment ambient = assessTarget(bars(10), p);
    EXPECT_EQ(ambient.verdict, "unrealistic");
    EXPECT_TRUE(hasAdjustment(ambient, "use-sunlight"));
    // A dark target is impossible; inverting it is offered as a processing step.
    p.light.preset = "sunlight";
    const TargetAssessment dark = assessTarget(GrayRaster(50, 50, 0.0), p);
    EXPECT_EQ(dark.verdict, "unrealistic");
    ASSERT_TRUE(hasAdjustment(dark, "invert"));
    EXPECT_EQ(dark.adjustments.front().change["settings"]["processing"].back().value("op", std::string()), "invert");
    // A large image is dim; a uniform one only spreads the light.
    p.projection.size = 1.0;
    const TargetAssessment dim = assessTarget(bars(20), p);
    EXPECT_LT(dim.concentration, 1.0);
    EXPECT_TRUE(hasAdjustment(dim, "smaller-image"));
    EXPECT_EQ(assessTarget(GrayRaster(50, 50, 1.0), p).verdict, "limited");
    // Grey targets are relative.
    p.target.mode = "grayscale";
    EXPECT_NE(assessTarget(bars(20), p).toJson()["findings"].dump().find("relative irradiance"), std::string::npos);
}

namespace {

namespace fs = std::filesystem;

// The share of a grid region at or above half: [i0, i1) x [j0, j1) of the fitted grid.
double litShare(const GrayRaster& r, int i0, int i1, int j0, int j1)
{
    int lit = 0, n = 0;
    for (int j = j0; j < j1; ++j)
        for (int i = i0; i < i1; ++i) {
            lit += r.at(i, j) >= 0.5;
            ++n;
        }
    return n > 0 ? double(lit) / n : 0.0;
}

// A grey PNG written by the engine: `nx` x `ny`, lit where `lit(i, j)` (row 0 at the bottom).
template <class F>
std::string pngBytes(int nx, int ny, F lit)
{
    resonant::optics::Raster r(nx, ny, 0.0);
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i)
            r.at(i, j) = lit(i, j) ? 1.0 : 0.0;
    const fs::path path = fs::temp_directory_path() / ("lumaforge-target-" + std::to_string(::testing::UnitTest::GetInstance()->random_seed()) + "-" +
                                                       ::testing::UnitTest::GetInstance()->current_test_info()->name() + ".png");
    EXPECT_TRUE(resonant::optics::writeGrayPng(path.string(), r, 1.0));
    std::ifstream in(path, std::ios::binary);
    std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::error_code ec;
    fs::remove(path, ec);
    return bytes;
}

LumaProject imageProject(const std::string& name, const std::string& bytes, double aspect)
{
    LumaProject p;
    p.target.kind = "image";
    p.target.image = "target/original" + name.substr(name.rfind('.'));
    p.target.imageName = name;
    p.target.width = p.projection.size;
    p.target.height = p.projection.size / aspect;
    p.blobs[p.target.image] = bytes;
    return p;
}

json okResult(const json& reply)
{
    EXPECT_TRUE(reply.value("ok", false)) << reply.dump();
    return reply.value("result", json());
}

}  // namespace

TEST(LumaTarget, TheEngineDrawsTextPatternsAndCustomDefinitions)
{
    LumaProject p;
    p.target.kind = "text";
    p.target.text = "LUMA";
    auto t = processTarget(p, 128);
    ASSERT_TRUE(t) << t.message();
    EXPECT_TRUE(t.value().hasDistribution);
    EXPECT_NE(t.value().description.find("LUMA"), std::string::npos) << t.value().description;
    EXPECT_EQ(t.value().fitted.nx, 128);
    EXPECT_EQ(t.value().distribution.nx, 128);
    EXPECT_GT(t.value().distribution.litFraction(), 0.02);
    EXPECT_LT(t.value().distribution.litFraction(), 0.6);
    double peak = 0;
    for (double v : t.value().distribution.values)
        peak = std::max(peak, v);
    EXPECT_DOUBLE_EQ(peak, 1.0) << "the engine's distribution has peak 1";
    for (double v : t.value().fitted.v)
        EXPECT_TRUE(v == 0.0 || v == 1.0) << "a black-and-white text is thresholded";

    // Every pattern the catalogue offers is drawn by the engine.
    for (const Choice& c : patternChoices()) {
        p.target.kind = "pattern";
        p.target.pattern = c.id;
        p.target.mode = c.group == "grayscale" ? "grayscale" : "binary";
        auto q = processTarget(p, 64);
        ASSERT_TRUE(q) << c.id << ": " << q.message();
        EXPECT_TRUE(q.value().hasDistribution) << c.id;
        EXPECT_GT(q.value().distribution.litFraction(), 0.0) << c.id;
    }
    p.target.pattern = "ring";
    p.target.mode = "binary";
    const GrayRaster ring = processTarget(p, 64).value().fitted;
    EXPECT_EQ(ring.at(32, 32), 0.0) << "the ring's centre is dark";
    EXPECT_EQ(ring.at(32, 32 + 23), 1.0) << "the ring itself is lit";
    p.target.pattern = "gradient";
    p.target.mode = "grayscale";
    const GrayRaster g = processTarget(p, 64).value().fitted;
    EXPECT_LT(g.at(2, 32), 0.2);
    EXPECT_GT(g.at(61, 32), 0.9);
    EXPECT_GT(g.at(40, 32), g.at(20, 32)) << "a gradient grows from left to right";

    // A custom definition: a rectangle over the left half of a 0.2 m square target.
    p.target.kind = "custom";
    p.target.mode = "binary";
    p.target.definition = {{"kind", "shapes"}, {"shapes", {{{"type", "rectangle"}, {"center", {-0.05, 0.0}}, {"size", {0.1, 0.2}}}}}};
    auto c = processTarget(p, 64);
    ASSERT_TRUE(c) << c.message();
    EXPECT_NEAR(c.value().distribution.litFraction(), 0.5, 0.03);
    EXPECT_GT(litShare(c.value().fitted, 0, 30, 0, 64), 0.95);
    EXPECT_LT(litShare(c.value().fitted, 34, 64, 0, 64), 0.05);

    // An empty target is refused with what to do.
    p.target.kind = "text";
    p.target.text = " ";
    auto e = processTarget(p, 64);
    EXPECT_FALSE(e);
    EXPECT_NE(e.message().find("empty"), std::string::npos);
}

TEST(LumaTarget, AnImportedPictureIsReadByTheEngineProcessedAndFitted)
{
    // 60 x 30 pixels, lit on the left half.
    const std::string png = pngBytes(60, 30, [](int i, int) { return i < 30; });
    LumaProject p = imageProject("half.png", png, 2.0);
    auto t = processTarget(p, 128);
    ASSERT_TRUE(t) << t.message();
    EXPECT_EQ(t.value().sourceWidth, 60);
    EXPECT_EQ(t.value().sourceHeight, 30);
    EXPECT_EQ(t.value().fitted.nx, 128);
    EXPECT_EQ(t.value().fitted.ny, 64) << "the target has the picture's proportions";
    EXPECT_GT(litShare(t.value().fitted, 0, 62, 0, 64), 0.95);
    EXPECT_LT(litShare(t.value().fitted, 66, 128, 0, 64), 0.05);
    EXPECT_NEAR(t.value().distribution.litFraction(), 0.5, 0.02);

    // Turned half way round, the light is on the right; inverted, it is on the left again.
    p.target.processing = json::array({{{"op", "rotate"}, {"degrees", 180}}});
    auto r = processTarget(p, 128);
    ASSERT_TRUE(r) << r.message();
    EXPECT_GT(litShare(r.value().fitted, 66, 128, 0, 64), 0.95);
    p.target.processing.push_back({{"op", "invert"}});
    EXPECT_GT(litShare(processTarget(p, 128).value().fitted, 0, 62, 0, 64), 0.95);
    EXPECT_EQ(processTarget(p, 128).value().steps.size(), 2u);

    // On a square target the picture keeps its shape: dark bands above and below.
    p.target.processing = json::array();
    p.target.height = p.target.width;
    auto sq = processTarget(p, 64);
    ASSERT_TRUE(sq);
    EXPECT_EQ(sq.value().fitted.ny, 64);
    EXPECT_LT(litShare(sq.value().fitted, 0, 64, 0, 14), 0.01) << "padded below";
    EXPECT_LT(litShare(sq.value().fitted, 0, 64, 50, 64), 0.01) << "padded above";
    EXPECT_GT(litShare(sq.value().fitted, 0, 30, 18, 46), 0.95);
    // Stretched, it fills the target.
    p.target.fit = "stretch";
    EXPECT_GT(litShare(processTarget(p, 64).value().fitted, 0, 30, 0, 64), 0.95);

    // A picture the engine cannot decode is refused with its name.
    p.blobs[p.target.image] = "not a picture";
    auto bad = processTarget(p, 64);
    EXPECT_FALSE(bad);
    EXPECT_NE(bad.message().find("half.png"), std::string::npos) << bad.message();
}

TEST(LumaTarget, AnSvgDrawingIsDrawnByTheEngineOverItsOwnViewBox)
{
    const std::string svg = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 50"><rect x="0" y="0" width="50" height="50"/></svg>)";
    auto size = pictureSize(".svg", svg);
    ASSERT_TRUE(size) << size.message();
    EXPECT_DOUBLE_EQ(size.value().first, 100.0);
    EXPECT_DOUBLE_EQ(size.value().second, 50.0);
    LumaProject p = imageProject("logo.svg", svg, 2.0);
    auto t = processTarget(p, 128);
    ASSERT_TRUE(t) << t.message();
    EXPECT_NE(t.value().description.find("logo.svg"), std::string::npos);
    EXPECT_GT(litShare(t.value().fitted, 0, 62, 0, 64), 0.95);
    EXPECT_LT(litShare(t.value().fitted, 66, 128, 0, 64), 0.05);
    EXPECT_FALSE(pictureSize(".svg", "<svg"));
}

TEST(LumaTarget, ADarkTargetHasNoDistributionAndTheAssessmentOffersToInvertIt)
{
    LumaProject p;
    p.target.kind = "pattern";
    p.target.pattern = "spot";
    p.target.processing = json::array({{{"op", "brightness"}, {"amount", -1.0}}});
    auto t = processTarget(p, 64);
    ASSERT_TRUE(t) << t.message();
    EXPECT_FALSE(t.value().hasDistribution);
    EXPECT_NE(t.value().problem.find("dark everywhere"), std::string::npos);
    EXPECT_FALSE(t.value().summary().value("available", true));
    const TargetAssessment a = assessTarget(t.value().fitted, p);
    EXPECT_EQ(a.verdict, "unrealistic");
    bool invert = false;
    for (const TargetAdjustment& adj : a.adjustments)
        invert = invert || adj.id == "invert";
    EXPECT_TRUE(invert);
}

TEST(LumaTarget, TheWindowsAdjustmentsRoundTripThroughTheRecordedPipeline)
{
    PictureAdjustments a;
    a.channel = "green";
    a.cutLeft = 0.1;
    a.cutRight = 0.2;
    a.cutTop = 0.05;
    a.rotate = 90;
    a.mirrorLeftRight = true;
    a.aspect = 1.5;
    a.aspectFit = "pad";
    a.resizeWidth = 300;
    a.invert = true;
    a.brightness = 0.1;
    a.contrast = 1.5;
    a.gamma = 2.2;
    a.threshold = 0.4;
    const json steps = a.processing(400, 200, true);
    ASSERT_TRUE(validateProcessing(steps)) << validateProcessing(steps).message() << steps.dump();
    EXPECT_EQ(steps.size(), 12u - 1u) << "every control but the top-to-bottom mirror records a step";
    EXPECT_EQ(steps[0].value("op", std::string()), "grayscale");
    EXPECT_EQ(steps.back().value("op", std::string()), "threshold");
    PictureAdjustments b;
    ASSERT_TRUE(adjustmentsOf(steps, b));
    EXPECT_EQ(b.channel, "green");
    EXPECT_NEAR(b.cutRight, 0.2, 1e-12);
    EXPECT_NEAR(b.cutTop, 0.05, 1e-12);
    EXPECT_EQ(b.rotate, 90.0);
    EXPECT_TRUE(b.mirrorLeftRight);
    EXPECT_FALSE(b.mirrorTopBottom);
    EXPECT_EQ(b.aspectFit, "pad");
    EXPECT_EQ(b.resizeWidth, 300);
    EXPECT_TRUE(b.invert);
    EXPECT_EQ(b.gamma, 2.2);
    EXPECT_EQ(b.threshold, 0.4);
    // The resize keeps the shape the steps before it give: 1.5 after the aspect step.
    for (const json& s : steps)
        if (s.value("op", std::string()) == "resize")
            EXPECT_EQ(s.value("ny", 0), 200);
    // Without the aspect step: 400 x 200, cut left half -> 200 x 200, turned a quarter -> square.
    PictureAdjustments c;
    c.cutLeft = 0.5;
    c.rotate = 90;
    EXPECT_NEAR(c.aspectBeforeResize(400, 200), 1.0, 1e-9);
    c.cutLeft = 0;
    EXPECT_NEAR(c.aspectBeforeResize(400, 200), 0.5, 1e-9) << "a quarter turn swaps the sides";
    // A grey target records no threshold; the defaults record nothing.
    EXPECT_EQ(PictureAdjustments().processing(10, 10, true), json::array());
    a.threshold = 0.4;
    for (const json& s : a.processing(400, 200, false))
        EXPECT_NE(s.value("op", std::string()), "threshold");
    // A pipeline recorded in another order (through the API) is not the window's form.
    EXPECT_FALSE(adjustmentsOf(json::array({{{"op", "invert"}}, {{"op", "rotate"}, {"degrees", 90}}}), b));
    EXPECT_FALSE(adjustmentsOf(json::array({{{"op", "invert"}}, {{"op", "invert"}}}), b));
    EXPECT_TRUE(adjustmentsOf(json::array(), b));
}

TEST(LumaTarget, TheServicePreviewsDistributesAndAssessesTheTarget)
{
    LumaForgeService service;
    okResult(service.call("project.new"));
    EXPECT_FALSE(service.call("target.preview").value("ok", true)) << "no target yet";
    okResult(service.call("workflow.update", {{"stage", 1}, {"settings", {{"kind", "text"}, {"text", "LUMA"}}}}));
    EXPECT_EQ(okResult(service.call("target.operations")).size(), processingOperations().size());

    const fs::path png = fs::temp_directory_path() / ("lumaforge-target-preview-" + std::to_string(::testing::UnitTest::GetInstance()->random_seed()) + ".png");
    const json preview = okResult(service.call("target.preview", {{"resolution", 64}, {"path", png.string()}}));
    EXPECT_TRUE(preview.value("available", false));
    EXPECT_EQ(preview["grid"].value("nx", 0), 64);
    EXPECT_GT(preview.value("litFraction", 0.0), 0.0);
    EXPECT_TRUE(fs::exists(png));
    auto read = resonant::optics::readImage(png.string());
    ASSERT_TRUE(read) << read.message();
    EXPECT_EQ(read.value().width, 64);
    std::error_code ec;
    fs::remove(png, ec);

    const json d = okResult(service.call("target.distribution", {{"nx", 32}, {"ny", 16}}));
    EXPECT_EQ(d["values"].size(), 32u * 16u);
    EXPECT_FALSE(service.call("target.distribution", {{"nx", 1024}, {"ny", 1024}}).value("ok", true)) << "too many cells";
    const json a = okResult(service.call("target.assess"));
    EXPECT_TRUE(a.contains("verdict"));
    EXPECT_TRUE(a.contains("target"));

    // A wrong step is refused with its place and its problem.
    const json bad = service.call("workflow.update", {{"stage", 1}, {"settings", {{"processing", {{{"op", "rotate"}}}}}}});
    EXPECT_FALSE(bad.value("ok", true));
    EXPECT_NE(bad.dump().find("degrees"), std::string::npos) << bad.dump();
    // A custom definition the engine cannot draw is refused with the engine's reason.
    json star = json::object();
    star["type"] = "star";
    json definition = json::object();
    definition["kind"] = "shapes";
    definition["shapes"] = json::array({star});
    json settings = json::object();
    settings["kind"] = "custom";
    settings["definition"] = definition;
    const json badShape = service.call("workflow.update", {{"stage", 1}, {"settings", settings}});
    EXPECT_FALSE(badShape.value("ok", true));
    EXPECT_NE(badShape.dump().find("unknown shape"), std::string::npos) << badShape.dump();
    EXPECT_FALSE(service.call("workflow.update", {{"stage", 1}, {"settings", {{"definition", {{"kind", "text"}}}}}}).value("ok", true))
        << "a custom definition is shapes, points or values";

    // The target's width is the projected image's width; its proportions stay.
    okResult(service.call("workflow.update", {{"stage", 1}, {"settings", {{"height", 0.1}}}}));
    okResult(service.call("workflow.update", {{"stage", 3}, {"settings", {{"size", 0.4}}}}));
    EXPECT_DOUBLE_EQ(service.project().target.width, 0.4);
    EXPECT_NEAR(service.project().target.height, 0.2, 1e-12);
    okResult(service.call("workflow.update", {{"stage", 1}, {"settings", {{"width", 0.3}}}}));
    EXPECT_DOUBLE_EQ(service.project().projection.size, 0.3);
}
