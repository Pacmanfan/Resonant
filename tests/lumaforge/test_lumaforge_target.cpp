// The target's processing pipeline (REQ-CHAT-20261206-015, RES-LUMA-009): each step against its
// definition, the order of the recorded steps, black-and-white and grey targets, and the
// refusals that name the step.
#include "LumaProject.h"
#include "TargetAssessment.h"
#include "TargetProcessing.h"

#include <gtest/gtest.h>

#include <cmath>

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
