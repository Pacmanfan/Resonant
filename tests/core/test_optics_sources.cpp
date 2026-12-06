// Light sources and spectra (REQ-CHAT-20261206-002, RES-COPT-006): each source's emission
// against its defined distribution, spectra sampled in proportion to their power, and the
// determinism of the samples.
#include "optics/OpticalSource.h"
#include "optics/OpticalSpectrum.h"
#include "optics/Sampling.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::optics;
using nlohmann::json;

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr std::uint64_t kCount = 40000;

OpticalSource source(json j)
{
    auto s = OpticalSource::fromJson(j);
    EXPECT_TRUE(s) << s.message();
    return s.take();
}

struct Moments {
    Vec3 meanOrigin = Vec3::Zero(), meanDirection = Vec3::Zero();
    double meanCos = 0, meanCos2 = 0, maxAngle = 0, varX = 0, varY = 0, power = 0;
};

Moments moments(const OpticalSource& s, const Vec3& axis)
{
    Moments m;
    for (std::uint64_t i = 0; i < kCount; ++i) {
        const Ray r = s.emit(i, kCount, 17);
        EXPECT_NEAR(r.direction.norm(), 1.0, 1e-12);
        m.meanOrigin += r.origin / double(kCount);
        m.meanDirection += r.direction / double(kCount);
        const double c = std::clamp(r.direction.dot(axis), -1.0, 1.0);
        m.meanCos += c / kCount;
        m.meanCos2 += c * c / kCount;
        m.maxAngle = std::max(m.maxAngle, std::acos(c));
        m.varX += std::pow(r.origin.x() - s.position.x(), 2) / kCount;
        m.varY += std::pow(r.origin.y() - s.position.y(), 2) / kCount;
        m.power += r.power;
    }
    return m;
}
}  // namespace

TEST(OpticsSources, ADirectionalBeamFillsItsApertureEvenly)
{
    const OpticalSource s = source({{"kind", "directional"}, {"power", 2.0}, {"aperture", {{"width", 0.1}, {"height", 0.04}}}});
    const Moments m = moments(s, Vec3::UnitZ());
    EXPECT_NEAR(m.power, 2.0, 1e-10);  // a sum of 40000 equal powers
    EXPECT_NEAR(m.meanCos, 1.0, 1e-10);
    EXPECT_NEAR(m.meanOrigin.norm(), 0.0, 1e-5);
    EXPECT_NEAR(m.varX, 0.1 * 0.1 / 12, 1e-6);  // uniform over the width
    EXPECT_NEAR(m.varY, 0.04 * 0.04 / 12, 1e-6);
}

TEST(OpticsSources, AGaussianBeamHasItsOneOverESquaredRadius)
{
    const double w = 0.01;
    const OpticalSource s = source({{"kind", "directional"}, {"profile", "gaussian"}, {"beamRadius", w}});
    const Moments m = moments(s, Vec3::UnitZ());
    // Intensity exp(-2 r^2 / w^2): each coordinate has standard deviation w / 2.
    EXPECT_NEAR(std::sqrt(m.varX), w / 2, 0.01 * w / 2);
    EXPECT_NEAR(std::sqrt(m.varY), w / 2, 0.01 * w / 2);
}

TEST(OpticsSources, SunlightComesFromTheSolarDisc)
{
    const OpticalSource s = source({{"kind", "sun"}, {"aperture", {{"width", 0.2}}}, {"direction", {0, 0, -1}}});
    const Moments m = moments(s, -Vec3::UnitZ());
    EXPECT_LE(m.maxAngle, 4.65e-3 + 1e-12);
    // Uniform over the disc's solid angle: the mean of 1 - cos is half its value at the rim.
    EXPECT_NEAR(1 - m.meanCos, 0.5 * (1 - std::cos(4.65e-3)), 0.01 * 0.5 * (1 - std::cos(4.65e-3)));
}

