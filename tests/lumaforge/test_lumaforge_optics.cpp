// LumaForge's optical model (REQ-CHAT-20261206-014): the light presets as the engine's sources,
// the project's scene, and forward simulations through the shared engine kept in the project.
#include "LumaForgeService.h"
#include "LumaPackage.h"
#include "LumaProject.h"
#include "LumaScene.h"
#include "SimulationRecord.h"
#include "SourcePresets.h"

#include "optics/Interface.h"
#include "optics/OpticalMedium.h"
#include "optics/Tracer.h"

#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <random>

namespace fs = std::filesystem;
using nlohmann::json;
using namespace lumaforge;
namespace optics = resonant::optics;

namespace {

constexpr double kPi = 3.14159265358979323846;

struct TempDir {
    fs::path path;
    TempDir()
    {
        path = fs::temp_directory_path() / ("lumaforge-optics-" + std::to_string(std::random_device()()));
        fs::create_directories(path);
    }
    ~TempDir()
    {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

LumaProject projectWith(const std::string& preset)
{
    LumaProject p = LumaProject::create("Optics");
    p.light.preset = preset;
    p.design.quality = "preview";
    return p;
}

optics::OpticalSource sourceOf(const LumaProject& p)
{
    auto built = buildScene(p);
    EXPECT_TRUE(built) << built.message();
    return built.value().scene.sources.front();
}

double angleTo(const Vec3& a, const Vec3& b)
{
    return std::acos(std::clamp(a.normalized().dot(b.normalized()), -1.0, 1.0));
}

}  // namespace

TEST(LumaSources, SunlightIsTheEnginesSunOverTheOptic)
{
    const LumaProject p = projectWith("sunlight");
    const optics::OpticalSource s = sourceOf(p);
    EXPECT_EQ(s.kind, optics::SourceKind::Sun);
    EXPECT_DOUBLE_EQ(s.angularRadius, 4.65e-3);
    const OpticGeometry g = opticGeometry(p);
    EXPECT_NEAR(s.power, 1000.0 * g.width * g.height, 1e-9);  // 1000 W/m² over the aperture
    EXPECT_GE(s.spectrum.minWavelength(), 400e-9 - 1e-12);
    EXPECT_LE(s.spectrum.maxWavelength(), 700e-9 + 1e-12);
    double widest = 0;
    for (std::uint64_t i = 0; i < 4000; ++i) {
        const optics::Ray r = s.emit(i, 4000, 7);
        widest = std::max(widest, angleTo(r.direction, Vec3(0, 0, 1)));
        EXPECT_LE(std::abs(r.origin.x()), 0.5 * g.width + 1e-12);
        EXPECT_LE(std::abs(r.origin.y()), 0.5 * g.height + 1e-12);
        EXPECT_LT(r.origin.z(), -0.5 * g.thickness);  // in front of the optic
    }
    EXPECT_LE(widest, 4.65e-3 + 1e-12);
    EXPECT_GT(widest, 0.9 * 4.65e-3);

    LumaProject tilted = projectWith("sunlight");
    tilted.light.parameters = {{"tilt", 30.0 * kPi / 180.0}, {"irradiance", 800.0}};
    const optics::OpticalSource t = sourceOf(tilted);
    EXPECT_NEAR(angleTo(t.direction, Vec3(0, 0, 1)), 30.0 * kPi / 180.0, 1e-12);
    EXPECT_NEAR(t.power, 800.0 * g.width * g.height * std::cos(30.0 * kPi / 180.0), 1e-9);
}

TEST(LumaSources, LaserFlashlightLedAndAmbientMatchTheirStatedPhysics)
{
    // Laser: one wavelength, a Gaussian beam whose 1/e² radius is half the stated diameter
    // (each coordinate's standard deviation is half that radius).
    const optics::OpticalSource laser = sourceOf(projectWith("laser"));
    EXPECT_EQ(laser.kind, optics::SourceKind::Laser);
    EXPECT_TRUE(laser.spectrum.isMonochromatic());
    EXPECT_NEAR(laser.spectrum.meanWavelength(), 532e-9, 1e-15);
    EXPECT_NEAR(laser.power, 5e-3, 1e-15);
    double sx = 0;
    const int n = 20000;
    for (int i = 0; i < n; ++i) {
        const optics::Ray r = laser.emit(std::uint64_t(i), n, 3);
        sx += r.origin.x() * r.origin.x();
    }
    EXPECT_NEAR(std::sqrt(sx / n), 0.5 * 0.03, 0.03 * 0.5 * 0.03);

    // Flashlight: the intensity falls to half at the stated beam half-angle.
    const optics::OpticalSource torch = sourceOf(projectWith("flashlight"));
    EXPECT_EQ(torch.kind, optics::SourceKind::Led);
    EXPECT_NEAR(std::pow(std::cos(10.0 * kPi / 180.0), torch.exponent), 0.5, 1e-12);
    EXPECT_NEAR(torch.apertureWidth, 0.025, 1e-15);
    EXPECT_NEAR(torch.position.z(), -0.004 - 0.30, 1e-12);

    // White LED: Lambertian, with the phosphor-white spectrum's blue die.
    const optics::OpticalSource led = sourceOf(projectWith("white-led"));
    EXPECT_EQ(led.kind, optics::SourceKind::Led);
    EXPECT_DOUBLE_EQ(led.exponent, 1.0);
    EXPECT_LT(led.spectrum.minWavelength(), 450e-9);
    EXPECT_GT(led.spectrum.maxWavelength(), 600e-9);

    // Ambient: a Lambertian angular distribution over the optic (mean cosine 2/3).
    const optics::OpticalSource ambient = sourceOf(projectWith("ambient"));
    EXPECT_EQ(ambient.kind, optics::SourceKind::Extended);
    double meanCos = 0;
    for (int i = 0; i < n; ++i)
        meanCos += ambient.emit(std::uint64_t(i), n, 5).direction.z();
    EXPECT_NEAR(meanCos / n, 2.0 / 3.0, 0.01);
    const OpticGeometry g = opticGeometry(projectWith("ambient"));
    EXPECT_NEAR(ambient.power, 100.0 * g.width * g.height, 1e-12);
}

TEST(LumaSources, ParametersAreCheckedAndACustomSourceIsTheEnginesOwn)
{
    LumaProject p = projectWith("laser");
    p.light.parameters = {{"wavelength", 650e-9}, {"power", 1e-3}};
    EXPECT_NEAR(sourceOf(p).spectrum.meanWavelength(), 650e-9, 1e-15);
    p.light.parameters = {{"wavelength", 900e-9}};
    EXPECT_NE(validateLightParameters(p.light).message().find("wavelength must lie between"), std::string::npos);
    p.light.parameters = {{"tilt", 0.1}};
    EXPECT_NE(validateLightParameters(p.light).message().find("not a parameter of the laser preset"), std::string::npos);
    p.light.parameters = {{"power", "bright"}};
    EXPECT_FALSE(validateLightParameters(p.light));

    LumaProject custom = projectWith("custom");
    optics::OpticalSource point;
    point.kind = optics::SourceKind::Point;
    point.position = Vec3(0, 0, -0.5);
    point.halfAngle = 0.2;
    point.power = 3.0;
    custom.light.parameters = {{"source", point.toJson()}};
    const optics::OpticalSource s = sourceOf(custom);
    EXPECT_EQ(s.kind, optics::SourceKind::Point);
    EXPECT_DOUBLE_EQ(s.power, 3.0);
    custom.light.parameters = {{"source", {{"kind", "candle"}}}};
    EXPECT_FALSE(validateLightParameters(custom.light));

    LumaForgeService service;
    const json presets = service.call("light.presets")["result"];
    ASSERT_EQ(presets.size(), 6u);
    EXPECT_EQ(presets[0]["id"], "sunlight");
    EXPECT_EQ(presets[0]["engineKind"], "sun");
    service.call("project.new");
    const json bad = service.call("workflow.update", {{"stage", 2}, {"settings", {{"preset", "laser"}, {"parameters", {{"power", -1}}}}}});
    EXPECT_FALSE(bad["ok"].get<bool>());
    EXPECT_EQ(bad["error"]["code"], "invalid-argument");
}

TEST(LumaScene, TheBlankOpticAndTheScreenFollowTheProject)
{
    LumaProject p = projectWith("sunlight");
    p.projection.distance = 0.8;
    p.projection.size = 0.3;
    p.target.width = 0.2;
    p.target.height = 0.1;
    p.design.advanced = {{"opticWidth", 0.12}, {"thickness", 0.01}};
    auto built = buildScene(p);
    ASSERT_TRUE(built) << built.message();
    const BuiltScene& b = built.value();
    ASSERT_EQ(b.assembly.components.size(), 1u);
    const auto& optic = b.assembly.components.front();
    EXPECT_EQ(optic.kind, "plate");
    EXPECT_EQ(optic.material, p.design.material);
    EXPECT_DOUBLE_EQ(optic.width, 0.12);
    EXPECT_DOUBLE_EQ(optic.height, 0.06);  // the target's proportions
    EXPECT_TRUE(isBlank(b.assembly));
    EXPECT_NEAR(b.aperture.front, -0.005, 1e-12);
    EXPECT_EQ(b.screen.shape, "plane");
    EXPECT_NEAR(b.screen.center.z(), 0.8, 1e-12);
    EXPECT_DOUBLE_EQ(b.screen.imageWidth, 0.3);
    EXPECT_DOUBLE_EQ(b.screen.imageHeight, 0.15);
    EXPECT_DOUBLE_EQ(b.screen.width, 0.45);
    ASSERT_EQ(b.scene.targets.size(), 1u);
    EXPECT_EQ(b.scene.targets.front().nx, 64);  // preview resolution
    EXPECT_EQ(b.scene.targets.front().ny, 32);
    EXPECT_EQ(b.scene.settings.fidelity, optics::Fidelity::Preview);
    EXPECT_FALSE(b.notes.empty());
    EXPECT_NE(b.notes.front().find("no design has been calculated"), std::string::npos);
    ASSERT_TRUE(optics::compile(b.scene));

    // The hash follows what determines the result, not the thread count.
    SceneOptions threads;
    threads.threads = 3;
    EXPECT_EQ(buildScene(p, threads).value().configurationHash, b.configurationHash);
    // Nor the project's identity: a copy (an example opened, a duplicate) keeps its results current.
    LumaProject copy = p;
    copy.info.id = "another-id";
    copy.info.name = "Another name";
    EXPECT_EQ(buildScene(copy).value().configurationHash, b.configurationHash);
    p.projection.distance = 0.9;
    EXPECT_NE(buildScene(p).value().configurationHash, b.configurationHash);
}

TEST(LumaScene, ReflectiveCurvedAndCustomSurfacesAreBuiltOrRefusedHonestly)
{
    LumaProject mirror = projectWith("sunlight");
    mirror.projection.preset = "reflective";
    auto refused = buildScene(mirror);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("reflective material"), std::string::npos);
    mirror.design.material = "aluminium";
    auto built = buildScene(mirror);
    ASSERT_TRUE(built) << built.message();
    EXPECT_EQ(built.value().assembly.components.front().kind, "mirror");
    EXPECT_NEAR(built.value().screen.center.y(), mirror.projection.distance, 1e-12);
    EXPECT_TRUE(optics::compile(built.value().scene));

