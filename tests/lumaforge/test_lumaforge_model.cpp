// LumaForge's model (REQ-CHAT-20261206-013): the project and its package, the choices drawn from
// the optical engine, the guided workflow, the example catalogue, the preferences, the capability
// matrix and the service's JSON operations.
#include "CapabilityMatrix.h"
#include "ChoiceCatalog.h"
#include "DesignWorkflow.h"
#include "ExampleCatalog.h"
#include "LumaDesign.h"
#include "LumaForgeService.h"
#include "LumaPackage.h"
#include "LumaPreferences.h"
#include "LumaProject.h"
#include "LumaScene.h"
#include "LumaVersion.h"

#include "archive/ZipArchive.h"
#include "optics/OpticalMaterialData.h"

#include "optics/ImageFile.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <random>
#include <set>

namespace fs = std::filesystem;
using nlohmann::json;
using namespace lumaforge;

namespace {

struct TempFolder {
    fs::path path;
    TempFolder()
    {
        path = fs::temp_directory_path() / ("lumaforge-model-" + std::to_string(std::random_device()()));
        fs::create_directories(path);
    }
    ~TempFolder()
    {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

LumaProject sampleProject()
{
    LumaProject p = LumaProject::create("Sample");
    p.target.kind = "text";
    p.target.text = "LUMA";
    p.target.mode = "grayscale";
    p.light.preset = "laser";
    p.projection.distance = 0.75;
    p.projection.size = 0.15;
    p.design.material = "n-bk7";
    p.confirmed = {1, 2};
    p.notes = "First try.\nSecond line.";
    p.blobs["target/original.png"] = std::string("\x89PNG\r\n\x1a\n\0\0binary", 16);
    p.revisions.push_back({"rev-1", "", "2026-12-06T00:00:00Z", "first", p.designSnapshot(), json::object()});
    return p;
}

json ok(const json& reply)
{
    EXPECT_TRUE(reply.value("ok", false)) << reply.dump();
    return reply.value("result", json());
}

std::string errorCode(const json& reply)
{
    EXPECT_FALSE(reply.value("ok", true)) << reply.dump();
    return reply.contains("error") ? reply["error"].value("code", std::string()) : std::string();
}

void writeFile(const fs::path& path, const std::string& bytes)
{
    std::ofstream out(path, std::ios::binary);
    out << bytes;
}

// A catalogue with one example ready to open and one in preparation.
void writeCatalog(const fs::path& root)
{
    LumaProject example = sampleProject();
    example.info.name = "Original example";
    ASSERT_TRUE(saveLumaFolder(example, root / "light-text"));
    writeFile(root / "catalog.json", json{{"format", "lumaforge-example-catalog"},
                                          {"version", 1},
                                          {"examples",
                                           {{{"id", "light-text"},
                                             {"name", "Light Text"},
                                             {"category", "Text"},
                                             {"description", "Sunlight writes a word."},
                                             {"difficulty", "Beginner"},
                                             {"light", "Sunlight"},
                                             {"opticalType", "Refractive"},
                                             {"learn", {"refraction"}},
                                             {"folder", "light-text"}},
                                            {{"id", "caustic-cube"},
                                             {"name", "Caustic Cube"},
                                             {"status", "in-preparation"},
                                             {"statusNote", "Arrives with the advanced functions."}}}}}
                                         .dump(2));
}

}  // namespace

TEST(LumaProjectPackage, RoundTripsThroughThePackageAndTheFolder)
{
    TempFolder tmp;
    const LumaProject p = sampleProject();
    ASSERT_TRUE(saveLumaPackage(p, tmp.path / "sample.lumaforge"));
    ASSERT_TRUE(saveLumaFolder(p, tmp.path / "sample-folder"));
    for (const fs::path& where : {tmp.path / "sample.lumaforge", tmp.path / "sample-folder"}) {
        auto loaded = loadLumaProject(where);
        ASSERT_TRUE(loaded) << where << ": " << loaded.message();
        const LumaProject& q = loaded.value().project;
        EXPECT_EQ(toDocument(q), toDocument(p)) << where;
        EXPECT_EQ(q.notes, p.notes);
        EXPECT_EQ(q.blobs, p.blobs);
        EXPECT_EQ(q.confirmed, p.confirmed);
        EXPECT_TRUE(loaded.value().notes.empty());
    }
}

TEST(LumaProjectPackage, PackageIsAStandardZipWithTheDocumentAndItsFiles)
{
    TempFolder tmp;
    const LumaProject p = sampleProject();
    ASSERT_TRUE(saveLumaPackage(p, tmp.path / "sample.lumaforge"));
    auto entries = resonant::archive::readZipFile(tmp.path / "sample.lumaforge");
    ASSERT_TRUE(entries) << entries.message();
    std::set<std::string> names;
    for (const auto& e : entries.value())
        names.insert(e.name);
    EXPECT_TRUE(names.count("lumaforge.json"));
    EXPECT_TRUE(names.count("notes.md"));
    EXPECT_TRUE(names.count("target/original.png"));
    const json document = json::parse(entries.value().front().name == "lumaforge.json" ? entries.value().front().data : std::string("{}"));
    EXPECT_EQ(document.value("format", std::string()), kProjectFormat);
    EXPECT_EQ(document.value("schemaVersion", 0), kProjectSchemaVersion);
    EXPECT_EQ(document["software"].value("opticalSceneFormat", std::string()), "resonant.optical-scene v1");
    ASSERT_EQ(document["files"].size(), 1u);
    EXPECT_EQ(document["files"][0].value("sha256", std::string()).size(), 64u);
}

TEST(LumaProjectPackage, CorruptForeignOrNewerProjectsAreRefused)
{
    TempFolder tmp;
    const LumaProject p = sampleProject();
    std::vector<resonant::archive::ZipEntry> entries;
    for (const auto& [name, data] : packageEntries(p))
        entries.push_back({name, data});

    // A file changed after saving: its SHA-256 no longer matches.
    auto changed = entries;
    for (auto& e : changed)
        if (e.name == "target/original.png")
            e.data[3] ^= 0x01;
    ASSERT_TRUE(resonant::archive::writeZipFile(tmp.path / "changed.lumaforge", changed));
    auto r1 = loadLumaProject(tmp.path / "changed.lumaforge");
    ASSERT_FALSE(r1);
    EXPECT_NE(r1.message().find("target/original.png"), std::string::npos) << r1.message();

    // A listed file missing.
    std::vector<resonant::archive::ZipEntry> missing;
    for (const auto& e : entries)
        if (e.name != "target/original.png")
            missing.push_back(e);
    ASSERT_TRUE(resonant::archive::writeZipFile(tmp.path / "missing.lumaforge", missing));
    EXPECT_FALSE(loadLumaProject(tmp.path / "missing.lumaforge"));

    // Another format, and a newer version than this LumaForge reads.
    json document = toDocument(p);
    document["format"] = "something-else";
    auto r2 = loadLumaDocument(document, p.blobs, lumaMigrationSteps(), kProjectSchemaVersion);
    EXPECT_FALSE(r2);
    document = toDocument(p);
    document["schemaVersion"] = kProjectSchemaVersion + 1;
    auto r3 = loadLumaDocument(document, p.blobs, lumaMigrationSteps(), kProjectSchemaVersion);
    ASSERT_FALSE(r3);
    EXPECT_NE(r3.message().find("newer"), std::string::npos) << r3.message();

    // Not a project at all.
    writeFile(tmp.path / "random.lumaforge", "this is not a zip archive");
    EXPECT_FALSE(loadLumaProject(tmp.path / "random.lumaforge"));
    EXPECT_FALSE(loadLumaProject(tmp.path / "does-not-exist.lumaforge"));
}

TEST(LumaProjectPackage, InvalidSettingsAreRefusedWithAReason)
{
    EXPECT_FALSE(targetFromJson({{"kind", "hologram"}}));
    EXPECT_FALSE(targetFromJson({{"mode", "colour"}}));
    EXPECT_FALSE(targetFromJson({{"width", -0.1}}));
    EXPECT_FALSE(lightFromJson({{"preset", "candle"}}));
    EXPECT_FALSE(projectionFromJson({{"distance", 0.0}}));
    EXPECT_FALSE(projectionFromJson({{"size", 5000.0}}));
    EXPECT_FALSE(designFromJson({{"material", "unobtainium"}}));
    EXPECT_FALSE(designFromJson({{"quality", "ultra"}}));
    EXPECT_FALSE(fabricationFromJson({{"workflow", "laser-cut"}}));
    auto good = projectionFromJson({{"distance", 2.5}}, ProjectionSettings{});
    ASSERT_TRUE(good);
    EXPECT_DOUBLE_EQ(good.value().distance, 2.5);
    EXPECT_DOUBLE_EQ(good.value().size, ProjectionSettings{}.size);  // unchanged fields keep the base
}

TEST(LumaChoices, MaterialsComeFromTheOpticalEnginesCatalogue)
{
    std::set<std::string> engine;
    for (const auto& m : resonant::optics::referenceOpticalMaterials())
        engine.insert(m.id);
    const auto& materials = materialChoices();
    ASSERT_FALSE(materials.empty());
    for (const Choice& c : materials) {
        if (c.id == kCustomMaterial)  // your own material: a constant engine medium (phase 7)
            continue;
        EXPECT_TRUE(engine.count(c.id)) << c.id << " is not in the engine's catalogue";
        EXPECT_FALSE(c.detail.empty()) << c.id;
        EXPECT_TRUE(c.group == "transparent" || c.group == "reflective") << c.id;
    }
    const Choice* pmma = findChoice(materials, "pmma");
    ASSERT_NE(pmma, nullptr);
    EXPECT_NE(pmma->detail.find("550 nm"), std::string::npos) << pmma->detail;
    EXPECT_EQ(findChoice(materials, "air"), nullptr) << "a gas is not a material to make an optic from";
    const Choice* own = findChoice(materials, kCustomMaterial);
    ASSERT_NE(own, nullptr);
    EXPECT_EQ(own->group, "transparent");
}

TEST(LumaChoices, QualityLevelsUseTheEnginesFidelityPresets)
{
    EXPECT_EQ(fidelityOfQuality("preview"), "preview");
    EXPECT_EQ(fidelityOfQuality("design"), "standard");
    EXPECT_EQ(fidelityOfQuality("validation"), "high");
    for (const std::string& q : qualityLevels())
        EXPECT_NE(findChoice(qualityChoices(), q), nullptr) << q;
    const json all = choicesJson();
    for (const char* key : {"light", "projection", "architecture", "goal", "quality", "pattern", "fabrication", "material", "targetKind"})
        EXPECT_TRUE(all.contains(key) && !all[key].empty()) << key;
}

TEST(LumaWorkflow, StagesUnlockInOrderAndOnlyACurrentValidatedDesignCompletesStepFive)
{
    LumaProject p = LumaProject::create();
    WorkflowStatus s = evaluateWorkflow(p);
    EXPECT_EQ(s.current, 1);
    EXPECT_TRUE(s.stages[0].available);
    EXPECT_FALSE(s.stages[1].available);
    EXPECT_EQ(s.stages[1].state, "locked");
    EXPECT_NE(s.nextStep.find("type a word"), std::string::npos) << s.nextStep;

    p.confirmed.insert(1);  // confirmed but empty: still incomplete
    EXPECT_EQ(evaluateWorkflow(p).current, 1);
    p.target.kind = "text";
    p.target.text = "LUMA";
    s = evaluateWorkflow(p);
    EXPECT_EQ(s.current, 2);
    EXPECT_EQ(s.stages[0].state, "complete");
    EXPECT_NE(s.stages[0].summary.find("LUMA"), std::string::npos);
    p.confirmed.insert({2, 3, 4});
    s = evaluateWorkflow(p);
    EXPECT_EQ(s.current, 5);
    EXPECT_FALSE(s.stages[4].complete);
    EXPECT_TRUE(designCalculationAvailable());  // REQ-CHAT-20261206-016
    EXPECT_EQ(s.nextStep, "Calculate the optical design.");
    // Step 5 is complete with a validated design of the configuration as it is (LumaDesign
    // records the hash of what it was calculated from); a changed configuration reopens it.
    p.history.push_back({{"kind", "design"}, {"id", "design-1"}, {"validated", true}, {"inputHash", designInputHash(p)}});
    s = evaluateWorkflow(p);
    EXPECT_TRUE(s.stages[4].complete);
    EXPECT_EQ(s.current, 6);
    p.target.text = "LUMEN";
    s = evaluateWorkflow(p);
    EXPECT_FALSE(s.stages[4].complete);
    EXPECT_NE(s.stages[4].summary.find("changed"), std::string::npos) << s.stages[4].summary;
    p.target.text = "LUMA";
    p.design.quality = "validation";  // the quality is not part of what the design was made from
    EXPECT_TRUE(evaluateWorkflow(p).stages[4].complete);
    p.history.clear();
    s = evaluateWorkflow(p);
    // Step 6 opens with the configuration: it can make the unshaped blank until a design exists
    // (REQ-CHAT-20261206-017); it is complete only with an export of a designed optic.
    EXPECT_TRUE(s.stages[5].available);
    EXPECT_EQ(s.stages[5].state, "open");
    EXPECT_FALSE(s.stages[5].complete);
    const json j = s.toJson();
    EXPECT_EQ(j["stages"].size(), 6u);
    EXPECT_EQ(j["stages"][0].value("id", std::string()), "target");
}

TEST(LumaWorkflow, TheRecommendationFollowsTheConfigurationAndSaysWhy)
{
    LumaProject p = LumaProject::create();
    Recommendation r = recommendArchitecture(p);
    EXPECT_EQ(r.architecture, "single-freeform");
    EXPECT_NE(r.why.summary.find("We selected"), std::string::npos);
    EXPECT_FALSE(r.why.detail.empty());
    p.target.mode = "grayscale";
    r = recommendArchitecture(p);
    bool mentionsGrayscale = false;
    for (const std::string& b : r.why.basis)
        mentionsGrayscale |= b.find("grayscale") != std::string::npos;
    EXPECT_TRUE(mentionsGrayscale);
    p.projection.preset = "reflective";
    EXPECT_EQ(recommendArchitecture(p).architecture, "reflective");
}

TEST(LumaWorkflow, NotesExplainWhatTheConfigurationMeans)
{
    auto mentions = [](const std::vector<Explanation>& notes, const std::string& word) {
        for (const Explanation& e : notes)
            if (e.summary.find(word) != std::string::npos)
                return true;
        return false;
    };
    LumaProject p = LumaProject::create();
    p.light.preset = "sunlight";
    p.projection.distance = 10.0;
    p.projection.size = 0.2;
    auto notes = configurationNotes(p);
    EXPECT_TRUE(mentions(notes, "blurred")) << "93 mm of blur on a 200 mm image must be stated";
    p.projection.distance = 0.3;
    EXPECT_FALSE(mentions(configurationNotes(p), "blurred"));
    p.light.preset = "flashlight";
    EXPECT_TRUE(mentions(configurationNotes(p), "contrast"));
    p.light.preset = "laser";
    EXPECT_TRUE(mentions(configurationNotes(p), "diffraction"));
    p.target.mode = "grayscale";
    EXPECT_TRUE(mentions(configurationNotes(p), "brighter"));
    p.projection.preset = "reflective";
    EXPECT_TRUE(mentions(configurationNotes(p), "reflective material"));
}

TEST(LumaService, OperationsWorkThroughJsonAndRefuseWhatIsWrong)
{
    TempFolder tmp;
    LumaForgeService service;
    EXPECT_EQ(errorCode(service.call("project.get")), "failed-precondition");
    EXPECT_EQ(errorCode(service.call("no.such.operation")), "not-found");
    EXPECT_EQ(errorCode(service.call("project.new", json::array())), "invalid-argument");

    const json described = ok(service.call("service.describe"));
    EXPECT_EQ(described.value("name", std::string()), "LumaForge");
    EXPECT_EQ(described["operations"].size(), LumaForgeService::operations().size());

    ok(service.call("project.new", {{"name", "Window light"}}));
    EXPECT_EQ(service.project().info.name, "Window light");
    EXPECT_FALSE(service.modified());
    EXPECT_EQ(errorCode(service.call("workflow.confirm", {{"stage", 2}})), "failed-precondition");
    EXPECT_EQ(errorCode(service.call("workflow.confirm", {{"stage", 1}})), "failed-precondition") << "an empty target";
    EXPECT_EQ(errorCode(service.call("workflow.update", {{"stage", 1}, {"settings", {{"kind", "hologram"}}}})), "invalid-argument");
    EXPECT_EQ(errorCode(service.call("workflow.update", {{"stage", 9}})), "invalid-argument");
    ok(service.call("workflow.update", {{"stage", "target"}, {"settings", {{"kind", "text"}, {"text", "SUN"}}}}));
    EXPECT_TRUE(service.modified());
    json status = ok(service.call("workflow.confirm", {{"stage", 1}}));
    EXPECT_EQ(status.value("current", 0), 2);
    ok(service.call("workflow.update", {{"stage", 3}, {"settings", {{"distance", 0.5}}}}));
    EXPECT_DOUBLE_EQ(service.project().projection.distance, 0.5);
    EXPECT_EQ(errorCode(service.call("workflow.confirm", {{"stage", 5}})), "failed-precondition");
    status = ok(service.call("workflow.status"));
    EXPECT_EQ(status["recommendation"].value("architecture", std::string()), "single-freeform");
    EXPECT_TRUE(status["notes"].is_array());

    EXPECT_EQ(errorCode(service.call("project.save")), "failed-precondition") << "never saved: a path is needed";
    const std::string file = (tmp.path / "window.lumaforge").string();
    ok(service.call("project.save", {{"path", file}}));
    EXPECT_FALSE(service.modified());
    const std::string id = service.project().info.id;

    ok(service.call("project.setNotes", {{"text", "measured 12 cm"}}));
    ok(service.call("project.rename", {{"name", "Renamed"}}));
    EXPECT_EQ(errorCode(service.call("project.rename", {{"name", "  "}})), "invalid-argument");
    ok(service.call("project.save"));
    ok(service.call("project.close"));
    EXPECT_FALSE(service.hasProject());
    ok(service.call("project.open", {{"path", file}}));
    EXPECT_EQ(service.project().info.id, id);
    EXPECT_EQ(service.project().info.name, "Renamed");
    EXPECT_EQ(service.project().notes, "measured 12 cm");
    EXPECT_EQ(service.project().target.text, "SUN");
    const json got = ok(service.call("project.get"));
    EXPECT_FALSE(got.value("modified", true));
    EXPECT_EQ(got["document"]["project"].value("id", std::string()), id);

    const json copy = ok(service.call("project.duplicate"));
    EXPECT_NE(copy.value("id", std::string()), id);
    EXPECT_EQ(copy.value("origin", std::string()), "duplicate:" + id);
    EXPECT_TRUE(service.path().empty()) << "a duplicate is saved somewhere new";
    EXPECT_EQ(errorCode(service.call("project.open", {{"path", (tmp.path / "nope.lumaforge").string()}})), "io");
    EXPECT_TRUE(service.hasProject()) << "a failed open keeps the open project";
}

TEST(LumaService, RevisionsAreRecordedComparedAndRestored)
{
    LumaForgeService service;
    ok(service.call("project.new"));
    ok(service.call("workflow.update", {{"stage", 1}, {"settings", {{"kind", "pattern"}, {"pattern", "ring"}}}}));
    const json first = ok(service.call("revisions.create", {{"summary", "a ring"}}));
    EXPECT_EQ(first.value("id", std::string()), "rev-1");
    ok(service.call("workflow.update", {{"stage", 2}, {"settings", {{"preset", "laser"}}}}));
    const json second = ok(service.call("revisions.create", {{"summary", "laser"}}));
    EXPECT_EQ(second.value("parent", std::string()), "rev-1");
    EXPECT_EQ(ok(service.call("revisions.list")).size(), 2u);

    const json diff = ok(service.call("revisions.compare", {{"from", "rev-1"}, {"to", "rev-2"}}));
    ASSERT_EQ(diff["differences"].size(), 1u) << diff.dump();
    EXPECT_EQ(diff["differences"][0].value("path", std::string()), "light.preset");
    EXPECT_EQ(diff["differences"][0].value("to", std::string()), "laser");
    EXPECT_TRUE(ok(service.call("revisions.compare", {{"from", "rev-2"}}))["differences"].empty());

    ok(service.call("revisions.revert", {{"id", "rev-1"}}));
    EXPECT_EQ(service.project().light.preset, "sunlight");
    EXPECT_EQ(service.project().target.pattern, "ring");
    EXPECT_EQ(errorCode(service.call("revisions.revert", {{"id", "rev-9"}})), "not-found");
}

TEST(LumaService, AnImportedImageIsKeptInTheProject)
{
    TempFolder tmp;
    LumaForgeService service;
    ok(service.call("project.new"));
    // A file the engine cannot decode is refused when it is imported, not when it is designed.
    writeFile(tmp.path / "Broken.png", std::string("\x89PNG\r\n\x1a\nnot-really-a-picture", 28));
    EXPECT_EQ(errorCode(service.call("target.importImage", {{"path", (tmp.path / "Broken.png").string()}})), "invalid-argument");
    writeFile(tmp.path / "anim.gif", "GIF89a");
    EXPECT_EQ(errorCode(service.call("target.importImage", {{"path", (tmp.path / "anim.gif").string()}})), "invalid-argument");
    // A real 40 x 20 picture, written by the engine.
    resonant::optics::Raster picture(40, 20, 0.0);
    for (int j = 5; j < 15; ++j)
        for (int i = 10; i < 30; ++i)
            picture.at(i, j) = 1.0;
    ASSERT_TRUE(resonant::optics::writeGrayPng((tmp.path / "Logo.PNG").string(), picture, 1.0));
    std::ifstream in(tmp.path / "Logo.PNG", std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const json r = ok(service.call("target.importImage", {{"path", (tmp.path / "Logo.PNG").string()}}));
    EXPECT_EQ(r.value("image", std::string()), "target/original.png");
    EXPECT_EQ(service.project().target.kind, "image");
    EXPECT_EQ(service.project().target.imageName, "Logo.PNG");
    // The target takes the picture's proportions at the projected image's width.
    EXPECT_DOUBLE_EQ(service.project().target.width, service.project().projection.size);
    EXPECT_NEAR(service.project().target.height, 0.5 * service.project().projection.size, 1e-12);
    ok(service.call("project.save", {{"path", (tmp.path / "img.lumaforge").string()}}));
    auto loaded = loadLumaProject(tmp.path / "img.lumaforge");
    ASSERT_TRUE(loaded) << loaded.message();
    EXPECT_EQ(loaded.value().project.blobs.at("target/original.png"), bytes);
    EXPECT_TRUE(loaded.value().project.target.hasContent());
}

TEST(LumaExamples, TheCatalogueOpensUntitledCopiesAndProtectsTheOriginals)
{
    TempFolder tmp;
    writeCatalog(tmp.path);
    auto catalog = loadExampleCatalog(tmp.path);
    ASSERT_TRUE(catalog) << catalog.message();
    ASSERT_EQ(catalog.value().entries.size(), 2u);
    EXPECT_TRUE(catalog.value().find("light-text")->available());
    EXPECT_FALSE(catalog.value().find("caustic-cube")->available());

    LumaForgeService service(tmp.path);
    EXPECT_EQ(ok(service.call("examples.list")).size(), 2u);
    const json opened = ok(service.call("examples.open", {{"id", "light-text"}}));
    EXPECT_EQ(opened.value("origin", std::string()), "example:light-text");
    EXPECT_EQ(service.project().info.name, "Light Text");
    EXPECT_TRUE(service.path().empty()) << "an example opens as an untitled copy";
    auto original = loadLumaProject(tmp.path / "light-text");
    ASSERT_TRUE(original);
    EXPECT_NE(original.value().project.info.id, service.project().info.id);
    EXPECT_EQ(errorCode(service.call("examples.open", {{"id", "caustic-cube"}})), "failed-precondition");
    // Opened by its path, an example is still a copy: saving never writes into the library.
    ok(service.call("project.open", {{"path", (tmp.path / "light-text").string()}}));
    EXPECT_TRUE(service.path().empty());
    EXPECT_EQ(service.project().info.origin, "example:light-text");
    EXPECT_NE(service.project().info.id, original.value().project.info.id);
    EXPECT_EQ(errorCode(service.call("project.save")), "failed-precondition");
    EXPECT_EQ(errorCode(service.call("examples.open", {{"id", "unknown"}})), "not-found");

    // A broken catalogue is refused, not half-read.
    writeFile(tmp.path / "catalog.json",
              json{{"format", "lumaforge-example-catalog"}, {"examples", {{{"id", "a"}, {"name", "A"}, {"folder", "missing"}}}}}.dump());
    EXPECT_FALSE(loadExampleCatalog(tmp.path));
    writeFile(tmp.path / "catalog.json",
              json{{"format", "lumaforge-example-catalog"},
                   {"examples", {{{"id", "a"}, {"name", "A"}, {"status", "in-preparation"}}, {{"id", "a"}, {"name", "B"}, {"status", "in-preparation"}}}}}
                  .dump());
    EXPECT_FALSE(loadExampleCatalog(tmp.path));
    EXPECT_FALSE(loadExampleCatalog(tmp.path / "nowhere"));
}

TEST(LumaExamples, TheInstalledLibraryLoadsAndEveryReadyExampleOpens)
{
    const fs::path root = fs::path(LUMAFORGE_SOURCE_DIR) / "examples" / "lumaforge";
    auto catalog = loadExampleCatalog(root);
    ASSERT_TRUE(catalog) << catalog.message();
    EXPECT_GE(catalog.value().entries.size(), 8u) << "the library lists the eight planned examples";
    int ready = 0;
    for (const ExampleEntry& e : catalog.value().entries) {
        EXPECT_FALSE(e.description.empty()) << e.id;
        if (!e.available())
            continue;
        ++ready;
        auto copy = openExampleCopy(catalog.value(), e.id);
        ASSERT_TRUE(copy) << e.id << ": " << copy.message();
        EXPECT_TRUE(copy.value().project.target.hasContent()) << e.id;
        EXPECT_GE(evaluateWorkflow(copy.value().project).current, 2) << e.id;
    }
    EXPECT_GE(ready, 7) << "the starter, the five required examples and the eighth (REQ-CHAT-20261206-018)";
}

TEST(LumaPreferencesModel, InvalidValuesKeepTheDefaultsAndNewDesignsUseThem)
{
    std::vector<std::string> notes;
    const LumaPreferences p = LumaPreferences::fromJson(
        {{"theme", "purple"}, {"units", "cm"}, {"defaultLight", "laser"}, {"defaultMaterial", "unobtainium"}, {"defaultDistance", -3.0}, {"recentLimit", 500}},
        &notes);
    EXPECT_EQ(p.theme, "dark");
    EXPECT_EQ(p.units, "cm");
    EXPECT_EQ(p.defaultLight, "laser");
    EXPECT_EQ(p.defaultMaterial, "pmma");
    EXPECT_DOUBLE_EQ(p.defaultDistance, 1.0);
    EXPECT_EQ(p.recentLimit, 50);
    EXPECT_EQ(notes.size(), 3u);
    EXPECT_EQ(LumaPreferences::fromJson(p.toJson()).toJson(), p.toJson());

    LumaForgeService service;
    service.setPreferences(p);
    ok(service.call("project.new"));
    EXPECT_EQ(service.project().light.preset, "laser");
    EXPECT_EQ(formatLength(0.25, "mm"), "250 mm");
    EXPECT_EQ(formatLength(0.25, "cm"), "25 cm");
    EXPECT_EQ(formatLength(0.25, "m"), "0.25 m");
}

TEST(LumaCapabilities, TheMatrixStatesWhatIsNotModelled)
{
    std::set<std::string> future, modelled;
    for (const PhysicsCapability& c : physicsCapabilities()) {
        EXPECT_TRUE(c.status == "modelled" || c.status == "metadata" || c.status == "future") << c.capability;
        (c.status == "future" ? future : modelled).insert(c.capability);
    }
    // Diffraction and interference are computed for diffractive elements (REQ-CHAT-20261206-022);
    // partial coherence, structural colour and hybrid optics since REQ-CHAT-20261206-026.
    EXPECT_TRUE(modelled.count("Diffraction"));
    EXPECT_TRUE(modelled.count("Interference"));
    EXPECT_TRUE(modelled.count("Coherence effects"));
    EXPECT_TRUE(modelled.count("Structural colour"));
    EXPECT_TRUE(modelled.count("Hybrid optics"));
    EXPECT_TRUE(future.count("Thermal effects"));
    EXPECT_TRUE(modelled.count("Refraction"));
    EXPECT_NE(physicsStatement().find("not calculated"), std::string::npos);
    LumaForgeService service;
    const json c = ok(service.call("capabilities.get"));
    EXPECT_TRUE(c.value("designCalculation", false));
    EXPECT_TRUE(modelled.count("Inverse design"));
    EXPECT_EQ(c["physics"].size(), physicsCapabilities().size());
}