TEST(OpticsSources, PointSourcesSpotlightsAndLambertianEmitters)
{
    // Isotropic: <cos> = 0, <cos^2> = 1/3.
    const Moments iso = moments(source({{"kind", "point"}}), Vec3::UnitZ());
    EXPECT_NEAR(iso.meanCos, 0.0, 2e-3);
    EXPECT_NEAR(iso.meanCos2, 1.0 / 3, 2e-3);
    EXPECT_NEAR(iso.meanOrigin.norm(), 0.0, 1e-15);
    // A cone of half-angle a, uniform: <cos> = (1 + cos a) / 2.
    const Moments cone = moments(source({{"kind", "point"}, {"halfAngle", 0.6}}), Vec3::UnitZ());
    EXPECT_LE(cone.maxAngle, 0.6 + 1e-12);
    EXPECT_NEAR(cone.meanCos, 0.5 * (1 + std::cos(0.6)), 1e-3);
    // cos^m over the hemisphere: <cos> = (m + 1) / (m + 2).
    const Moments spot = moments(source({{"kind", "spotlight"}, {"exponent", 4.0}, {"halfAngle", kPi / 2}}), Vec3::UnitZ());
    EXPECT_NEAR(spot.meanCos, 5.0 / 6, 1e-3);
    const Moments lambert = moments(source({{"kind", "extended"}, {"aperture", {{"width", 0.05}}}}), Vec3::UnitZ());
    EXPECT_NEAR(lambert.meanCos, 2.0 / 3, 1e-3);
    EXPECT_NEAR(lambert.varX, 0.05 * 0.05 / 12, 1e-6);
    // An LED is a Lambertian disc with a phosphor-white spectrum by default.
    const OpticalSource led = source({{"kind", "led"}, {"emitterDiameter", 0.002}});
    const Moments m = moments(led, Vec3::UnitZ());
    EXPECT_NEAR(m.meanCos, 2.0 / 3, 1e-3);
    EXPECT_NEAR(m.varX, 0.001 * 0.001 / 4, 2e-9);  // a disc of radius r: r^2 / 4 per axis
    EXPECT_EQ(led.spectrum.kind(), "white-led");
}

TEST(OpticsSources, ALaserDivergesAsItsBeamQualitySays)
{
    const double w0 = 1e-3, m2 = 1.3, lambda = 632.8e-9;
    const OpticalSource s = source({{"kind", "laser"}, {"waist", w0}, {"m2", m2}, {"spectrum", lambda}});
    const Moments m = moments(s, Vec3::UnitZ());
    const double theta = m2 * lambda / (kPi * w0);  // far-field half-angle (1/e^2)
    double var = 0;
    for (std::uint64_t i = 0; i < kCount; ++i)
        var += std::pow(s.emit(i, kCount, 17).direction.x(), 2) / kCount;
    EXPECT_NEAR(std::sqrt(var), theta / 2, 0.02 * theta / 2);
    EXPECT_NEAR(std::sqrt(m.varX), w0 / 2, 0.01 * w0 / 2);
    EXPECT_NE(s.model().find("coherence not modelled"), std::string::npos);
}

TEST(OpticsSources, EmissionIsDeterministicAndDependsOnTheSeed)
{
    const OpticalSource s = source({{"kind", "point"}});
    for (std::uint64_t i : {0ull, 5ull, 999ull}) {
        const Ray a = s.emit(i, 1000, 42), b = s.emit(i, 1000, 42), c = s.emit(i, 1000, 43);
        EXPECT_EQ(a.direction, b.direction);
        EXPECT_NE(a.direction, c.direction);
    }
    EXPECT_EQ(hashUniform(1, 2, 3), hashUniform(1, 2, 3));
    EXPECT_NE(haltonUniform(1, 2, 0), haltonUniform(2, 2, 0));
    // The radical inverse in base 2: 1 -> 0.5, 2 -> 0.25, 3 -> 0.75.
    EXPECT_DOUBLE_EQ(radicalInverse(1, 2), 0.5);
    EXPECT_DOUBLE_EQ(radicalInverse(2, 2), 0.25);
    EXPECT_DOUBLE_EQ(radicalInverse(3, 2), 0.75);
}

