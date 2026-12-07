// Colour from structure (REQ-CHAT-20261206-026, RES-WOPT-013, prompt Demo I): the colour a grating
// shows follows the grating equation and the illuminant's spectrum, is computed from the
// wavelength response (a flat mirror shows the light's own colour, a laser only its line), changes
// with the angles where a pigment's does not, and works in transmission too.
#include "optics/OpticalMaterialData.h"
#include "optics/StructuralColour.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant::optics;

namespace {

constexpr double kPi = 3.141592653589793238462643383280;
double deg(double d) { return d * kPi / 180.0; }

ColourGeometry lightFromLeft(double view) {
    ColourGeometry g;
    g.lightPolar = deg(30.0);
    g.lightAzimuth = kPi;  // the light on the −x side
    g.viewPolar = deg(std::abs(view));
    g.viewAzimuth = view < 0.0 ? kPi : 0.0;
    return g;
}

}  // namespace

TEST(StructuralColour, TheColourFollowsTheGratingEquation) {
    ColourGrating g;  // aluminium, 1.2 µm, sinusoidal, 120 nm deep
    const Spectrum sun = Spectrum::blackbody(5778.0, 380e-9, 780e-9);
    for (double view : {0.0, 3.0, 6.0}) {
        auto r = structuralColour(g, lightFromLeft(view), sun);
        ASSERT_TRUE(r) << r.message();
        // λ = Λ (sin θ_V + sin θ_L) / |m| for the first order towards the viewer.
        const double expected = 1.2e-6 * std::abs(std::sin(deg(view)) - 0.5);
        EXPECT_NEAR(r.value().predictedWavelength, expected, 1e-12);
        EXPECT_NEAR(r.value().dominantWavelength, expected, 20e-9) << "view " << view;
        ASSERT_FALSE(r.value().orders.empty());
        EXPECT_EQ(r.value().orders.front(), -1);
        EXPECT_GT(r.value().luminance, r.value().whiteLuminance) << "a diffracted image of the lamp outshines white paper";
    }
    // 600 nm at the normal is orange; 495 nm at 5° cyan-green: red then blue dominates.
    const ColourResponse orange = structuralColour(g, lightFromLeft(0.0), sun).take();
    const ColourResponse cyan = structuralColour(g, lightFromLeft(5.0), sun).take();
    EXPECT_GT(orange.rgb[0], orange.rgb[2]);
    EXPECT_GT(cyan.rgb[2], cyan.rgb[0]);
}

TEST(StructuralColour, TheResponseComesFromTheSpectrumAndTheSurface) {
    // No relief: a flat aluminium mirror shows the lamp's own colour, at its Fresnel reflectance,
    // in the specular direction only.
    ColourGrating flat;
    flat.depth = 0.0;
    const Spectrum sun = Spectrum::blackbody(5778.0, 380e-9, 780e-9);
    ColourGeometry mirror = lightFromLeft(30.0);
    const ColourResponse m = structuralColour(flat, mirror, sun).take();
    const double r550 = fresnelReflectance(findReferenceOpticalMaterial("aluminium")->model.index(550e-9), deg(30.0));
    EXPECT_NEAR(m.luminance, r550, 0.03);
    EXPECT_NEAR(m.rgb[0] / m.rgb[1], 1.0, 0.08);
    EXPECT_NEAR(m.rgb[2] / m.rgb[1], 1.0, 0.08);
    EXPECT_EQ(structuralColour(flat, lightFromLeft(10.0), sun).value().luminance, 0.0);
    // A laser line: the response exists only at its wavelength.
    ColourGrating g;
    const ColourResponse laser = structuralColour(g, lightFromLeft(-2.0), Spectrum::monochromatic(532e-9)).take();
    for (std::size_t k = 0; k < laser.wavelengths.size(); ++k) {
        if (std::abs(laser.wavelengths[k] - 532e-9) > 3e-9) {
            EXPECT_EQ(laser.illuminant[k], 0.0);
        }
    }
    // At −2° the first order needs λ = 1.2 µm (0.5 − 0.035) = 558 nm: 532 nm reaches it only
    // within the lamp's 5° and the eye's 1°.
    EXPECT_GT(laser.luminance, 0.0);
    EXPECT_GT(laser.rgb[1], laser.rgb[0]);
    EXPECT_GT(laser.rgb[1], laser.rgb[2]);
    // Fresnel: glass 4 %, aluminium about 90 %.
    EXPECT_NEAR(fresnelReflectance({1.5, 0.0}, 0.0), 0.04, 1e-12);
    EXPECT_GT(r550, 0.85);
}

TEST(StructuralColour, StructureChangesWithTheAngleAndPigmentDoesNot) {
    ColourGrating g;
    const Spectrum lamp = Spectrum::blackbody(3000.0, 380e-9, 780e-9);
    const Xyz white = illuminantWhite(lamp);
    std::vector<Xyz> structure, pigment;
    // A red pigment: reflectance rising past 600 nm.
    const auto red = [](double l) { return 0.05 + 0.85 / (1.0 + std::exp(-(l - 600e-9) / 15e-9)); };
    for (double view = -1.0; view <= 7.0; view += 2.0) {
        structure.push_back(structuralColour(g, lightFromLeft(view), lamp).value().xyz);
        pigment.push_back(pigmentColour(red, lightFromLeft(view), lamp).xyz);
    }
    EXPECT_GT(structuralColourAngleShift(structure, white), 1.0);
    EXPECT_LT(structuralColourAngleShift(pigment, white), 1e-9);
    // A pigment is as bright as paper times its reflectance: far dimmer than a grating's glint.
    EXPECT_LT(pigmentColour(red, lightFromLeft(0.0), lamp).luminance, lightFromLeft(0.0).sourceRadius * lightFromLeft(0.0).sourceRadius);
}

TEST(StructuralColour, TransmissionGratingsColourTheLightSeenThroughThem) {
    ColourGrating g;
    g.mode = GratingMode::Transmission;
    g.material = "pmma";
    g.depth = 600e-9;
    ColourGeometry geo;
    geo.lightPolar = 0.0;  // a small lamp (1°) straight behind the sheet
    geo.sourceRadius = deg(1.0);
    const Spectrum sun = Spectrum::blackbody(5778.0, 380e-9, 780e-9);
    for (double view : {22.0, 26.0, 30.0}) {
        geo.viewPolar = deg(view);
        auto r = structuralColour(g, geo, sun);
        ASSERT_TRUE(r) << r.message();
        EXPECT_NEAR(r.value().dominantWavelength, 1.2e-6 * std::sin(deg(view)), 25e-9) << view;
    }
    // Straight through: the undiffracted light, warmed (blue is diffracted out more).
    geo.viewPolar = 0.0;
    const ColourResponse through = structuralColour(g, geo, sun).take();
    EXPECT_GT(through.rgb[0], through.rgb[2]);
}

TEST(StructuralColour, BadInputsAreRefused) {
    ColourGrating g;
    const Spectrum sun = Spectrum::blackbody(5778.0);
    ColourGeometry geo;
    g.period = 0.0;
    EXPECT_FALSE(structuralColour(g, geo, sun));
    g = ColourGrating();
    g.material = "unobtainium";
    EXPECT_FALSE(structuralColour(g, geo, sun));
    g = ColourGrating();
    geo.viewPolar = deg(89.5);
    EXPECT_FALSE(structuralColour(g, geo, sun));
    geo = ColourGeometry();
    geo.sourceRadius = 0.0;
    EXPECT_FALSE(structuralColour(g, geo, sun));
}
