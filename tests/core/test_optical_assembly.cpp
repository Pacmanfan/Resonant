// The optical assembly: components compiled into the engine's scene and traced
// (REQ-CHAT-20261206-014, ADR-000337 decision 5).
#include "optics/Interface.h"
#include "optics/OpticalAssembly.h"
#include "optics/OpticalMedium.h"
#include "optics/Tracer.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::optics;

namespace {

AssemblyComponent plate(const std::string& id, const std::string& material, double thickness)
{
    AssemblyComponent c;
    c.id = id;
    c.kind = "plate";
    c.material = material;
    c.axis = Vec3(0, 0, -1);
    c.width = c.height = 0.05;
    c.thickness = thickness;
    c.front.field = c.back.field = HeightField::flat(2, 2, c.width, c.height);
    return c;
}

OpticalScene sceneWith(const OpticalAssembly& assembly, const OpticalTarget& screen)
{
    OpticalScene s;
    assembly.addTo(s);
    OpticalSource src;
    src.kind = SourceKind::Directional;
    src.position = Vec3(0, 0, -0.02);
    src.direction = Vec3(0, 0, 1);
    src.apertureWidth = src.apertureHeight = 0.03;
    src.power = 2.0;
    src.spectrum = Spectrum::monochromatic(550e-9);
    s.sources.push_back(src);
    s.targets.push_back(screen);
    s.settings.rays = 4000;
    s.settings.threads = 2;
    return s;
}

OpticalTarget screenAt(const Vec3& center, const Vec3& normal, const Vec3& up)
{
    OpticalTarget t;
    t.id = "screen";
    t.surface = OpticalSurface::plane(center, normal, up, 0.2, 0.2);
    t.nx = t.ny = 32;
    return t;
}

}  // namespace

TEST(OpticalAssembly, ComponentsRoundTripThroughJson)
{
    OpticalAssembly a;
    a.id = "a1";
    a.name = "Test assembly";
    AssemblyComponent p = plate("plate", "pmma", 0.006);
    p.back.shape = "height-field";
    p.back.field = HeightField::flat(3, 3, p.width, p.height);
    p.back.field.z = {0, 1e-4, 0, 2e-4, 3e-4, 2e-4, 0, 1e-4, 0};
    a.components.push_back(p);
    AssemblyComponent lens;
    lens.id = "lens";
    lens.kind = "lens";
    lens.material = "n-bk7";
    lens.position = Vec3(0, 0, 0.1);
    lens.diameter = 0.025;
    lens.thickness = 0.006;
    lens.frontRadius = 0.05;
    lens.backRadius = 0.05;
    a.components.push_back(lens);
    AssemblyComponent mirror;
    mirror.id = "mirror";
    mirror.kind = "mirror";
    mirror.material = "aluminium";
    mirror.position = Vec3(0, 0, 0.2);
    mirror.axis = Vec3(0, 1, -1);
    mirror.up = Vec3(0, 1, 1);
    a.components.push_back(mirror);
    AssemblyComponent stop;
    stop.id = "stop";
    stop.kind = "absorber";
    stop.material.clear();
    stop.position = Vec3(0, 0.3, 0.2);
    a.components.push_back(stop);
    ASSERT_TRUE(a.validate()) << a.validate().message();

    auto back = OpticalAssembly::fromJson(nlohmann::json::parse(a.toJson().dump()));
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().toJson(), a.toJson());
    ASSERT_EQ(back.value().components.size(), 4u);
    EXPECT_FALSE(back.value().components[0].back.isFlat());
    EXPECT_EQ(back.value().components[0].back.field.z, p.back.field.z);
    EXPECT_DOUBLE_EQ(back.value().components[1].frontRadius, 0.05);
    EXPECT_EQ(back.value().find("mirror")->material, "aluminium");
    EXPECT_EQ(back.value().find("nothing"), nullptr);
}

