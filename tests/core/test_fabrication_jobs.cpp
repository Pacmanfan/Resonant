// Fabrication jobs (REQ-CHAT-20261206-027, RES-OFAB-007): a relief becomes layers and a hatch for
// the device (subtractive from the top, additive and lithographic from the base), its preview is
// what it would mark, its preflight says what is unknown about the device (on the fiber laser as
// delivered: nearly everything), and its exports are written and read back. Nothing executes.
#include "fabrication/FabricationJob.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>

using namespace resonant;
using namespace resonant::fabrication;

namespace {

// A three-level staircase: 0, 1, 2 µm in bands of 20 samples of 2 µm along x.
MicroRelief staircase()
{
    MicroRelief r;
    r.nx = 60;
    r.ny = 10;
    r.dx = r.dy = 2e-6;
    r.levels = {0.0, 1e-6, 2e-6};
    r.height.resize(r.nx * r.ny);
    for (std::size_t j = 0; j < r.ny; ++j)
        for (std::size_t i = 0; i < r.nx; ++i)
            r.height[i + r.nx * j] = static_cast<double>(i / 20) * 1e-6;
    return r;
}

const PreflightItem* item(const Preflight& p, const std::string& id)
{
    for (const PreflightItem& i : p.items)
        if (i.id == id)
            return &i;
    return nullptr;
}

std::filesystem::path scratch(const std::string& name)
{
    const std::filesystem::path p = std::filesystem::path(testing::TempDir()) / ("resonant-fabrication-jobs-" + name);
    std::filesystem::remove_all(p);
    std::filesystem::create_directories(p);
    return p;
}

std::size_t inside(const JobLayer& l)
{
    std::size_t n = 0;
    for (unsigned char m : l.mask)
        n += m;
    return n;
}

}  // namespace

// Subtractive: the first layer removes everything below the top level, the second the lowest band.
TEST(FabricationJobs, ASubtractiveJobRemovesFromTheTopLayerByLayer)
{
    const DeviceProfile& fiber = *findDevice(deviceTemplates(), "fiber-laser-20w-1064");
    const ProcessProfile& process = *findProcessProfile(genericProcessProfiles(), "fiber-laser");
    JobSettings s;
    s.depthPerPass = 0.4e-6;
    auto job = prepareJob(staircase(), fiber, process, s);
    ASSERT_TRUE(job) << job.message();
    const FabricationJob& j = job.value();
    EXPECT_EQ(j.mode, "subtractive");
    ASSERT_EQ(j.layers.size(), 2u);
    EXPECT_EQ(inside(j.layers[0]), 40u * 10u);  // the two lower bands go below 2 µm
    EXPECT_EQ(inside(j.layers[1]), 20u * 10u);  // the lowest band goes on to 0
    EXPECT_NEAR(j.layers[0].thickness, 1e-6, 1e-15);
    EXPECT_EQ(j.layers[0].passes, 3);  // ceil(1 / 0.4)
    EXPECT_NEAR(j.layers[0].area, 400 * 4e-12, 1e-20);
    // No spot is stated: the hatch is the relief's sampling, lines along x then y.
    EXPECT_NEAR(j.hatchSpacing, 2e-6, 1e-15);
    ASSERT_FALSE(j.layers[0].hatch.empty());
    EXPECT_EQ(j.layers[0].hatch[0].y0, j.layers[0].hatch[0].y1);
    EXPECT_EQ(j.layers[1].hatch[0].x0, j.layers[1].hatch[0].x1);
    // Layer 1, along x: ten lines, each over the two lower bands (80 µm).
    EXPECT_EQ(j.layers[0].hatch.size(), 10u);
    EXPECT_NEAR(j.layers[0].length, 10 * 80e-6, 1e-12);
    // From the left edge of sample 0 to the right edge of sample 39 (samples centred on x = (i − 30) dx).
    EXPECT_NEAR(j.layers[0].hatch[0].x0, -61e-6, 1e-12);
    EXPECT_NEAR(j.layers[0].hatch[0].x1, 19e-6, 1e-12);
    // The first line runs along the first row of samples.
    EXPECT_NEAR(j.layers[0].hatch[0].y0, -10e-6, 1e-12);
    // The time is unknown without a scan speed, and the job says it never runs.
    EXPECT_LT(j.markingTime, 0.0);
    EXPECT_EQ(j.toJson()["executes"], false);
    EXPECT_TRUE(j.toJson()["markingTime"].is_null());
}

