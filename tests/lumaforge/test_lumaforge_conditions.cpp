// The diffractive designer's goals of several conditions and of colour (REQ-CHAT-20261206-026;
// RES-LUMA-027, RES-WOPT-011, RES-WOPT-013; prompt §15, §29.7, Demos G and I): one surface showing
// two pictures under two light angles, two wavelengths or in two planes, each condition propagated
// independently and measured against both pictures, with the compromise against lone designs; the
// relief and its feasibility under both conditions; the colour of a grating and of a thin film
// computed from their spectral responses, against the grating equation, a closed-form film, a
// matched pigment and the wave engine's own sampled grating.
#include "ColourDesign.h"
#include "ConditionDesign.h"
#include "DiffractiveDesign.h"
#include "HybridBench.h"
#include "compute/ThreadPool.h"
#include "fabrication/ProcessFeasibility.h"
#include "optics/OpticalMaterialData.h"

#include <gtest/gtest.h>

#include <cmath>
#include <complex>

using namespace lumaforge;
using nlohmann::json;
namespace fab = resonant::fabrication;
namespace optics = resonant::optics;

namespace {

constexpr double kPi = 3.141592653589793238462643383280;
constexpr double kDegree = kPi / 180.0;

const DemoView* viewOf(const DiffractiveSimulation& s, const std::string& id)
{
    for (const DemoView& v : s.views)
        if (v.id == id)
            return &v;
    return nullptr;
}

double conditionValue(const DiffractiveSimulation& s, std::size_t k, const char* metric)
{
    return s.metrics.at("conditions").at(k).at("metrics").at(metric).get<double>();
}

}  // namespace

TEST(LumaDiffractive, OneSurfaceShowsTwoPicturesUnderTwoLightAngles)
{
    resonant::compute::ThreadPool pool(4);
    const DiffractiveDesign d = defaultTwoImagesDesign();
    ASSERT_TRUE(validateDiffractiveDesign(d)) << validateDiffractiveDesign(d).message();
    auto rec = recommendStructure(d);
    ASSERT_TRUE(rec) << rec.message();
    EXPECT_TRUE(rec.value().pending);
    auto sim = simulateDiffractive(d, false, &pool);
    ASSERT_TRUE(sim) << sim.message();
    const DiffractiveSimulation& s = sim.value();
    ASSERT_EQ(s.metrics.at("conditions").size(), 2u);
    for (std::size_t k = 0; k < 2; ++k) {
        const json& c = s.metrics.at("conditions").at(k);
        // A phase hologram of 64 × 64 cells on 8 levels draws a picture of 19 cells with speckle:
        // the element designed for one condition alone reaches about 0.85.
        EXPECT_GT(conditionValue(s, k, "correlation"), 0.75) << k;
        EXPECT_GT(conditionValue(s, k, "efficiency"), 0.15) << k;
        // Each condition shows its own picture and not the other's.
        const std::vector<double> r = c.at("pictureCorrelation").get<std::vector<double>>();
        ASSERT_EQ(r.size(), 2u);
        EXPECT_GT(r[k], r[1 - k] + 0.25) << k;
        // What sharing costs: the lone design is measured the same way.
        ASSERT_TRUE(c.at("alone").is_object());
        EXPECT_GE(c.at("alone").at("efficiency").get<double>(), conditionValue(s, k, "efficiency") - 0.02);
        EXPECT_GE(c.at("alone").at("correlation").get<double>(), conditionValue(s, k, "correlation") - 0.05);
        EXPECT_NEAR(std::abs(c.at("incidence").get<double>()), 0.5 * d.twoImages.angle, 1e-9);
    }
    EXPECT_GT(std::abs(s.metrics.at("shiftCells").get<double>()), 0.3 * d.samples);
    for (const char* id : {"target-a", "target-b", "phase", "relief", "output-a", "output-b", "error-a", "error-b", "compromise", "convergence"})
        EXPECT_NE(viewOf(s, id), nullptr) << id;
    EXPECT_FALSE(s.metrics.at("analysis").empty());
    EXPECT_FALSE(s.metrics.at("compromises").empty());
    // The kept design: the phase map with its key; the same element, not two.
    ASSERT_TRUE(s.designed.has_value());
    EXPECT_TRUE(twoImagesDesigned(*s.designed));
    EXPECT_EQ(s.designed->structure.mapNx, static_cast<std::size_t>(d.samples));
    // The element under the first condition's light at the second's angle shows the second picture:
    // one surface, the condition chooses the picture.
    auto problem = twoImagesProblem(*s.designed, static_cast<std::size_t>(d.samples));
    ASSERT_TRUE(problem) << problem.message();
    optics::WaveCondition swapped = problem.value().conditions[0];
    swapped.incidence = problem.value().conditions[1].incidence;
    swapped.problem.target = problem.value().conditions[1].problem.target;
    auto other = optics::evaluateWaveCondition(swapped, s.designed->structure.phaseMap, 0, 3, &pool);
    ASSERT_TRUE(other) << other.message();
    EXPECT_NEAR(other.value().metrics.correlation, conditionValue(s, 1, "correlation"), 0.02);
    // The relief and its feasibility under both conditions.
    auto relief = diffractiveRelief(*s.designed);
    ASSERT_TRUE(relief) << relief.message();
    EXPECT_EQ(relief.value().nx, static_cast<std::size_t>(d.samples) * 5);
    EXPECT_EQ(relief.value().levels.size(), 8u);
    const fab::ProcessProfile* process = fab::findProcessProfile(fab::genericProcessProfiles(), "greyscale-lithography");
    ASSERT_NE(process, nullptr);
    auto a = assessFabrication(*s.designed, *process, fab::genericProcessProfiles(), false, &pool);
    ASSERT_TRUE(a) << a.message();
    EXPECT_GT(a.value().ideal, 0.15);
    EXPECT_GE(a.value().made, 0.0);
    EXPECT_NE(a.value().figureName.find("weaker picture"), std::string::npos);
}