    LumaProject metalPlate = projectWith("sunlight");
    metalPlate.design.material = "gold";
    EXPECT_NE(buildScene(metalPlate).message().find("transparent material"), std::string::npos);

    LumaProject curved = projectWith("sunlight");
    curved.projection.preset = "curved-surface";
    curved.projection.advanced = {{"surfaceRadius", 0.5}};
    auto sphere = buildScene(curved);
    ASSERT_TRUE(sphere) << sphere.message();
    EXPECT_EQ(sphere.value().scene.targets.front().surface.shape(), optics::SurfaceShape::Sphere);
    curved.projection.advanced = {{"surfaceRadius", 0.1}};
    EXPECT_NE(buildScene(curved).message().find("surfaceRadius"), std::string::npos);

    LumaProject mesh = projectWith("sunlight");
    mesh.projection.preset = "custom-surface";
    EXPECT_NE(buildScene(mesh).message().find("cannot import yet"), std::string::npos);
}

TEST(LumaSimulation, SunlightThroughTheBlankLandsWhereGeometricOpticsPutsIt)
{
    LumaProject p = projectWith("sunlight");
    p.projection.distance = 1.0;
    p.projection.size = 0.2;
    p.design.material = "pmma";
    SceneOptions o;
    o.rays = 200000;
    o.resolution = 160;
    auto prepared = prepareSimulation(p, o);
    ASSERT_TRUE(prepared) << prepared.message();
    const optics::TraceResult r = optics::trace(prepared.value().compiled);
    EXPECT_LT(std::abs(r.ledger.closure()), 1e-9 * r.ledger.incident);

    // The fraction on the screen is the plate's Fresnel transmission (two faces, multiple
    // reflections, a little absorption) to within the spectrum's spread of the index.
    auto pmma = optics::OpticalMedium::fromReference("pmma");
    ASSERT_TRUE(pmma);
    const double R = optics::fresnel(1.0, 1.0, pmma.value().index(550e-9)).reflectance;
    EXPECT_NEAR(r.ledger.totalOnTarget() / r.ledger.incident, (1 - R) / (1 + R), 0.004);

    // The lit patch is the optic's 100 mm aperture; the sun's disc (2 x 4.65 mrad x 1 m = 9.3 mm)
    // softens its edges symmetrically, so its width at half the peak stays 100 mm.
    const optics::IrradianceMap* map = r.map("screen");
    ASSERT_NE(map, nullptr);
    const double cell = map->width / map->nx;
    int first = map->nx, last = -1;
    const int row = map->ny / 2;
    // Inside the patch the irradiance is the sunlight's 1000 W/m² times the transmission (the
    // mean over the central 11 x 11 cells, about 8000 rays: 1 % sampling error).
    double sum = 0;
    for (int j = row - 5; j <= row + 5; ++j)
        for (int i = map->nx / 2 - 5; i <= map->nx / 2 + 5; ++i)
            sum += map->irradiance(map->index(i, j));
    const double plateau = sum / 121.0;
    EXPECT_NEAR(plateau, 1000.0 * (1 - R) / (1 + R), 30.0);
    // The width at half the plateau, from the mean of the rows through the patch's middle third.
    std::vector<double> profile(std::size_t(map->nx), 0.0);
    for (int j = row - 8; j <= row + 8; ++j)
        for (int i = 0; i < map->nx; ++i)
            profile[std::size_t(i)] += map->irradiance(map->index(i, j)) / 17.0;
    for (int i = 0; i < map->nx; ++i)
        if (profile[std::size_t(i)] > 0.5 * plateau) {
            first = std::min(first, i);
            last = std::max(last, i);
        }
    const double litWidth = (last - first + 1) * cell;
    EXPECT_NEAR(litWidth, 0.100, 1.5 * cell);
}

TEST(LumaSimulation, RunsAreKeptInTheProjectAndMarkedWhenTheSetupChanges)
{
    LumaProject p = projectWith("white-led");
    auto prepared = prepareSimulation(p);
    ASSERT_TRUE(prepared) << prepared.message();
    const optics::TraceResult r = optics::trace(prepared.value().compiled);
    auto entry = recordSimulation(p, prepared.value(), r);
    ASSERT_TRUE(entry) << entry.message();
    const json* run = latestSimulation(p);
    ASSERT_NE(run, nullptr);
    EXPECT_EQ((*run)["kind"], "forward-simulation");
    EXPECT_EQ((*run)["fidelity"], "preview");
    EXPECT_TRUE((*run)["blank"].get<bool>());
    EXPECT_TRUE(simulationCurrent(p, *run));
    EXPECT_NE((*run)["summary"]["statement"].get<std::string>().find("eometric"), std::string::npos);
    auto image = simulationImage(p, *run);
    ASSERT_TRUE(image) << image.message();
    EXPECT_EQ(image.value().nx, r.map("screen")->nx);
    EXPECT_DOUBLE_EQ(image.value().peak(), r.map("screen")->peak());
    auto paths = simulationPaths(p, *run);
    ASSERT_TRUE(paths) << paths.message();
    EXPECT_FALSE(paths.value().empty());
    const auto lines = describeSimulation(*run);
    ASSERT_GE(lines.size(), 2u);
    EXPECT_NE(lines.front().find("reaches the projection surface"), std::string::npos);

    // Saved and loaded, the grid comes back bit for bit.
    TempDir dir;
    ASSERT_TRUE(saveLumaPackage(p, dir.path / "run.lumaforge"));
    auto loaded = loadLumaProject(dir.path / "run.lumaforge");
    ASSERT_TRUE(loaded) << loaded.message();
    const json* again = latestSimulation(loaded.value().project);
    ASSERT_NE(again, nullptr);
    EXPECT_EQ(simulationImage(loaded.value().project, *again).value().irradiance, image.value().irradiance);

    // A second run releases the first one's files; a changed setup makes the run stale.
    const std::string firstGrid = (*run)["files"]["irradiance"];
    ASSERT_TRUE(recordSimulation(p, prepared.value(), r));
    EXPECT_EQ(p.blobs.count(firstGrid), 0u);
    EXPECT_TRUE(p.history.front()["filesReleased"].get<bool>());
    EXPECT_FALSE(simulationImage(p, p.history.front()));
    p.projection.distance += 0.1;
    EXPECT_FALSE(simulationCurrent(p, *latestSimulation(p)));

    optics::TraceResult cancelled = r;
    cancelled.cancelled = true;
    EXPECT_FALSE(recordSimulation(p, prepared.value(), cancelled));
}

TEST(LumaSimulation, TheServiceSimulatesAndServesTheResults)
{
    LumaForgeService service;
    EXPECT_EQ(service.call("simulation.run")["error"]["code"], "failed-precondition");
    service.call("project.new", {{"name", "Simulated"}});
    service.call("workflow.update", {{"stage", 5}, {"settings", {{"quality", "preview"}}}});
    const json scene = service.call("scene.get")["result"];
    EXPECT_EQ(scene["scene"]["format"], "resonant.optical-scene");
    EXPECT_FALSE(scene["configurationHash"].get<std::string>().empty());
    const json assembly = service.call("assembly.get")["result"];
    EXPECT_TRUE(assembly["blank"].get<bool>());
    EXPECT_EQ(assembly["assembly"]["components"].size(), 1u);

    const std::uint64_t before = service.changeCount();
    const json run = service.call("simulation.run", {{"rays", 20000}});
    ASSERT_TRUE(run["ok"].get<bool>()) << run.dump();
    EXPECT_GT(service.changeCount(), before);
    EXPECT_TRUE(service.modified());
    EXPECT_EQ(run["result"]["run"]["rays"], 20000);
    EXPECT_TRUE(run["result"]["current"].get<bool>());
    const json list = service.call("simulation.list")["result"];
    ASSERT_EQ(list.size(), 1u);
    const json grid = service.call("simulation.irradiance")["result"];
    EXPECT_EQ(grid["irradiance"].size(), grid["nx"].get<std::size_t>() * grid["ny"].get<std::size_t>());
    EXPECT_GT(grid["peak"].get<double>(), 0.0);
    EXPECT_EQ(service.call("simulation.get", {{"id", "sim-99"}})["error"]["code"], "not-found");

    // A designed assembly replaces the blank; an invalid one is refused; reset returns to the blank.
    json designed = assembly["assembly"];
    designed["components"][0]["back"] = {{"shape", "height-field"}, {"nx", 3}, {"ny", 3}, {"heights", {0, 0, 0, 0, 1e-4, 0, 0, 0, 0}}};
    ASSERT_TRUE(service.call("assembly.set", {{"assembly", designed}})["ok"].get<bool>());
    EXPECT_FALSE(service.call("assembly.get")["result"]["blank"].get<bool>());
    EXPECT_FALSE(service.call("simulation.get")["result"]["current"].get<bool>());
    designed["components"][0]["kind"] = "prism";
    EXPECT_EQ(service.call("assembly.set", {{"assembly", designed}})["error"]["code"], "invalid-argument");
    ASSERT_TRUE(service.call("assembly.reset")["ok"].get<bool>());
    EXPECT_TRUE(service.call("assembly.get")["result"]["blank"].get<bool>());

    // Refusals carry the reason.
    service.call("workflow.update", {{"stage", 3}, {"settings", {{"preset", "custom-surface"}}}});
    const json refused = service.call("simulation.run");
    EXPECT_EQ(refused["error"]["code"], "failed-precondition");
    EXPECT_NE(refused["error"]["message"].get<std::string>().find("cannot import yet"), std::string::npos);
}