TEST(OpticalAssembly, InvalidComponentsAreRefusedWithTheirReason)
{
    auto refused = [](nlohmann::json component) {
        return OpticalAssembly::fromJson({{"components", nlohmann::json::array({component})}});
    };
    EXPECT_NE(refused({{"id", "x"}, {"kind", "prism"}}).message().find("plate, a lens, a mirror or an absorber"), std::string::npos);
    EXPECT_NE(refused({{"id", "x"}, {"width", -1}}).message().find("positive width"), std::string::npos);
    EXPECT_NE(refused({{"id", "x"}, {"thickness", 0}}).message().find("positive thickness"), std::string::npos);
    EXPECT_NE(refused({{"id", "x"}, {"axis", {0, 1, 0}}, {"up", {0, 2, 0}}}).message().find("parallel"), std::string::npos);
    EXPECT_NE(refused({{"id", "x"}, {"position", {0, 1}}}).message().find("[x, y, z]"), std::string::npos);
    EXPECT_NE(refused({{"id", "x"}, {"back", {{"shape", "height-field"}, {"nx", 2}, {"ny", 2}, {"heights", {0, 0, 0}}}}}).message().find("nx * ny"),
              std::string::npos);
    EXPECT_NE(refused({{"id", "x"}, {"thickness", 0.002}, {"back", {{"shape", "height-field"}, {"nx", 2}, {"ny", 2}, {"heights", {-0.003, 0, 0, 0}}}}})
                  .message()
                  .find("faces cross"),
              std::string::npos);
    EXPECT_NE(refused({{"id", "x"}, {"front", {{"shape", "sphere"}}}}).message().find("flat or a height-field"), std::string::npos);
    auto twice = OpticalAssembly::fromJson({{"components", {{{"id", "a"}}, {{"id", "a"}}}}});
    EXPECT_FALSE(twice);
    EXPECT_NE(twice.message().find("two components are named 'a'"), std::string::npos);
}

TEST(OpticalAssembly, ComponentsCompileIntoTheEnginesBoundaries)
{
    OpticalAssembly a;
    a.components.push_back(plate("plate", "pmma", 0.006));
    AssemblyComponent mirror;
    mirror.id = "mirror";
    mirror.kind = "mirror";
    mirror.material = "aluminium";
    mirror.position = Vec3(0, 0.5, 0.2);
    a.components.push_back(mirror);
    OpticalScene s = sceneWith(a, screenAt(Vec3(0, 0, 0.5), Vec3(0, 0, -1), Vec3(0, 1, 0)));
    auto compiled = compile(s);
    ASSERT_TRUE(compiled) << compiled.message();
    int plateBoundaries = 0, mirrors = 0;
    for (const OpticalBoundary& b : compiled.value().boundaries) {
        if (b.element == "plate")
            ++plateBoundaries;
        if (b.element == "mirror" && b.kind == "mirror")
            ++mirrors;
    }
    EXPECT_EQ(plateBoundaries, 6);  // two faces and four edges
    EXPECT_EQ(mirrors, 1);
    const OpticalBoundary* front = compiled.value().boundary("plate.front");
    ASSERT_NE(front, nullptr);
    EXPECT_NEAR(front->surface.center().z(), -0.003, 1e-12);  // the front face looks along the axis, towards the light
    EXPECT_NEAR(front->surface.normal().z(), -1.0, 1e-12);
}