TEST(FabricationJobs, AdditiveAndLithographicJobsBuildFromTheBase)
{
    const ProcessProfile& twoPhoton = *findProcessProfile(genericProcessProfiles(), "two-photon");
    auto add = prepareJob(staircase(), *findDevice(deviceTemplates(), "two-photon-generic"), twoPhoton, {});
    ASSERT_TRUE(add) << add.message();
    EXPECT_EQ(add.value().mode, "additive");
    EXPECT_EQ(inside(add.value().layers[0]), 400u);  // at or above 1 µm
    EXPECT_EQ(inside(add.value().layers[1]), 200u);  // at 2 µm
    EXPECT_EQ(add.value().layers[0].passes, 0);      // unknown

    const ProcessProfile& litho = *findProcessProfile(genericProcessProfiles(), "photolithography");
    auto masks = prepareJob(staircase(), *findDevice(deviceTemplates(), "photolithography-generic"), litho, {"png-layers"});
    ASSERT_TRUE(masks);
    EXPECT_EQ(masks.value().mode, "lithographic");
    EXPECT_EQ(masks.value().layers[0].passes, 1);

    // A continuous relief is quantized first, and says so.
    MicroRelief ramp = staircase();
    ramp.levels.clear();
    for (std::size_t j = 0; j < ramp.ny; ++j)
        for (std::size_t i = 0; i < ramp.nx; ++i)
            ramp.height[i + ramp.nx * j] = 2e-6 * static_cast<double>(i) / 59.0;
    JobSettings s;
    s.levels = 4;
    auto q = prepareJob(ramp, *findDevice(deviceTemplates(), "two-photon-generic"), twoPhoton, s);
    ASSERT_TRUE(q);
    EXPECT_EQ(q.value().layers.size(), 3u);
    EXPECT_NE(q.value().statements.front().find("quantized to 4 levels"), std::string::npos);

    // A replication process makes no job of its own.
    EXPECT_FALSE(prepareJob(staircase(), *findDevice(deviceTemplates(), "fiber-laser-20w-1064"),
                            *findProcessProfile(genericProcessProfiles(), "replication-casting"), {}));
}

// The preflight on the fiber laser as delivered: the process and format pass; the spot, speed,
// pulse, working area and depth per pass are unknown; the job is not ready. Once stated, it is.
TEST(FabricationJobs, ThePreflightSaysWhatIsUnknownAndBecomesReadyWhenStated)
{
    DeviceProfile fiber = *findDevice(deviceTemplates(), "fiber-laser-20w-1064");
    const ProcessProfile& process = *findProcessProfile(genericProcessProfiles(), "fiber-laser");
    JobSettings s;
    s.material = "stainless steel";
    MicroRelief part = staircase();
    part.dx = part.dy = 20e-6;  // 400 µm bands
    auto job = prepareJob(part, fiber, process, s);
    ASSERT_TRUE(job);
    Preflight p = preflightJob(job.value(), fiber, process, inspectRelief(part));
    EXPECT_FALSE(p.ready);
    EXPECT_EQ(item(p, "process")->result, "pass");
    EXPECT_EQ(item(p, "format")->result, "pass");
    EXPECT_EQ(item(p, "working-area")->result, "unknown");
    EXPECT_EQ(item(p, "parameter-spotSize")->result, "unknown");
    EXPECT_EQ(item(p, "parameter-scanSpeed")->result, "unknown");
    EXPECT_EQ(item(p, "parameter-averagePower")->result, "pass");  // its 20 W maximum is stated
    EXPECT_EQ(item(p, "depth-per-pass")->result, "unknown");
    EXPECT_EQ(item(p, "material")->result, "pass");
    EXPECT_EQ(item(p, "calibration")->result, "warning");
    EXPECT_NE(item(p, "integration")->explanation.find("never runs it"), std::string::npos);
    EXPECT_NE(p.summary.find("Not ready"), std::string::npos);

    // A wrong format is a failure.
    JobSettings mesh = s;
    mesh.format = "stl";
    auto meshJob = prepareJob(part, fiber, process, mesh);
    ASSERT_TRUE(meshJob);
    EXPECT_EQ(preflightJob(meshJob.value(), fiber, process, inspectRelief(part)).items[1].result, "fail");

    // Stated: the spot, speed, pulses, field and positioning; the depth per pass from a ladder.
    auto set = [&](const char* id, double v) { findDeviceParameter(fiber, id)->value = {v, "nominal", "the machine's manual"}; };
    set("spotSize", 40e-6);
    set("scanSpeed", 0.5);
    set("pulseDuration", 100e-9);
    set("repetitionRate", 30e3);
    fiber.workingX = fiber.workingY = {110e-3, "nominal", "the machine's manual"};
    fiber.positioning = {5e-6, "nominal", "the machine's manual"};
    s.depthPerPass = 0.5e-6;
    job = prepareJob(part, fiber, process, s);
    ASSERT_TRUE(job);
    EXPECT_NEAR(job.value().hatchSpacing, 40e-6, 1e-15);  // the spot
    EXPECT_GT(job.value().markingTime, 0.0);
    EXPECT_NEAR(job.value().markingTime, job.value().totalLength / 0.5, 1e-12);
    p = preflightJob(job.value(), fiber, process, inspectRelief(part));
    EXPECT_TRUE(p.ready) << p.summary;
    EXPECT_EQ(item(p, "hatch-overlap")->result, "pass");
    EXPECT_EQ(item(p, "feature-spot")->result, "pass");
    // A hatch wider than the spot leaves gaps; a part outside the field fails.
    s.hatchSpacing = 60e-6;
    s.originX = 54.5e-3;  // its 1.2 mm reach past the 55 mm half-field
    job = prepareJob(part, fiber, process, s);
    p = preflightJob(job.value(), fiber, process, inspectRelief(part));
    EXPECT_EQ(item(p, "hatch-overlap")->result, "fail");
    EXPECT_EQ(item(p, "working-area")->result, "fail");
    EXPECT_FALSE(p.ready);
}

