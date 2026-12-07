// The hybrid coordinator (REQ-CHAT-20261206-026, RES-WOPT-012, prompt §9.1): a grating met by rays
// sends each order where the grating equation says with its scalar efficiency, the energy closes,
// the engine's tracer carries the orders to a screen; a coherent beam carried by the ABCD law meets
// an element and is propagated as a field, its rays read off the field's local spatial frequency;
// light the coupling cannot take is refused with the reason.
#include "optics/GratingOptics.h"
#include "optics/HybridOptics.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant::optics;
using resonant::Result;
using resonant::Status;
using resonant::Vec3;

namespace {

constexpr double kPi = 3.141592653589793238462643383280;

OpticalSource beam(double power = 1.0) {
    OpticalSource s;
    s.kind = SourceKind::Directional;
    s.power = power;
    s.spectrum = Spectrum::monochromatic(633e-9);
    s.position = Vec3(0, 0, 0);
    s.direction = Vec3(0, 0, 1);
    s.apertureShape = "disc";
    s.apertureWidth = s.apertureHeight = 2e-3;
    return s;
}

DiffractiveFace face(GratingMode mode = GratingMode::Transmission) {
    DiffractiveFace f;
    f.position = Vec3(0, 0, 0.1);
    f.normal = Vec3(0, 0, 1);
    f.axis = Vec3(1, 0, 0);
    f.grating.period = 10e-6;
    f.grating.profile = GratingProfile::BinaryPhase;
    f.grating.dutyCycle = 0.5;
    f.grating.mode = mode;
    f.material = mode == GratingMode::Transmission ? "pmma" : "aluminium";
    // π deep at 633 nm.
    f.grating.depth = depthForPhase(kPi, 633e-9, mode, 1.4893, 1.0);
    f.maxOrder = 7;
    return f;
}

}  // namespace

TEST(HybridOptics, AGratingMetByRaysSendsEachOrderWhereTheGratingEquationSays) {
    auto c = diffractCollimatedSource(beam(), face());
    ASSERT_TRUE(c) << c.message();
    const RayCoupling& r = c.value();
    // Energy: diffracted + evanescent + absorbed = incident.
    EXPECT_NEAR(r.ledger.diffracted + r.ledger.evanescent + r.ledger.absorbed, r.ledger.incident, 1e-9);
    EXPECT_EQ(r.ledger.absorbed, 0.0);
    bool plus = false, minus = false;
    for (const DiffractedBeam& b : r.beams) {
        // sin θ_m = m λ / Λ, transmitted forward.
        EXPECT_NEAR(b.direction.x(), b.order * 633e-9 / 10e-6, 1e-9);
        EXPECT_GT(b.direction.z(), 0.0);
        EXPECT_NEAR(b.direction.norm(), 1.0, 1e-12);
        if (std::abs(b.order) == 1) {
            // A π-deep binary grating: 4/π² in each first order, none in the zeroth.
            EXPECT_NEAR(b.power, 4.0 / (kPi * kPi), 2e-3);
            (b.order > 0 ? plus : minus) = true;
        }
        if (b.order == 0) EXPECT_LT(b.power, 1e-4) << "a π-deep binary grating leaves almost nothing undiffracted";
        EXPECT_NEAR(b.anamorphic, std::sqrt(1.0 - b.direction.x() * b.direction.x()), 1e-9);
    }
    EXPECT_TRUE(plus && minus);
    ASSERT_EQ(r.sources.size(), r.beams.size());
    for (const OpticalSource& s : r.sources) {
        EXPECT_TRUE(s.validate()) << s.validate().message();
        EXPECT_NEAR(s.position.z(), 0.1, 1e-12);
    }
    EXPECT_GE(r.statements.size(), 3u);
}