TEST(OpticalAssembly, AFlatPlateTransmitsWhatFresnelPredicts)
{
    // Normal incidence through a lossless-or-not plate: each face reflects R, and the
    // incoherent sum of the multiple reflections transmits (1-R)^2 T / (1 - R^2 T^2), with T the
    // internal transmission exp(-alpha t). The tracer splits every ray at every face, so the
    // result does not depend on the ray count.
    for (const char* material : {"pmma", "n-bk7"}) {
        OpticalAssembly a;
        a.components.push_back(plate("plate", material, 0.008));
        OpticalScene s = sceneWith(a, screenAt(Vec3(0, 0, 0.3), Vec3(0, 0, -1), Vec3(0, 1, 0)));
        auto compiled = compile(s);
        ASSERT_TRUE(compiled) << compiled.message();
        const TraceResult r = trace(compiled.value());
        auto medium = OpticalMedium::fromReference(material);
        ASSERT_TRUE(medium);
        auto air = OpticalMedium::fromReference("air");  // the scene's ambient medium
        ASSERT_TRUE(air);
        const double n0 = air.value().index(550e-9).real(), n = medium.value().index(550e-9).real();
        const double R = fresnel(1.0, n0, medium.value().index(550e-9)).reflectance;
        EXPECT_NEAR(R, std::pow((n - n0) / (n + n0), 2), 1e-6);
        const double T = std::exp(-medium.value().absorptionCoefficient(550e-9) * 0.008);
        const double expected = (1 - R) * (1 - R) * T / (1 - R * R * T * T);
        const double onScreen = r.ledger.totalOnTarget() / r.ledger.incident;
        EXPECT_NEAR(onScreen, expected, 2e-5) << material << ": n = " << n << ", R = " << R;
        // The reflected sum, up to the branch the tracer stops following: the third internal
        // reflection, (1-R) R^3 of the power (below its 1e-4 threshold), counted as truncated.
        const double reflected = R + (1 - R) * (1 - R) * R * T * T / (1 - R * R * T * T);
        EXPECT_LT(r.ledger.truncated / r.ledger.incident, 1e-4) << material;
        EXPECT_NEAR(r.ledger.truncated / r.ledger.incident, (1 - R) * R * R * R * T * T * T, 1e-5) << material;
        EXPECT_NEAR((r.ledger.escapedBackward + r.ledger.truncated) / r.ledger.incident, reflected, 2e-5) << material;
        EXPECT_LT(std::abs(r.ledger.closure()), 1e-9 * r.ledger.incident);
        EXPECT_NEAR(r.ledger.incident, 2.0, 1e-9);
    }
}

TEST(OpticalAssembly, ATiltedMirrorSendsTheReflectedPowerToTheSideScreen)
{
    OpticalAssembly a;
    AssemblyComponent mirror;
    mirror.id = "mirror";
    mirror.kind = "mirror";
    mirror.material = "aluminium";
    mirror.axis = Vec3(0, 1, -1);
    mirror.up = Vec3(0, 1, 1);
    mirror.width = 0.05;
    mirror.height = 0.05 * std::sqrt(2.0);
    a.components.push_back(mirror);
    OpticalScene s = sceneWith(a, screenAt(Vec3(0, 0.4, 0), Vec3(0, -1, 0), Vec3(0, 0, 1)));
    s.sources.front().position = Vec3(0, 0, -0.05);
    auto compiled = compile(s);
    ASSERT_TRUE(compiled) << compiled.message();
    const TraceResult r = trace(compiled.value());
    auto al = OpticalMedium::fromReference("aluminium");
    ASSERT_TRUE(al);
    auto air = OpticalMedium::fromReference("air");  // the scene's ambient medium
    ASSERT_TRUE(air);
    const double R = fresnel(std::cos(0.25 * 3.14159265358979323846), air.value().index(550e-9).real(), al.value().index(550e-9)).reflectance;
    EXPECT_GT(R, 0.85);
    EXPECT_NEAR(r.ledger.totalOnTarget() / r.ledger.incident, R, 1e-6);
    EXPECT_LT(std::abs(r.ledger.closure()), 1e-9 * r.ledger.incident);
    // The reflected light lands around the screen's centre (the beam is 30 mm square).
    const IrradianceMap* map = r.map("screen");
    ASSERT_NE(map, nullptr);
    double weighted = 0, power = 0;
    for (int j = 0; j < map->ny; ++j)
        for (int i = 0; i < map->nx; ++i) {
            const double w = map->power[map->index(i, j)];
            weighted += w * ((i + 0.5) / map->nx - 0.5) * map->width;
            power += w;
        }
    EXPECT_NEAR(weighted / power, 0.0, 0.004);
}