TEST(OpticsSources, SpectraAreSampledInProportionToTheirPower)
{
    const Spectrum two = Spectrum::lines({{500e-9, 1.0}, {600e-9, 3.0}});
    int red = 0;
    for (int i = 0; i < 4000; ++i)
        red += two.sample((i + 0.5) / 4000) == 600e-9;
    EXPECT_EQ(red, 3000);
    EXPECT_NEAR(two.meanWavelength(), 575e-9, 1e-15);

    const Spectrum g = Spectrum::gaussian(550e-9, 40e-9);
    double mean = 0, var = 0;
    for (int i = 0; i < 4000; ++i) {
        const double l = g.sample((i + 0.5) / 4000);
        mean += l / 4000;
        var += (l - 550e-9) * (l - 550e-9) / 4000;
    }
    EXPECT_NEAR(mean, 550e-9, 0.2e-9);
    EXPECT_NEAR(std::sqrt(var), 40e-9 / (2 * std::sqrt(2 * std::log(2.0))), 0.5e-9);

    // The sun's spectrum (a 5778 K black body) is brighter in the green than at the ends.
    const Spectrum sun = Spectrum::blackbody(5778);
    int green = 0, violet = 0;
    for (int i = 0; i < 4000; ++i) {
        const double l = sun.sample((i + 0.5) / 4000);
        green += l > 500e-9 && l < 520e-9;
        violet += l > 380e-9 && l < 400e-9;
    }
    EXPECT_GT(green, violet);

    const Spectrum led = Spectrum::whiteLed();
    int blue = 0;
    for (int i = 0; i < 4000; ++i) {
        const double l = led.sample((i + 0.5) / 4000);
        blue += l > 430e-9 && l < 470e-9;
    }
    EXPECT_NEAR(blue / 4000.0, 0.28, 0.04);  // the blue pump's share of the power

    for (const json& j : {json(532e-9), json{{"kind", "rgb"}}, json{{"kind", "blackbody"}, {"temperature", 3000}},
                          json{{"kind", "table"}, {"samples", {{400e-9, 1.0}, {500e-9, 2.0}, {600e-9, 1.0}}}}}) {
        auto s = Spectrum::fromJson(j);
        ASSERT_TRUE(s) << j.dump() << ": " << s.message();
        auto again = Spectrum::fromJson(s.value().toJson());
        ASSERT_TRUE(again);
        EXPECT_EQ(again.value().toJson(), s.value().toJson());
    }
    EXPECT_FALSE(Spectrum::fromJson({{"kind", "rainbow"}}));
    EXPECT_FALSE(Spectrum::fromJson(-1.0));
}

TEST(OpticsSources, SourcesRoundTripThroughJsonAndInvalidOnesAreRefused)
{
    for (const json& j : {json{{"kind", "directional"}, {"profile", "gaussian"}, {"beamRadius", 0.003}},
                          json{{"kind", "sun"}, {"aperture", {{"shape", "disc"}, {"width", 0.5}}}},
                          json{{"kind", "spotlight"}, {"halfAngle", 0.3}, {"exponent", 8}},
                          json{{"kind", "led"}, {"emitterDiameter", 0.001}, {"power", 0.2}},
                          json{{"kind", "laser"}, {"waist", 5e-4}, {"m2", 1.1}, {"spectrum", 650e-9}}}) {
        const OpticalSource s = source(j);
        const OpticalSource again = source(s.toJson());
        EXPECT_EQ(again.toJson(), s.toJson());
        EXPECT_FALSE(s.model().empty());
    }
    EXPECT_FALSE(OpticalSource::fromJson({{"kind", "torch"}}));
    EXPECT_FALSE(OpticalSource::fromJson({{"kind", "point"}, {"power", -1.0}}));
    EXPECT_FALSE(OpticalSource::fromJson({{"kind", "directional"}, {"direction", {0, 0, 0}}}));
    EXPECT_FALSE(OpticalSource::fromJson({{"kind", "directional"}, {"profile", "gaussian"}}));  // no radius
    EXPECT_FALSE(OpticalSource::fromJson({{"kind", "laser"}, {"m2", 0.5}}));
}