TEST(LumaDiffractive, TwoWavelengthsNeedADeepReliefAndTwoPlanesTheirDepthOfFocus)
{
    resonant::compute::ThreadPool pool(4);
    DiffractiveDesign d = defaultTwoImagesDesign();
    d.twoImages.condition = "wavelength";
    d.twoImages.wavelength = 532e-9;
    d.levels = 0;
    auto colours = simulateDiffractive(d, false, &pool);
    ASSERT_TRUE(colours) << colours.message();
    EXPECT_GT(colours.value().metrics.at("depthWaves").get<double>(), 1.5);
    for (std::size_t k = 0; k < 2; ++k)
        EXPECT_GT(conditionValue(colours.value(), k, "correlation"), 0.75) << k;
    const double scale = colours.value().metrics.at("conditions").at(1).at("phaseScale").get<double>();
    EXPECT_NEAR(scale, hologramPhaseScale(d, 532e-9), 1e-12);
    EXPECT_GT(scale, 633.0 / 532.0);  // fused silica's dispersion adds to λ_d/λ
    // Two planes, without a lens, 0.1 m and 0.2 m from a 1 mm element: λ(2z/D)² is 25 mm at the
    // nearer, so they can be told apart.
    DiffractiveDesign z = defaultTwoImagesDesign();
    z.twoImages.condition = "distance";
    z.hologram.plane = "fresnel";
    z.hologram.distance = 0.1;
    z.twoImages.distance = 0.2;
    ASSERT_TRUE(validateDiffractiveDesign(z)) << validateDiffractiveDesign(z).message();
    auto planes = simulateDiffractive(z, false, &pool);
    ASSERT_TRUE(planes) << planes.message();
    for (std::size_t k = 0; k < 2; ++k)
        EXPECT_GT(conditionValue(planes.value(), k, "correlation"), 0.7) << k;
    bool focus = false;
    for (const std::string& a : planes.value().metrics.at("analysis").get<std::vector<std::string>>())
        focus = focus || a.find("of focus") != std::string::npos;
    EXPECT_TRUE(focus);
}