TEST(HybridOptics, AReflectiveFaceSendsTheOrdersBackAndItsCoatingAbsorbs) {
    auto c = diffractCollimatedSource(beam(), face(GratingMode::Reflection));
    ASSERT_TRUE(c) << c.message();
    const RayCoupling& r = c.value();
    EXPECT_GT(r.ledger.absorbed, 0.03);
    EXPECT_LT(r.ledger.absorbed, 0.15);
    EXPECT_NEAR(r.ledger.diffracted + r.ledger.evanescent + r.ledger.absorbed, r.ledger.incident, 1e-9);
    for (const DiffractedBeam& b : r.beams) EXPECT_LT(b.direction.z(), 0.0);
}

TEST(HybridOptics, TheEnginesTracerCarriesTheOrdersToAScreen) {
    auto c = diffractCollimatedSource(beam(), face());
    ASSERT_TRUE(c) << c.message();
    OpticalScene downstream;
    downstream.ambient = "air";
    OpticalTarget screen;
    screen.surface = OpticalSurface::plane(Vec3(0, 0, 0.6), Vec3(0, 0, -1), Vec3(0, 1, 0), 0.3, 0.3);
    screen.nx = screen.ny = 128;
    downstream.targets = {screen};
    downstream.settings.rays = 200000;
    auto traced = traceBeyondFace(downstream, c.value());
    ASSERT_TRUE(traced) << traced.message();
    const IrradianceMap* map = traced.value().map("screen");
    ASSERT_NE(map, nullptr);
    // The orders that reach the 0.3 m screen 0.5 m away: |tan θ| < 0.3, |m| ≤ 4.
    double expected = 0.0;
    for (const DiffractedBeam& b : c.value().beams)
        if (std::abs(b.direction.x() / b.direction.z()) * 0.5 < 0.15) expected += b.power;
    EXPECT_NEAR(map->total(), expected, 0.01 * expected);
    // The brightest spot away from the axis lies where the first order goes: 0.5 tan θ₁.
    const double first = 0.5 * std::tan(std::asin(633e-9 / 10e-6));
    double best = 0.0, at = 0.0;
    for (int j = 0; j < map->ny; ++j)
        for (int i = 0; i < map->nx; ++i) {
            const double x = (i + 0.5) * map->width / map->nx - 0.5 * map->width;
            const double y = (j + 0.5) * map->height / map->ny - 0.5 * map->height;
            const double r = std::hypot(x, y);
            if (r > 0.01 && map->power[map->index(i, j)] > best) {
                best = map->power[map->index(i, j)];
                at = r;
            }
        }
    EXPECT_NEAR(at, first, 0.3 / 128.0 * 1.5);
}

TEST(HybridOptics, LightTheCouplingCannotTakeIsRefused) {
    OpticalSource point = beam();
    point.kind = SourceKind::Point;
    auto c = diffractCollimatedSource(point, face());
    ASSERT_FALSE(c);
    EXPECT_NE(c.message().find("start from given rays"), std::string::npos) << c.message();
    OpticalSource away = beam();
    away.direction = Vec3(0, 0, -1);
    EXPECT_FALSE(diffractCollimatedSource(away, face()));
    DiffractiveFace badMaterial = face();
    badMaterial.material = "unobtainium";
    EXPECT_FALSE(diffractCollimatedSource(beam(), badMaterial));
}

TEST(HybridOptics, TheGaussianQFollowsTheLensLaw) {
    // A waist at the lens's front focal plane is imaged to its back focal plane with z_R' = f²/z_R.
    const double w0 = 0.5e-3, lambda = 633e-9, f = 0.2;
    const double zr = kPi * w0 * w0 / lambda;
    const std::complex<double> q = gaussianQ(w0, lambda, {{"space", f, 0.0}, {"lens", 0.0, f}, {"space", f, 0.0}});
    EXPECT_NEAR(q.real(), 0.0, 1e-9);
    EXPECT_NEAR(q.imag(), f * f / zr, 1e-9);
}