TEST(FabricationJobs, ExportsAreWrittenAndReadBack)
{
    const DeviceProfile& fiber = *findDevice(deviceTemplates(), "fiber-laser-20w-1064");
    const ProcessProfile& process = *findProcessProfile(genericProcessProfiles(), "fiber-laser");
    const std::filesystem::path dir = scratch("exports");
    for (const std::string& format : jobFormats()) {
        JobSettings s;
        s.format = format;
        auto job = prepareJob(staircase(), fiber, process, s);
        ASSERT_TRUE(job) << format;
        auto files = exportJob(job.value(), staircase(), dir / format, "part");
        ASSERT_TRUE(files) << format << ": " << files.message();
        ASSERT_FALSE(files.value().empty()) << format;
        for (const auto& f : files.value())
            EXPECT_GT(std::filesystem::file_size(f), 0u) << f;
        std::ifstream in(dir / format / "part.job.json");
        const nlohmann::json back = nlohmann::json::parse(in);
        EXPECT_EQ(back["kind"], "lumaforge-fabrication-job");
        EXPECT_EQ(back["executes"], false);
        EXPECT_EQ(back["layers"].size(), 2u);
        EXPECT_EQ(back["layers"][0]["hatch"].size(), job.value().layers[0].hatch.size());
        if (format == "png-layers")
            EXPECT_EQ(files.value().size(), 3u);  // the job and two masks
        if (format == "svg-hatch") {
            std::ifstream svg(dir / format / "part.svg");
            std::stringstream text;
            text << svg.rdbuf();
            EXPECT_NE(text.str().find("<g id=\"layer-2\""), std::string::npos);
            EXPECT_NE(text.str().find("Never executed"), std::string::npos);
        }
    }
    std::filesystem::remove_all(dir);
}

TEST(FabricationJobs, SettingsAreValidated)
{
    EXPECT_TRUE(jobSettingsFromJson(nlohmann::json()));
    EXPECT_FALSE(jobSettingsFromJson({{"format", "gcode"}}));
    EXPECT_FALSE(jobSettingsFromJson({{"levels", 1}}));
    EXPECT_FALSE(jobSettingsFromJson({{"hatchSpacing", -1.0}}));
    EXPECT_FALSE(jobSettingsFromJson({{"origin", {1.0}}}));
    auto ok = jobSettingsFromJson({{"format", "svg-hatch"}, {"origin", {1e-3, 2e-3}}, {"depthPerPass", 1e-6}});
    ASSERT_TRUE(ok) << ok.message();
    EXPECT_NEAR(ok.value().originY, 2e-3, 1e-15);
    auto back = jobSettingsFromJson(ok.value().toJson());
    ASSERT_TRUE(back);
    EXPECT_EQ(back.value().toJson(), ok.value().toJson());
}