TEST(LumaDiffractive, TwoPictureConditionsThatCannotWorkAreRefusedWithTheRange)
{
    DiffractiveDesign d = defaultTwoImagesDesign();
    const AngleRange range = twoImagesAngleRange(d);
    ASSERT_TRUE(range.possible);
    // The pictures a third of the window wide: apart above asin(0.15 λ/dx)·2, within the band below
    // asin(0.35 λ/dx)·2.
    const double dx = d.aperture / d.samples;
    EXPECT_NEAR(range.minimum, 2.0 * std::asin(0.15 * d.wavelength / dx), 1e-12);
    EXPECT_NEAR(range.maximum, 2.0 * std::asin(0.35 * d.wavelength / dx), 1e-12);
    d.twoImages.angle = 0.5 * range.minimum;
    auto s = validateDiffractiveDesign(d);
    ASSERT_FALSE(s);
    EXPECT_NE(s.message().find("overlap"), std::string::npos) << s.message();
    d.twoImages.angle = 1.5 * range.maximum;
    s = validateDiffractiveDesign(d);
    ASSERT_FALSE(s);
    EXPECT_NE(s.message().find("beyond the angles"), std::string::npos) << s.message();
    d = defaultTwoImagesDesign();
    d.twoImages.condition = "wavelength";
    d.twoImages.wavelength = 640e-9;
    EXPECT_FALSE(validateDiffractiveDesign(d));
    d.twoImages.condition = "distance";
    EXPECT_NE(validateDiffractiveDesign(d).message().find("Fresnel"), std::string::npos);
    d = defaultTwoImagesDesign();
    d.twoImages.condition = "polarization";
    EXPECT_FALSE(validateDiffractiveDesign(d));
    d = defaultTwoImagesDesign();
    d.hologram.width = 0.6;
    EXPECT_FALSE(validateDiffractiveDesign(d));
    // The JSON keeps the conditions.
    d = defaultTwoImagesDesign();
    d.twoImages.picture = {{"kind", "text"}, {"text", "B"}};
    auto back = diffractiveDesignFromJson(d.toJson());
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().toJson(), d.toJson());
    EXPECT_FALSE(diffractiveDesignFromJson({{"goal", "two-images"}, {"target", {{"twoImages", {{"angle", "wide"}}}}}}));
}

TEST(LumaDiffractive, AGratingsColourFollowsTheGratingEquationAndTheWaveEngine)
{
    resonant::compute::ThreadPool pool(4);
    const DiffractiveDesign d = defaultColourDesign();
    ASSERT_TRUE(validateDiffractiveDesign(d)) << validateDiffractiveDesign(d).message();
    auto rec = recommendStructure(d);
    ASSERT_TRUE(rec) << rec.message();
    EXPECT_EQ(rec.value().structure.primitive, "linear-grating");
    auto sim = simulateDiffractive(d, false, &pool);
    ASSERT_TRUE(sim) << sim.message();
    const DiffractiveSimulation& s = sim.value();
    // Seen from the normal with the light at 30°: λ = 1.2 µm × sin 30° = 600 nm.
    EXPECT_NEAR(s.metrics.at("predictedWavelength").get<double>(), 600e-9, 1e-12);
    EXPECT_NEAR(s.metrics.at("dominantWavelength").get<double>(), 600e-9, 20e-9);
    // The structure's hue turns with the viewer; the matched pigment's does not.
    EXPECT_GT(s.metrics.at("angleShift").get<double>(), 30.0 * kDegree);
    EXPECT_LT(s.metrics.at("pigmentAngleShift").get<double>(), 1e-6);
    EXPECT_GT(s.metrics.at("luminance").get<double>(), s.metrics.at("pigmentLuminance").get<double>());
    const DemoView* strip = viewOf(s, "colour-view");
    ASSERT_NE(strip, nullptr);
    EXPECT_EQ(strip->kind, "colour");
    EXPECT_EQ(strip->rgb.size(), strip->nx * 2);
    // The pigment row is one colour throughout; the structure's row is not.
    for (std::size_t i = 1; i < strip->nx; ++i)
        for (int c = 0; c < 3; ++c)
            EXPECT_NEAR(strip->rgb[i][c], strip->rgb[0][c], 1e-9);
    double spread = 0.0;
    for (std::size_t i = 0; i < strip->nx; ++i)
        spread = std::max(spread, std::abs(strip->rgb[strip->nx + i][0] - strip->rgb[strip->nx][0]));
    EXPECT_GT(spread, 0.2);
    // The hue plot carries the grating equation as its reference.
    const DemoView* hue = viewOf(s, "hue");
    ASSERT_NE(hue, nullptr);
    EXPECT_EQ(hue->reference.size(), hue->values.size());
    // The wave engine's sampled grating against the colour model's closed-form efficiencies.
    ASSERT_TRUE(s.metrics.at("crossCheck").is_array());
    ASSERT_FALSE(s.metrics.at("crossCheck").empty());
    for (const json& o : s.metrics.at("crossCheck"))
        EXPECT_NEAR(o.at("wave").get<double>(), o.at("model").get<double>(), 0.01) << o.dump();
    // The relief and the feasibility are the grating's.
    auto relief = diffractiveRelief(d);
    ASSERT_TRUE(relief) << relief.message();
    const auto [lo, hi] = std::minmax_element(relief.value().height.begin(), relief.value().height.end());
    EXPECT_NEAR(*hi - *lo, d.colour.depth, 0.05 * d.colour.depth);
    const fab::ProcessProfile* process = fab::findProcessProfile(fab::genericProcessProfiles(), "greyscale-lithography");
    ASSERT_NE(process, nullptr);
    auto a = assessFabrication(d, *process, fab::genericProcessProfiles(), true, &pool);
    ASSERT_TRUE(a) << a.message();
    // A laser shows no rainbow: only its own line.
    DiffractiveDesign laser = d;
    laser.colour.illuminant = "laser-532";
    laser.colour.viewAngle = -4.0 * kDegree;
    auto seen = colourAt(laser, laser.colour.lightAngle, laser.colour.viewAngle);
    ASSERT_TRUE(seen) << seen.message();
    if (seen.value().luminance > 0.0) {
        EXPECT_NEAR(seen.value().dominantWavelength, 532e-9, 3e-9);
    }
}