TEST(HybridOptics, ACoherentBeamMeetsAnElementAndLeavesAsAFieldAndAsRays) {
    CoherentBeamInput in;
    in.waist = 0.4e-3;
    in.before = {{"space", 0.05, 0.0}};
    // A blazed grating of 40 µm sends the light into its first order: λ/Λ = 0.0158.
    in.element.primitive = "linear-grating";
    in.element.profile = "blazed";
    in.element.phaseDepth = 2.0 * kPi;
    in.element.period = 40e-6;
    in.element.designWavelength = 633e-9;
    in.samples = 512;
    in.pitch = 4e-6;
    in.observation = 0.02;
    in.rays = true;
    auto c = coherentBeamThroughElement(in);
    ASSERT_TRUE(c) << c.message();
    const CoherentCoupling& r = c.value();
    // The Gaussian at the element: w(z) = w₀ √(1 + (z/z_R)²).
    const double zr = kPi * in.waist * in.waist / 633e-9;
    EXPECT_NEAR(r.waistAtElement, in.waist * std::sqrt(1.0 + std::pow(0.05 / zr, 2.0)), 1e-9);
    EXPECT_NEAR(r.incidentPower, 1e-3, 1e-5);
    // A phase element passes the light but for the samples its 2π steps cross (each sample the mean
    // of the transmission over its area: one in ten here); the propagation keeps what it passes.
    EXPECT_GT(r.transmittedPower, 0.95 * r.incidentPower);
    EXPECT_LE(r.transmittedPower, r.incidentPower * (1.0 + 1e-9));
    EXPECT_NEAR(r.observedPower, r.transmittedPower, 0.01 * r.transmittedPower);
    // The rays leave in the first order's direction (a ten-sample blaze: sinc²(1/10) ≈ 97 % in it).
    ASSERT_FALSE(r.rays.empty());
    const double first = 633e-9 / 40e-6;
    double w = 0.0, inFirst = 0.0;
    for (const FieldRay& ray : r.rays) {
        w += ray.power;
        if (std::abs(ray.direction.x() - first) < 0.2 * first) inFirst += ray.power;
    }
    EXPECT_GT(inFirst / w, 0.85);
    EXPECT_GE(r.statements.size(), 3u);
    in.waist = 1e-6;
    EXPECT_FALSE(coherentBeamThroughElement(in));
}

TEST(HybridOptics, ALensAfterTheElementFocusesEachOrderWhereItsAngleSays) {
    // A binary grating of 40 µm splits the beam; a thin lens of 100 mm right behind it brings each
    // order to its own spot in the back focal plane, at f tan θ_m (θ_m from the grating equation).
    CoherentBeamInput in;
    in.waist = 0.3e-3;
    in.element.primitive = "linear-grating";
    in.element.profile = "binary";
    in.element.phaseDepth = kPi;
    in.element.period = 40e-6;
    in.element.designWavelength = 633e-9;
    in.samples = 1024;
    in.pitch = 5e-6;
    in.after = {{"space", 0.01, 0.0, 0.0}, {"lens", 0.0, 0.1, 4e-3}, {"space", 0.1, 0.0, 0.0}};
    in.observation = 0.0;
    auto c = coherentBeamThroughElement(in);
    ASSERT_TRUE(c) << c.message();
    const WaveField& f = c.value().observed;
    ASSERT_EQ(c.value().methods.size(), 2u);
    // The brightest sample right of the axis is the first order's focus.
    const double expected = 0.1 * std::tan(std::asin(633e-9 / 40e-6));
    double best = 0.0, at = 0.0;
    const std::size_t j = f.ny / 2;
    for (std::size_t i = 0; i < f.nx; ++i)
        if (f.x(i) > 0.3 * expected && std::norm(f.at(i, j)) > best) {
            best = std::norm(f.at(i, j));
            at = f.x(i);
        }
    EXPECT_NEAR(at, expected, 2.0 * f.dx + 0.01 * expected);
    // A π-deep binary grating leaves no light on the axis.
    EXPECT_LT(std::norm(f.at(f.nx / 2, j)), 0.05 * best);
    // A lens too strong for the grid is refused.
    in.after = {{"lens", 0.0, 1e-4, 0.0}};
    in.observation = 0.01;
    EXPECT_FALSE(coherentBeamThroughElement(in));
}
