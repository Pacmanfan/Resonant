// LumaForge's fabrication engineering (REQ-CHAT-20261206-027; RES-LUMA-031, RES-OFAB-001..009):
// the library of built-in, user and project profiles, a process resolved on a device with only
// its own calibration, the replication route, fabrication-aware variants, jobs and their preflight,
// calibration records, all through the service as automation reaches them.
#include "FabricationEngineering.h"
#include "FabricationOperations.h"
#include "LumaForgeService.h"
#include "LumaPackage.h"
#include "LumaProject.h"

#include <gtest/gtest.h>

#include <unistd.h>

#include <filesystem>
#include <fstream>
#include <map>
#include <set>

using namespace lumaforge;
using nlohmann::json;

namespace fs = std::filesystem;
namespace fab = resonant::fabrication;

namespace {

struct EngineeringDir {
    fs::path path;
    EngineeringDir()
        : path(fs::temp_directory_path() / ("lumaforge-fabeng-" + std::to_string(::getpid()) + "-" + std::to_string(std::rand())))
    {
        fs::create_directories(path);
    }
    ~EngineeringDir()
    {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

json ok(const json& reply)
{
    EXPECT_TRUE(reply.value("ok", false)) << reply.dump().substr(0, 800);
    return reply.value("result", json());
}

std::string errorOf(const json& reply)
{
    return reply.value("error", json::object()).value("message", std::string());
}

void write(const fs::path& file, const std::string& text)
{
    fs::create_directories(file.parent_path());
    std::ofstream(file) << text;
}

// A two-beam splitter, the designer's recommendation, in a new diffractive project.
void openSplitter(LumaForgeService& service)
{
    ok(service.call("project.new", {{"name", "Splitter"}, {"kind", "diffractive"}}));
    json design = ok(service.call("diffractive.get"))["design"];
    design["goal"] = "split";
    design["target"]["beams"] = 2;
    ok(service.call("diffractive.set", {{"design", design}}));
    const json rec = ok(service.call("diffractive.recommend"));
    ok(service.call("diffractive.set", {{"design", rec["design"]}}));
}

const json* findId(const json& list, const std::string& id)
{
    for (const json& x : list)
        if (x.value("id", std::string()) == id)
            return &x;
    return nullptr;
}

}  // namespace

TEST(LumaFabrication, TheLibraryLayersBuiltInUserAndProjectProfiles)
{
    EngineeringDir dir;
    // The user's copy of the fiber laser (stating its spot), a broken file, a material of their own.
    fab::DeviceProfile fiber = *fab::findDevice(fab::deviceTemplates(), "fiber-laser-20w-1064");
    fiber.name = "My fiber laser";
    fab::findDeviceParameter(fiber, "spotSize")->value = fab::ProfileValue{40e-6, "nominal", "the machine's manual"};
    write(dir.path / "devices" / "fiber-laser-20w-1064.json", fiber.toJson().dump(2));
    write(dir.path / "devices" / "broken.json", "{ not json");
    write(dir.path / "materials" / "bad.json", R"({"id": "bad", "provenance": "rumour"})");

    // The project's own copy of a process.
    fab::ProcessProfile litho = *fab::findProcessProfile(fab::genericProcessProfiles(), "photolithography");
    litho.name = "Our lithography";
    const json section = {{"processes", json::array({litho.toJson()})}};

    const FabricationLibrary l = FabricationLibrary::assemble(dir.path, section, json::array());
    EXPECT_EQ(l.devices.size(), fab::deviceTemplates().size());
    EXPECT_EQ(l.processes.size(), fab::genericProcessProfiles().size());
    EXPECT_EQ(l.origin("device", "fiber-laser-20w-1064"), "user");
    EXPECT_EQ(l.origin("process", "photolithography"), "project");
    EXPECT_EQ(l.origin("process", "fiber-laser"), "builtin");
    EXPECT_EQ(l.origin("chain", "pdms-polyurethane"), "builtin");
    for (const fab::DeviceProfile& d : l.devices) {
        if (d.id == "fiber-laser-20w-1064") {
            EXPECT_EQ(d.name, "My fiber laser");
        }
    }
    for (const fab::ProcessProfile& p : l.processes) {
        if (p.id == "photolithography") {
            EXPECT_EQ(p.name, "Our lithography");
        }
    }
    // The files that cannot be read are named with why, never silently used.
    ASSERT_EQ(l.problems.size(), 2u);
    EXPECT_NE(l.problems[0].find("broken.json"), std::string::npos);
    const json j = l.toJson();
    EXPECT_EQ(findId(j["devices"], "fiber-laser-20w-1064")->value("origin", std::string()), "user");

    // The project's section is validated: its profiles, its selection, nothing unknown.
    EXPECT_TRUE(validateFabricationEngineering(section, json::array()));
    EXPECT_FALSE(validateFabricationEngineering({{"lasers", json::array()}}, json::array()));
    EXPECT_FALSE(validateFabricationEngineering({{"selection", {{"job", {{"format", "gcode"}}}}}}, json::array()));
    EXPECT_FALSE(validateFabricationEngineering(json::object(), json::array({{{"id", "c"}}})));
}

TEST(LumaFabrication, AProcessOnADeviceUsesOnlyItsOwnValuesAndItsOwnCalibration)
{
    FabricationLibrary l = FabricationLibrary::assemble({}, json::object(), json::array());
    // The 20 W fiber laser states its wavelength and power only: what follows its spot is unknown.
    auto r = resolveProcess(l, "fiber-laser", "fiber-laser-20w-1064", "stainless-steel");
    ASSERT_TRUE(r) << r.message();
    EXPECT_EQ(r.value().profile.minFeature.nominal.basis, "unknown");
    EXPECT_EQ(r.value().profile.minFeature.demonstrated.basis, "unknown");
    EXPECT_EQ(r.value().profile.calibrationStatus, "uncharacterized");
    EXPECT_EQ(r.value().depthPerPass, 0.0);
    bool saysNothingDemonstrated = false;
    for (const std::string& s : r.value().statements)
        saysNothingDemonstrated = saysNothingDemonstrated || s.find("nothing is demonstrated") != std::string::npos;
    EXPECT_TRUE(saysNothingDemonstrated);
    // Without a device the family's nominal values stand.
    auto family = resolveProcess(l, "fiber-laser");
    ASSERT_TRUE(family);
    EXPECT_EQ(family.value().profile.minFeature.nominal.basis, "nominal");
    EXPECT_FALSE(resolveProcess(l, "no-such"));
    EXPECT_FALSE(resolveProcess(l, "fiber-laser", "no-such"));
    EXPECT_FALSE(resolveProcess(l, "fiber-laser", "fiber-laser-20w-1064", "no-such"));

    // A calibration measured on stainless steel.
    auto c = recordCalibration(l,
                               {{"id", "fiber-on-steel"},
                                {"device", "fiber-laser-20w-1064"},
                                {"process", "fiber-laser"},
                                {"material", "stainless-steel"},
                                {"measurements",
                                 {{{"quantity", "minFeature"}, {"value", 32e-6}, {"artifact", "line-ladder"}},
                                  {{"quantity", "minFeature"}, {"value", 28e-6}, {"artifact", "line-ladder"}},
                                  {{"quantity", "depthPerPass"}, {"value", 0.8e-6}}}}},
                               "2026-12-07");
    ASSERT_TRUE(c) << c.message();
    EXPECT_EQ(c.value().revision, 1);
    l = FabricationLibrary::assemble({}, json::object(), json::array({c.value().toJson()}));
    EXPECT_EQ(l.origin("calibration", "fiber-on-steel"), "project");
    r = resolveProcess(l, "fiber-laser", "fiber-laser-20w-1064", "stainless-steel");
    ASSERT_TRUE(r) << r.message();
    EXPECT_EQ(r.value().profile.calibrationStatus, "characterized");
    EXPECT_EQ(r.value().profile.minFeature.demonstrated.basis, "demonstrated");
    EXPECT_NEAR(r.value().profile.minFeature.demonstrated.value, 32e-6, 1e-12);  // the largest: conservative
    EXPECT_NEAR(r.value().depthPerPass, 0.8e-6, 1e-12);
    // Not on aluminium: a characterization of one material is never reused for another.
    r = resolveProcess(l, "fiber-laser", "fiber-laser-20w-1064", "aluminium");
    ASSERT_TRUE(r);
    EXPECT_EQ(r.value().profile.calibrationStatus, "uncharacterized");
    EXPECT_EQ(r.value().profile.minFeature.demonstrated.basis, "unknown");
    bool saysNotApplied = false;
    for (const std::string& s : r.value().statements)
        saysNotApplied = saysNotApplied || s.find("not applied") != std::string::npos;
    EXPECT_TRUE(saysNotApplied);

    // A second record is the next revision; it cannot be moved to another material or device.
    auto next = recordCalibration(l, {{"id", "fiber-on-steel"}, {"measurements", {{{"quantity", "minGap"}, {"value", 25e-6}}}}}, "2026-12-08");
    ASSERT_TRUE(next) << next.message();
    EXPECT_EQ(next.value().revision, 2);
    EXPECT_EQ(next.value().measurements.size(), 4u);
    EXPECT_FALSE(recordCalibration(l, {{"id", "fiber-on-steel"}, {"material", "aluminium"}, {"measurements", {{{"quantity", "minGap"}, {"value", 1e-6}}}}},
                                   "2026-12-08"));
    EXPECT_FALSE(recordCalibration(l, {{"id", "fresh"}, {"device", "fiber-laser-20w-1064"}, {"process", "fiber-laser"}, {"material", "unobtainium"},
                                       {"measurements", {{{"quantity", "minGap"}, {"value", 1e-6}}}}},
                                   "2026-12-08"));
    EXPECT_FALSE(recordCalibration(l, {{"id", "fiber-on-steel"}, {"measurements", {{{"quantity", "colour"}, {"value", 1.0}}}}}, "2026-12-08"));
    EXPECT_FALSE(recordCalibration(l, {{"id", "../escape"}, {"measurements", {{{"quantity", "minGap"}, {"value", 1e-6}}}}}, "2026-12-08"));
}

TEST(LumaFabrication, SavingADeviceKeepsItsVersionsAndUserFilesAreWrittenSafely)
{
    EngineeringDir dir;
    const FabricationLibrary builtIn = FabricationLibrary::assemble({}, json::object(), json::array());
    fab::DeviceProfile fiber = *fab::findDevice(fab::deviceTemplates(), "fiber-laser-20w-1064");
    fab::findDeviceParameter(fiber, "spotSize")->value = fab::ProfileValue{40e-6, "nominal", "the machine's manual"};
    json section = json::object(), calibrations = json::array();
    auto saved = saveProjectProfile(section, calibrations, "device", fiber.toJson(), builtIn, "spot stated from the manual", "2026-12-07");
    ASSERT_TRUE(saved) << saved.message();
    EXPECT_EQ(saved.value()["version"], "2");
    ASSERT_EQ(section["devices"].size(), 1u);
    EXPECT_FALSE(saved.value()["history"].empty());
    // Saved again over the project's copy: version 3, one copy.
    const FabricationLibrary withCopy = FabricationLibrary::assemble({}, section, calibrations);
    // Saving it unchanged makes no version; a change does.
    EXPECT_FALSE(saveProjectProfile(section, calibrations, "device", saved.value(), withCopy, "checked", "2026-12-08"));
    json changed = saved.value();
    changed["description"] = "Our marker in room 2";
    auto again = saveProjectProfile(section, calibrations, "device", changed, withCopy, "where it stands", "2026-12-08");
    ASSERT_TRUE(again) << again.message();
    EXPECT_EQ(again.value()["version"], "3");
    EXPECT_EQ(section["devices"].size(), 1u);
    EXPECT_TRUE(validateFabricationEngineering(section, calibrations));

    // The user's library: one file per profile, ids that cannot leave the folder.
    auto file = saveUserProfile(dir.path, "device", fiber.toJson());
    ASSERT_TRUE(file) << file.message();
    EXPECT_EQ(file.value(), dir.path / "devices" / "fiber-laser-20w-1064.json");
    EXPECT_TRUE(fs::exists(file.value()));
    json escaping = fiber.toJson();
    escaping["id"] = "../outside";
    EXPECT_FALSE(saveUserProfile(dir.path, "device", escaping));
    EXPECT_FALSE(saveUserProfile({}, "device", fiber.toJson()));
    EXPECT_FALSE(saveProjectProfile(section, calibrations, "laser", fiber.toJson(), builtIn, {}, "2026-12-07"));
    json invalid = fiber.toJson();
    invalid["kind"] = "teleporter";
    EXPECT_FALSE(saveProjectProfile(section, calibrations, "device", invalid, builtIn, {}, "2026-12-07"));
    EXPECT_EQ(FabricationLibrary::assemble(dir.path, json::object(), json::array()).origin("device", "fiber-laser-20w-1064"), "user");
}

TEST(LumaFabrication, TheServiceSelectsAssessesReplicatesPreparesAndRecords)
{
    EngineeringDir dir;
    LumaForgeService service;
    service.setFabricationLibraryDirectory((dir.path / "library").string());
    EXPECT_EQ(operationAccess("fabrication.library"), "read");
    EXPECT_EQ(operationAccess("fabrication.select"), "modify");
    EXPECT_EQ(operationAccess("fabrication.optimize"), "execute");
    EXPECT_EQ(operationAccess("replication.assess"), "execute");
    EXPECT_EQ(operationAccess("jobs.prepare"), "execute");
    EXPECT_EQ(operationAccess("jobs.export"), "files");
    EXPECT_EQ(operationAccess("calibration.record"), "modify");
    EXPECT_EQ(requiredAccess("fabrication.save", {{"scope", "user"}}), "files");
    EXPECT_EQ(requiredAccess("fabrication.save", {{"scope", "project"}}), "modify");

    // The library without a project: the built-ins.
    const json library = ok(service.call("fabrication.library"));
    EXPECT_EQ(library["processes"].size(), fab::genericProcessProfiles().size());
    EXPECT_EQ(library["chains"].size(), fab::replicationChains().size());
    EXPECT_GE(library["devices"].size(), 4u);
    EXPECT_GE(library["materials"].size(), 11u);
    EXPECT_NE(errorOf(service.call("fabrication.select", {{"process", "fiber-laser"}})).find("no project"), std::string::npos);

    openSplitter(service);
    ok(service.call("fabrication.select", {{"process", "fiber-laser"},
                                           {"device", "fiber-laser-20w-1064"},
                                           {"material", "stainless-steel"},
                                           {"chain", "pdms-polyurethane"}}));
    json selection = ok(service.call("fabrication.selection"))["selection"];
    EXPECT_EQ(selection["device"], "fiber-laser-20w-1064");
    EXPECT_EQ(selection["chain"], "pdms-polyurethane");
    EXPECT_NE(errorOf(service.call("fabrication.select", {{"process", "photolithography"}})).find("runs the process"), std::string::npos);
    EXPECT_NE(errorOf(service.call("fabrication.select", {{"device", "no-such"}})).find("no device"), std::string::npos);

    // The selection resolves: the fiber laser's unknown spot leaves its feature limits unknown.
    const json resolved = ok(service.call("fabrication.resolve"));
    EXPECT_EQ(resolved["profile"]["minFeature"]["nominal"]["basis"], "unknown");
    EXPECT_EQ(resolved["device"]["id"], "fiber-laser-20w-1064");
    EXPECT_FALSE(resolved["statements"].empty());
    const json onDevice = ok(service.call("fabrication.feasibility", {{"preview", true}}));
    // A 0.65 µm deep grating is shallower than the family's 2 µm depth step: not supported, and the
    // features the unknown spot decides are reported unknown, never assumed.
    EXPECT_EQ(onDevice["assessment"]["classification"], "not-supported");
    std::map<std::string, std::string> results;
    for (const json& check : onDevice["assessment"]["checks"])
        results[check["id"].get<std::string>()] = check["result"].get<std::string>();
    EXPECT_EQ(results["feature"], "unknown");
    EXPECT_EQ(results["area"], "unknown");
    EXPECT_EQ(results["depth-step"], "fail");
    EXPECT_EQ(results["material"], "pass");
    EXPECT_EQ(onDevice["resolved"]["device"], "fiber-laser-20w-1064");

    // On the lithography family without a device: judged and simulated as made.
    const json litho = {{"process", "photolithography"}, {"device", ""}, {"material", ""}, {"preview", true}};
    const json feasibility = ok(service.call("fabrication.feasibility", litho));
    EXPECT_GT(feasibility["figure"]["ideal"].get<double>(), 0.0);
    EXPECT_GE(feasibility["figure"]["asMade"].get<double>(), 0.0);
    // As designed, as made, and where the process changes the relief (phase 8, REQ-CHAT-20261206-029).
    ASSERT_EQ(feasibility["views"].size(), 3u);
    EXPECT_EQ(feasibility["views"][2]["id"], "process-change");
    EXPECT_EQ(feasibility["views"][2]["kind"], "difference");
    json rough = litho;
    rough["roughness"] = 1e-12;  // tighter than any process states: judged only where stated
    const json roughness = ok(service.call("fabrication.feasibility", rough));
    bool judgedOrUnstated = false;
    for (const json& check : roughness["assessment"]["checks"])
        judgedOrUnstated = judgedOrUnstated || check.value("id", std::string()) == "roughness";
    for (const json& s : roughness["assessment"]["unstated"])
        judgedOrUnstated = judgedOrUnstated || s.get<std::string>().find("oughness") != std::string::npos;
    EXPECT_TRUE(judgedOrUnstated);

    // Fabrication-aware variants: the original first, each simulated as designed and as made.
    const json optimized = ok(service.call("fabrication.optimize", litho));
    ASSERT_GE(optimized["variants"].size(), 3u);
    EXPECT_EQ(optimized["variants"][0]["id"], "original");
    std::set<std::string> ids;
    for (const json& v : optimized["variants"]) {
        ids.insert(v["id"].get<std::string>());
        EXPECT_TRUE(v["assessment"]["figure"].contains("asMade")) << v["id"];
    }
    EXPECT_TRUE(ids.count("period-2.0"));
    EXPECT_FALSE(optimized["statements"].empty());

    // The replication route: the master the process makes, copied through the chain.
    json copy = litho;
    copy["chain"] = "pdms-polyurethane";
    const json replicated = ok(service.call("replication.assess", copy));
    EXPECT_GE(replicated["replication"]["stages"].size(), 3u);
    EXPECT_FALSE(replicated["replication"]["classification"].get<std::string>().empty());
    EXPECT_GT(replicated["figure"]["ideal"].get<double>(), 0.0);
    EXPECT_FALSE(replicated["statements"].empty());
    copy["chain"] = "no-such";
    EXPECT_FALSE(service.call("replication.assess", copy).value("ok", true));

    // A job is for a device; the fiber laser's is prepared, previewed and preflighted, never run.
    EXPECT_NE(errorOf(service.call("jobs.prepare", litho)).find("device"), std::string::npos);
    const json job = ok(service.call("jobs.prepare", {{"settings", {{"format", "svg-hatch"}, {"hatchSpacing", 2e-6}}}}));
    EXPECT_EQ(job["job"]["executes"], false);
    EXPECT_FALSE(job["job"]["layers"].empty());
    EXPECT_FALSE(job["preflight"]["ready"].get<bool>());  // its spot, speed and field are unknown
    EXPECT_TRUE(job.contains("view"));
    const json exported = ok(service.call("jobs.export", {{"directory", (dir.path / "job").string()}, {"settings", {{"format", "svg-hatch"}, {"hatchSpacing", 2e-6}}}}));
    EXPECT_EQ(exported["executed"], false);
    ASSERT_FALSE(exported["files"].empty());
    for (const json& f : exported["files"])
        EXPECT_TRUE(fs::exists(f.get<std::string>())) << f;

    // Calibration: the artifacts, then measurements recorded as revisions in the project.
    const json artifacts = ok(service.call("calibration.artifacts"));
    EXPECT_EQ(artifacts["artifacts"].size(), 11u);
    const json artifactJob = ok(service.call("jobs.prepare", {{"artifact", "line-ladder"}, {"settings", {{"hatchSpacing", 2e-6}}}}));
    EXPECT_FALSE(artifactJob["job"]["layers"].empty());
    const json measurements = {{{"quantity", "spotSize"}, {"value", 30e-6}, {"artifact", "line-ladder"}},
                               {{"quantity", "depthPerPass"}, {"value", 1e-6}, {"artifact", "depth-ladder"}}};
    json recorded = ok(service.call("calibration.record", {{"id", "fiber-on-steel"},
                                                           {"device", "fiber-laser-20w-1064"},
                                                           {"process", "fiber-laser"},
                                                           {"material", "stainless-steel"},
                                                           {"measurements", measurements}}));
    EXPECT_EQ(recorded["calibration"]["revision"], 1);
    recorded = ok(service.call("calibration.record", {{"id", "fiber-on-steel"}, {"measurements", {measurements[0]}}}));
    EXPECT_EQ(recorded["calibration"]["revision"], 2);
    const json characterized = ok(service.call("fabrication.resolve"));
    EXPECT_EQ(characterized["profile"]["calibrationStatus"], "characterized");
    EXPECT_NEAR(characterized["depthPerPass"].get<double>(), 1e-6, 1e-12);
    EXPECT_EQ(characterized["profile"]["minFeature"]["nominal"]["basis"], "nominal");  // follows the demonstrated spot

    // The device edited and saved as its next version; a profile in the user's library.
    json device = *findId(ok(service.call("fabrication.library"))["devices"], "fiber-laser-20w-1064");
    for (json& p : device["parameters"])
        if (p["id"] == "scanSpeed")
            p["value"] = {{"value", 1.0}, {"basis", "nominal"}, {"source", "the manual"}};
    const json savedDevice = ok(service.call("fabrication.save", {{"kind", "device"}, {"profile", device}, {"change", "scan speed"}}));
    EXPECT_EQ(savedDevice["profile"]["version"], "2");
    const json material = *findId(library["materials"], "pmma");
    const json userSaved = ok(service.call("fabrication.save", {{"kind", "material"}, {"profile", material}, {"scope", "user"}}));
    EXPECT_TRUE(fs::exists(userSaved["file"].get<std::string>()));
    const json after = ok(service.call("fabrication.library"));
    EXPECT_EQ(findId(after["devices"], "fiber-laser-20w-1064")->value("origin", std::string()), "project");
    EXPECT_EQ(findId(after["materials"], "pmma")->value("origin", std::string()), "user");
    EXPECT_EQ(findId(after["calibrations"], "fiber-on-steel")->value("origin", std::string()), "project");

    // Saved and read back: the selection, the device's versions and the calibration stay with the design.
    const fs::path file = dir.path / "splitter.lumaforge";
    ok(service.call("project.save", {{"path", file.string()}}));
    auto loaded = loadLumaProject(file);
    ASSERT_TRUE(loaded) << loaded.message();
    EXPECT_EQ(loaded.value().project.fabricationEngineering["selection"]["material"], "stainless-steel");
    EXPECT_EQ(loaded.value().project.fabricationEngineering["devices"][0]["version"], "2");
    ASSERT_EQ(loaded.value().project.calibrations.size(), 1u);
    EXPECT_EQ(loaded.value().project.calibrations[0]["revision"], 2);
}

TEST(LumaFabrication, TheOperationsNeedTheirArgumentsAndSayWhy)
{
    FabricationContext ctx;
    FabricationUpdate update;
    auto call = [&](const std::string& op, const json& args) {
        auto r = fabricationOperation(op, args, ctx, update);
        EXPECT_TRUE(r.has_value()) << op;
        return r ? *r : resonant::Result<json>::failure("not an operation");
    };
    EXPECT_FALSE(fabricationOperation("diffractive.simulate", json::object(), ctx, update).has_value());
    EXPECT_NE(call("fabrication.feasibility", {{"process", "photolithography"}}).message().find("design"), std::string::npos);
    EXPECT_NE(call("fabrication.resolve", json::object()).message().find("process"), std::string::npos);
    EXPECT_NE(call("fabrication.save", {{"kind", "laser"}, {"profile", json::object()}}).message().find("kind"), std::string::npos);
    EXPECT_NE(call("fabrication.save", {{"kind", "device"}, {"profile", fab::findDevice(fab::deviceTemplates(), "fiber-laser-20w-1064")->toJson()}}).message().find("no project"),
              std::string::npos);
    EXPECT_NE(call("jobs.export", {{"process", "fiber-laser"}}).message().find("directory"), std::string::npos);
    EXPECT_NE(call("jobs.prepare", {{"process", "fiber-laser"}, {"device", "fiber-laser-20w-1064"}, {"artifact", "no-such"}}).message().find("artifact"),
              std::string::npos);
    EXPECT_NE(call("calibration.record", {{"id", "x"}, {"measurements", json::array()}}).message().find("device"), std::string::npos);
    EXPECT_FALSE(update.changed);
    // A replication process makes no job of its own.
    EXPECT_FALSE(call("jobs.prepare", {{"process", "replication-casting"}, {"device", "fiber-laser-20w-1064"}, {"artifact", "line-ladder"}}));
    // Without a design an artifact still makes a job on a device.
    const auto artifact = call("jobs.prepare", {{"process", "fiber-laser"}, {"device", "fiber-laser-20w-1064"}, {"artifact", "gap-ladder"}});
    ASSERT_TRUE(artifact) << artifact.message();
    EXPECT_FALSE(artifact.value()["job"]["layers"].empty());
}