TEST(LumaDiffractive, AThinFilmsColourIsItsLayeredMediaReflectance)
{
    DiffractiveDesign d = defaultColourDesign();
    d.colour.kind = "thin-film";
    d.colour.coating = "water";
    d.colour.depth = 300e-9;
    ASSERT_TRUE(validateDiffractiveDesign(d)) << validateDiffractiveDesign(d).message();
    auto normal = colourAt(d, 0.0, 0.0);
    ASSERT_TRUE(normal) << normal.message();
    // The two-face closed form at normal incidence: r = r₁ (1 − e^{−2iδ}) / (1 − r₁² e^{−2iδ}).
    const optics::ColourResponse& r = normal.value();
    for (std::size_t k = 0; k < r.wavelengths.size(); k += 10) {
        const double lambda = r.wavelengths[k];
        const double n = optics::findReferenceOpticalMaterial("water")->model.index(lambda).real();
        const double r1 = (1.0 - n) / (1.0 + n);
        const std::complex<double> e = std::polar(1.0, -2.0 * 2.0 * kPi * n * d.colour.depth / lambda);
        const double expected = std::norm(r1 * (1.0 - e) / (1.0 - r1 * r1 * e));
        EXPECT_NEAR(r.response[k], expected, 1e-6) << lambda;
    }
    // The colour moves with the angle (towards shorter wavelengths as the path shortens).
    auto steep = colourAt(d, 0.0, 50.0 * kDegree);
    ASSERT_TRUE(steep);
    EXPECT_NE(steep.value().rgb, r.rgb);
    // A thin film is not a relief.
    EXPECT_FALSE(diffractiveRelief(d));
    d.colour.coating = "gold";
    EXPECT_FALSE(validateDiffractiveDesign(d));
}

TEST(LumaDiffractive, ASurfaceOfPatchesIsColouredPatchByPatch)
{
    const DiffractiveDesign d = defaultColourDesign();
    std::vector<ColourPatch> patches;
    for (double period : {0.9e-6, 1.1e-6, 1.3e-6, 1.6e-6})
        for (double orientation : {0.0, 0.5 * kPi})
            patches.push_back({period, orientation});
    std::vector<optics::ColourResponse> responses;
    auto view = colourSurfaceView(d, patches, 4, d.colour.lightAngle, 5.0 * kDegree, 0.0, "surface", "A surface", &responses);
    ASSERT_TRUE(view) << view.message();
    EXPECT_EQ(view.value().kind, "colour");
    EXPECT_EQ(view.value().nx, 4u * 12u);
    EXPECT_EQ(view.value().ny, 2u * 12u);
    ASSERT_EQ(responses.size(), patches.size());
    // A grating whose grooves run along the plane of the light sends its orders out of that plane:
    // the viewer in the plane sees nothing from it.
    for (std::size_t p = 0; p < patches.size(); ++p) {
        if (patches[p].orientation > 0.0) {
            EXPECT_LT(responses[p].luminance, 1e-9) << p;
        }
    }
    // In the plane, each period shows its own wavelength, λ = Λ |sin 5° − sin 30°|, within the
    // spread the lamp's 5° gives (the centroid leans towards the sun's brighter blue-green, and the
    // visible band cuts it at 380 and 780 nm: those periods are left out).
    for (std::size_t p = 0; p < patches.size(); ++p) {
        const double predicted = patches[p].period * std::abs(std::sin(5.0 * kDegree) - 0.5);
        if (patches[p].orientation == 0.0 && predicted > 430e-9 && predicted < 620e-9) {
            EXPECT_GT(responses[p].luminance, 0.0) << p;
            EXPECT_NEAR(responses[p].dominantWavelength, predicted, 25e-9) << p;
        }
    }
}

// The Hybrid Optical Assembly (RES-LUMA-029): a laser through a grating and a lens, by both couplings.
TEST(LumaDiffractive, AHybridAssemblyPutsEachOrderWhereTheGratingAndTheLensSay)
{
    const HybridAssembly a = defaultHybridAssembly();
    ASSERT_TRUE(validateHybrid(a));
    auto route = hybridRoute(a);
    ASSERT_TRUE(route) << route.message();
    EXPECT_EQ(route.value(), "wave");
    auto sim = simulateHybrid(a, false);
    ASSERT_TRUE(sim) << sim.message();
    const HybridSimulation& s = sim.value();
    // In the lens's back focal plane the first orders sit at f tan θ₁ (θ₁ from the grating equation),
    // and a π-deep binary grating leaves the centre dark.
    const double first = 0.1 * std::tan(std::asin(633e-9 / 40e-6));
    int found = 0;
    for (const HybridSpot& p : s.spots) {
        EXPECT_NEAR(p.predicted, p.order * first, 0.02 * first + 1e-9) << p.order;
        if (std::abs(p.order) == 1) {
            ASSERT_TRUE(std::isfinite(p.measured)) << p.order;
            EXPECT_NEAR(p.measured, p.predicted, 20e-6) << p.order;
            ++found;
        }
    }
    EXPECT_EQ(found, 2);
    double zero = 0.0, one = 0.0;
    for (const HybridSpot& p : s.spots) {
        if (p.order == 0) zero = p.power;
        if (p.order == 1) one = p.power;
    }
    EXPECT_LT(zero, 0.05 * one);
    // The ray route (real lenses) puts the spots at the same places within a screen cell or two.
    ASSERT_TRUE(s.values.contains("routesDiffer")) << s.toJson().dump(1).substr(0, 2000);
    EXPECT_LT(s.values.at("routesDiffer").get<double>(), 80e-6);
    // Each component states its model; the plate its fabrication requirements.
    ASSERT_EQ(s.components.size(), 2u);
    EXPECT_NEAR(s.components[0].at("fabrication").at("depth").get<double>(),
                0.5 * 633e-9 / (optics::findReferenceOpticalMaterial("pmma")->model.index(633e-9).real() - 1.0), 5e-9);
    EXPECT_FALSE(s.components[1].at("model").get<std::string>().empty());
    // JSON round trip.
    auto back = HybridAssembly::fromJson(a.toJson());
    ASSERT_TRUE(back);
    EXPECT_EQ(back.value().toJson(), a.toJson());
}

TEST(LumaDiffractive, AHybridAssemblyInWhiteLightSpreadsEachOrderIntoAColourSpectrum)
{
    HybridAssembly a = defaultHybridAssembly();
    a.light.kind = "white-led";
    a.light.diameter = 1e-3;
    a.components[0].period = 20e-6;
    a.screen.size = 12e-3;
    auto route = hybridRoute(a);
    ASSERT_TRUE(route) << route.message();
    EXPECT_EQ(route.value(), "rays");
    auto sim = simulateHybrid(a, false);
    ASSERT_TRUE(sim) << sim.message();
    const HybridSimulation& s = sim.value();
    // Blue lands nearer the axis than red, each where f tan θ says.
    double blue = 0.0, red = 0.0;
    for (const HybridSpot& p : s.spots) {
        if (p.order != 1 || !std::isfinite(p.measured)) continue;
        EXPECT_NEAR(p.measured, p.predicted, 0.03 * std::abs(p.predicted) + 2.0 * a.screen.size / a.screen.cells) << p.wavelength;
        if (std::abs(p.wavelength - 450e-9) < 1e-9) blue = p.measured;
        if (std::abs(p.wavelength - 650e-9) < 1e-9) red = p.measured;
    }
    EXPECT_GT(blue, 0.0);
    EXPECT_GT(red, blue * 1.3);
    bool colour = false;
    for (const DemoView& v : s.views) colour = colour || (v.id == "screen-colour" && v.rgb.size() == v.nx * v.ny);
    EXPECT_TRUE(colour);
    // Broadband light carries no phase for the coherent coupling; a lens before the plate breaks the ray coupling.
    a.model = "wave";
    EXPECT_FALSE(hybridRoute(a));
    a.model = "rays";
    a.components[1].distance = 0.02;
    auto refused = hybridRoute(a);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("given rays"), std::string::npos) << refused.message();
    // Two plates are refused with the reason.
    HybridAssembly two = defaultHybridAssembly();
    two.components.push_back(two.components[0]);
    two.components.back().distance = 0.08;
    EXPECT_FALSE(validateHybrid(two));
}
