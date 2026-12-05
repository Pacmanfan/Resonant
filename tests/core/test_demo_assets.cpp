// Demonstration assets and the catalog (REQ-CHAT-20261128-055, RES-DEMO-010, ADR-000320): an asset
// record lists each kept file with its kind, provenance, source and SHA-256 and is refused when it
// does not; a folder is checked against its record (a changed, missing or unlisted file is
// reported); a run's scientific result summary keeps what its calculating steps recorded and where
// it comes from, and never a machine path; the calculations of a sequence are read from its steps;
// the inventory lists the eight kinds of asset with their provenance; every bundled demonstration
// has a preview, a thumbnail and a result summary from a recorded run; the catalog in
// docs/demos/DEMO_CATALOG.md is the one generated from the repository now.
#include "demo/Assets.h"
#include "demo/Demo.h"

#include <gtest/gtest.h>

#include <unistd.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

using namespace resonant::demo;
using json = nlohmann::json;
namespace fs = std::filesystem;

namespace {

const fs::path kSource = RESONANT_SOURCE_DIR;

// SHA-256 of the three bytes "abc" (FIPS 180-2, appendix B.1).
const char* kAbcSha256 = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";

std::string readText(const fs::path& file)
{
    std::ifstream in(file, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}

void writeText(const fs::path& file, const std::string& text)
{
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary | std::ios::trunc) << text;
}

struct Scratch {
    fs::path path;
    explicit Scratch(const std::string& name)
        : path(fs::temp_directory_path() / ("resonant-demo-assets-" + name + "-" + std::to_string(::getpid())))
    {
        fs::remove_all(path);
        fs::create_directories(path);
    }
    ~Scratch() { fs::remove_all(path); }
};

json fileEntry(const std::string& file, const std::string& kind, const std::string& provenance, const std::string& derivedFrom = std::string())
{
    json f = {{"file", file}, {"kind", kind}, {"provenance", provenance}, {"source", "made for the test"}, {"sha256", kAbcSha256}, {"bytes", 3}};
    if (!derivedFrom.empty())
        f["derivedFrom"] = derivedFrom;
    return f;
}

json recordJson()
{
    return {{"format", kAssetsFormat},
            {"version", 1},
            {"demonstration", "demo-x"},
            {"preview", {{"step", "field"}}},
            {"run", {{"startedUtc", "2026-12-04T12:00:00Z"}, {"profileVersion", "1"}, {"status", "completed"}}},
            {"command", "resonant --run-demo demo-x --demo-assets demos/assets --demo-preview-step field"},
            {"files", json::array({fileEntry("preview.png", "preview", "captured"), fileEntry("thumbnail.png", "thumbnail", "derived", "preview.png"),
                                   fileEntry("results.json", "result-summary", "computed")})}};
}

// The width and height a PNG file states in its IHDR chunk (bytes 16..23, big-endian).
std::pair<int, int> pngSize(const fs::path& file)
{
    const std::string bytes = readText(file);
    if (bytes.size() < 24 || bytes.compare(1, 3, "PNG") != 0 || bytes.compare(12, 4, "IHDR") != 0)
        return {0, 0};
    const auto be32 = [&](std::size_t at) {
        std::uint32_t v = 0;
        for (std::size_t k = 0; k < 4; ++k)
            v = (v << 8) | static_cast<unsigned char>(bytes[at + k]);
        return static_cast<int>(v);
    };
    return {be32(16), be32(20)};
}

}  // namespace

TEST(DemoAssets, ARecordListsEachFileWithItsProvenanceAndIsRefusedWhenIncomplete)
{
    auto record = assetRecordFromJson(recordJson());
    ASSERT_TRUE(record.ok()) << record.message();
    EXPECT_EQ(record.value().demonstration, "demo-x");
    EXPECT_EQ(record.value().previewStep, "field");
    ASSERT_EQ(record.value().files.size(), 3u);
    ASSERT_NE(record.value().find("thumbnail"), nullptr);
    EXPECT_EQ(record.value().find("thumbnail")->derivedFrom, "preview.png");
    // Written and read back unchanged.
    auto again = assetRecordFromJson(toJson(record.value()));
    ASSERT_TRUE(again.ok()) << again.message();
    EXPECT_EQ(toJson(again.value()), toJson(record.value()));

    const auto refused = [](json j, const std::string& why) {
        auto r = assetRecordFromJson(j);
        EXPECT_FALSE(r.ok()) << why;
        if (!r.ok()) {
            EXPECT_NE(r.message().find(why), std::string::npos) << r.message();
        }
    };
    json j = recordJson();
    j["format"] = "resonant.demo-profile";
    refused(j, "not a demonstration asset record");
    j = recordJson();
    j["version"] = 2;
    refused(j, "version 2 is not supported");
    j = recordJson();
    j["files"][0]["kind"] = "poster";
    refused(j, "unknown kind 'poster'");
    j = recordJson();
    j["files"][0]["provenance"] = "found";
    refused(j, "unknown provenance 'found'");
    j = recordJson();
    j["files"][0]["source"] = "";
    refused(j, "does not say how it was made");
    j = recordJson();
    j["files"][0]["file"] = "../preview.png";
    refused(j, "a plain name");
    j = recordJson();
    j["files"][1]["derivedFrom"] = "poster.png";
    refused(j, "derived from a file listed before it");
    j = recordJson();
    j["files"][2]["sha256"] = "";
    refused(j, "has no SHA-256");
    j = recordJson();
    j["files"][1]["file"] = "preview.png";
    refused(j, "listed twice");
    j = recordJson();
    j["run"].erase("startedUtc");
    refused(j, "name the run they come from");
    j = recordJson();
    j.erase("preview");
    refused(j, "names the step it was captured after");
}

TEST(DemoAssets, AFolderIsCheckedAgainstItsRecord)
{
    Scratch scratch("folder");
    for (const char* name : {"preview.png", "thumbnail.png", "results.json"})
        writeText(scratch.path / name, "abc");
    const AssetRecord record = assetRecordFromJson(recordJson()).take();
    EXPECT_TRUE(checkAssetFolder(record, scratch.path).empty());

    writeText(scratch.path / "results.json", "abd");  // same size, other content
    writeText(scratch.path / "notes.txt", "who made this?");
    fs::remove(scratch.path / "thumbnail.png");
    writeText(scratch.path / "preview.png", "abcd");
    const std::vector<std::string> problems = checkAssetFolder(record, scratch.path);
    const auto reported = [&](const std::string& text) {
        return std::any_of(problems.begin(), problems.end(), [&](const std::string& p) { return p.find(text) != std::string::npos; });
    };
    EXPECT_EQ(problems.size(), 4u);
    EXPECT_TRUE(reported("demo-x/results.json is not the file assets.json lists (its SHA-256 differs)"));
    EXPECT_TRUE(reported("demo-x/preview.png is not the file assets.json lists (its size differs)"));
    EXPECT_TRUE(reported("demo-x/thumbnail.png is listed in assets.json but missing"));
    EXPECT_TRUE(reported("demo-x/notes.txt has no identifiable provenance"));
}

TEST(DemoAssets, AResultSummaryKeepsWhatTheRunComputedAndWhereItComesFrom)
{
    DemoProfile profile;
    profile.id = "demo-x";
    profile.name = "X. A test";
    profile.profileVersion = "3";
    profile.datasets.push_back({"examples/experiments/rlc_antenna_and_line.s2p", "", "synthetic", "", "", true});
    DemoRun run;
    run.profileId = "demo-x";
    run.sequenceId = "demo-x";
    run.sequenceVersion = "2";
    run.applicationVersion = "9.9.9";
    run.projectFile = "/home/someone/projects/x.resonant";  // a machine path is never kept
    run.projectSha256 = std::string(64, 'a');
    run.startedUtc = "2026-12-04T12:00:00Z";
    run.finishedUtc = "2026-12-04T12:00:09Z";
    run.status = "completed";
    run.mode = "unattended";
    json longList = json::array();
    for (int k = 0; k < 17; ++k)
        longList.push_back(k);
    StepRun modal;
    modal.id = "modal";
    modal.action = "run";
    modal.provenance = "computed";
    modal.result = {{"frequenciesHz", {16.33, 98.0, 102.4}}, {"what", "mechanics.modal"}, {"maxPa", 12.5}, {"samples", longList},
                    {"checked", {{"minModes", 3}}}, {"status", "Mechanical analysis finished"}, {"flag", true}, {"solverSeconds", 0.25}};
    StepRun camera;
    camera.id = "orbit";
    camera.action = "camera";
    camera.result = {{"seconds", 4.0}};
    StepRun quiet;
    quiet.id = "promote";
    quiet.action = "promote";
    quiet.result = {{"candidate", "C1"}};  // nothing a summary keeps
    run.steps = {modal, camera, quiet};
    run.exports.push_back({"export", "/home/someone/run/field.json", "ResultsService/ListResults", std::string(64, 'b'), 42});
    run.screenshots = {"shot.png"};
    run.verification = json::array({{{"id", "first-mode"},
                                     {"criterion", {{"description", "the first mode"}, {"unit", "Hz"}}},
                                     {"value", 16.33},
                                     {"passed", true},
                                     {"message", "16.33 Hz within [15.84, 16.82] Hz"}}});

    const json s = scientificResultSummary(run, &profile);
    EXPECT_EQ(s["format"], kResultSummaryFormat);
    EXPECT_EQ(s["demonstration"], "demo-x");
    EXPECT_EQ(s["name"], "X. A test");
    EXPECT_EQ(s["run"]["profileVersion"], "3");
    EXPECT_EQ(s["run"]["applicationVersion"], "9.9.9");
    EXPECT_EQ(s["run"]["project"], "x.resonant");
    EXPECT_EQ(s["run"]["status"], "completed");
    EXPECT_EQ(s["datasets"][0]["origin"], "synthetic");
    ASSERT_EQ(s["verification"].size(), 1u);
    EXPECT_EQ(s["verification"][0]["value"], 16.33);
    EXPECT_EQ(s["verification"][0]["unit"], "Hz");
    EXPECT_TRUE(s["verification"][0]["passed"].get<bool>());
    // Only the calculating step with something to keep: its numbers and its status, not the camera's.
    ASSERT_EQ(s["steps"].size(), 1u);
    const json& step = s["steps"][0];
    EXPECT_EQ(step["id"], "modal");
    EXPECT_EQ(step["what"], "mechanics.modal");
    EXPECT_EQ(step["provenance"], "computed");
    EXPECT_EQ(step["text"], "Mechanical analysis finished");
    EXPECT_EQ(step["numbers"]["maxPa"], 12.5);
    EXPECT_EQ(step["numbers"]["frequenciesHz"], json::array({16.33, 98.0, 102.4}));
    EXPECT_FALSE(step["numbers"].contains("samples"));  // 17 values: the run manifest keeps them
    EXPECT_FALSE(step["numbers"].contains("checked"));
    EXPECT_FALSE(step["numbers"].contains("flag"));
    EXPECT_FALSE(step["numbers"].contains("solverSeconds"));  // a machine measurement, not a result
    ASSERT_EQ(s["exports"].size(), 1u);
    EXPECT_EQ(s["exports"][0]["file"], "field.json");
    EXPECT_EQ(s["screenshots"], json::array({"shot.png"}));
    EXPECT_EQ(s.dump().find("/home/"), std::string::npos);
}

TEST(DemoAssets, TheCalculationsOfASequenceAreReadFromItsSteps)
{
    auto seq = sequenceFromJson({{"format", kSequenceFormat},
                                 {"version", 1},
                                 {"id", "calc"},
                                 {"steps", json::array({{{"id", "a"}, {"action", "run"}, {"params", {{"what", "acoustics.field"}}}},
                                                        {{"id", "b"}, {"action", "camera"}, {"params", {{"preset", "front"}}}},
                                                        {{"id", "c"}, {"action", "python"}, {"params", {{"code", "pass"}}}},
                                                        {{"id", "d"}, {"action", "run"}, {"params", {{"what", "acoustics.field"}}}},
                                                        {{"id", "e"}, {"action", "animate"}, {"params", {{"op", "prepare"}}}},
                                                        {{"id", "f"}, {"action", "animate"}, {"params", {{"op", "play"}}}},
                                                        {{"id", "g"}, {"action", "bell"}, {"params", {{"op", "prepare"}}}},
                                                        {{"id", "h"}, {"action", "pendulum"}, {"params", {{"op", "prepare"}}}},
                                                        {{"id", "i"}, {"action", "experiment-data"}, {"params", {{"op", "compare"}, {"experiment", "ex-exp-s11"}}}}})}});
    ASSERT_TRUE(seq.ok()) << seq.message();
    EXPECT_EQ(sequenceCalculations(seq.value()),
              (std::vector<std::string>{"acoustics.field", "python", "wave-experiment", "electric-bell", "resonant-pendulum", "experiment-data"}));
    // checkDefinition reads the same calculations: a declared list must hold every one.
    DemoProfile p;
    p.id = "calc";
    p.capabilities = {"acoustics.field", "python", "wave-experiment", "electric-bell", "resonant-pendulum"};
    const resonant::Status st = checkDefinition(p, seq.value());
    EXPECT_FALSE(st.ok());
    EXPECT_NE(st.message().find("calc/i: the step uses 'experiment-data'"), std::string::npos) << st.message();
    p.capabilities.push_back("experiment-data");
    EXPECT_TRUE(checkDefinition(p, seq.value()).ok());
}

TEST(DemoAssets, TheInventoryListsEveryKindWithItsProvenance)
{
    const DemoLibrary library = loadDemoLibrary(kSource);
    const LoadedDemo* d = library.find("demo-d-mechanical-resonance");
    ASSERT_NE(d, nullptr);
    const DemoAssetInventory inv = inventoryAssets(*d, kSource);
    for (const std::string& p : inv.problems)
        ADD_FAILURE() << p;
    ASSERT_EQ(inv.entries.size(), assetKinds().size());
    for (std::size_t k = 0; k < inv.entries.size(); ++k) {
        EXPECT_EQ(inv.entries[k].kind, assetKinds()[k]);
        EXPECT_FALSE(inv.entries[k].summary.empty()) << inv.entries[k].kind;
        EXPECT_FALSE(inv.entries[k].provenance.empty()) << inv.entries[k].kind;
        for (const std::string& file : inv.entries[k].files)
            EXPECT_TRUE(fs::exists(kSource / file)) << file;
    }
    EXPECT_TRUE(inv.find("preview")->kept);
    EXPECT_TRUE(inv.find("thumbnail")->kept);
    EXPECT_TRUE(inv.find("result-summary")->kept);
    EXPECT_FALSE(inv.find("video")->kept);  // a video is never kept in the repository
    // The camera steps, counted from the sequence file itself.
    const json sequence = json::parse(readText(kSource / "demos/sequences/demo-d-mechanical-resonance.json"));
    int cameraSteps = 0;
    for (const json& s : sequence["steps"])
        cameraSteps += s["action"] == "camera" ? 1 : 0;
    ASSERT_GT(cameraSteps, 0);
    EXPECT_EQ(inv.find("camera-sequence")->summary.rfind(std::to_string(cameraSteps) + " camera steps", 0), 0u) << inv.find("camera-sequence")->summary;
    // The help's screenshot it names, captured by the screenshot manifest.
    const std::vector<std::string>& shots = inv.find("screenshot")->files;
    EXPECT_NE(std::find(shots.begin(), shots.end(), "help/src/images/screenshots/mechanical-modal-analysis.png"), shots.end());
}

TEST(DemoAssets, EveryBundledDemonstrationHasAPreviewAThumbnailAndASummaryFromARecordedRun)
{
    const DemoLibrary library = loadDemoLibrary(kSource);
    ASSERT_GE(library.demos.size(), 8u);
    std::set<std::string> folders;
    for (const auto& entry : fs::directory_iterator(kSource / "demos/assets"))
        if (entry.is_directory())
            folders.insert(entry.path().filename().string());
    for (const LoadedDemo& d : library.demos) {
        if (d.origin != "bundled" || d.profile.status == "planned")
            continue;
        SCOPED_TRACE(d.profile.id);
        const fs::path folder = kSource / "demos/assets" / d.profile.id;
        folders.erase(d.profile.id);
        auto record = loadAssetRecord(folder / "assets.json");
        ASSERT_TRUE(record.ok()) << record.message() << " (make it with resonant --run-demo " << d.profile.id
                                 << " --demo-assets demos/assets; docs/demos/DEMO_ASSETS.md)";
        const AssetRecord& r = record.value();
        EXPECT_EQ(r.demonstration, d.profile.id);
        for (const std::string& p : checkAssetFolder(r, folder))
            ADD_FAILURE() << p;
        const AssetFile* preview = r.find("preview");
        const AssetFile* thumb = r.find("thumbnail");
        const AssetFile* summary = r.find("result-summary");
        ASSERT_TRUE(preview && thumb && summary);
        EXPECT_EQ(preview->provenance, "captured");
        EXPECT_EQ(thumb->provenance, "derived");
        EXPECT_EQ(thumb->derivedFrom, preview->file);
        EXPECT_EQ(summary->provenance, "computed");
        // The images are what the record says (read from the files' own headers), at the kept sizes.
        EXPECT_EQ(pngSize(folder / preview->file), std::make_pair(preview->width, preview->height));
        EXPECT_EQ(pngSize(folder / thumb->file), std::make_pair(thumb->width, thumb->height));
        EXPECT_LE(preview->width, kPreviewWidth);
        EXPECT_EQ(thumb->width, kThumbnailWidth);
        // The preview step is a step of the demonstration; the run completed.
        const auto& steps = d.sequence.steps;
        EXPECT_TRUE(std::any_of(steps.begin(), steps.end(), [&](const DemoStep& s) { return s.id == r.previewStep; })) << r.previewStep;
        EXPECT_EQ(r.run.value("status", std::string()), "completed");
        EXPECT_EQ(r.run.value("profile", std::string()), d.profile.id);
        const json results = json::parse(readText(folder / summary->file));
        EXPECT_EQ(results.value("format", std::string()), kResultSummaryFormat);
        EXPECT_EQ(results.value("demonstration", std::string()), d.profile.id);
        EXPECT_EQ(results["run"], [&] {
            json identity = r.run;
            identity.erase("window");
            return identity;
        }());
        // Every criterion the profile checks passed in the recorded run.
        for (const VerificationCriterion& c : d.profile.verification) {
            const json checks = results.value("verification", json::array());
            const auto it = std::find_if(checks.begin(), checks.end(), [&](const json& v) { return v.value("id", std::string()) == c.id; });
            ASSERT_NE(it, checks.end()) << c.id;
            EXPECT_TRUE(it->value("passed", false)) << c.id;
        }
        EXPECT_EQ(readText(folder / "assets.json").find("/home/"), std::string::npos);
        EXPECT_EQ(readText(folder / summary->file).find("/home/"), std::string::npos);
    }
    for (const std::string& left : folders)
        ADD_FAILURE() << "demos/assets/" << left << " belongs to no bundled demonstration";
}

TEST(DemoAssets, TheCatalogGivesEachDemonstrationItsEightEntries)
{
    Scratch scratch("catalog");
    writeText(scratch.path / "help/screenshots/manifest.json", R"({"screenshots": []})");
    DemoLibrary library;
    LoadedDemo d;
    d.profile = profileFromJson({{"format", kProfileFormat},
                                 {"version", 2},
                                 {"profileVersion", "1"},
                                 {"id", "demo-x"},
                                 {"name", "X. A test"},
                                 {"description", "A test demonstration."},
                                 {"status", "partial"},
                                 {"domain", "acoustic"},
                                 {"requires", {"python"}},
                                 {"sequence", "demos/sequences/demo-x.json"},
                                 {"durationMinutes", 4.5},
                                 {"limitations", {"free field only"}},
                                 {"remaining", {"a measured comparison"}},
                                 {"story", {{"problem", "Where does the sound go?"}, {"calculate", "The field."}, {"assumptions", "Linear acoustics."}}}})
                    .take();
    d.sequence = sequenceFromJson({{"format", kSequenceFormat},
                                   {"version", 1},
                                   {"id", "demo-x"},
                                   {"steps", json::array({{{"id", "field"}, {"action", "run"}, {"params", {{"what", "acoustics.field"}}}},
                                                          {{"id", "db"}, {"action", "visualization"}, {"params", {{"domain", "acoustics"}, {"quantity", "decibels"}}}},
                                                          {{"id", "look"}, {"action", "camera"}, {"params", {{"op", "orbit"}, {"seconds", 2}, {"degrees", 90}}}}})}})
                     .take();
    library.demos.push_back(d);
    DemoTour tour;
    tour.id = "a-tour";
    tour.entries.push_back({"demo-x", false, ""});
    library.tours.push_back(tour);
    std::vector<std::string> problems;
    const std::string md = catalogMarkdown(library, scratch.path, &problems);
    EXPECT_TRUE(problems.empty()) << problems.front();
    for (const char* text : {"## X. A test", "**Scientific objective:** Where does the sound go? (the problem it answers",
                             "**Duration:** about 4.5 minutes, 3 steps", "**Required capabilities:** calculations acoustics.field; Python 3 with NumPy",
                             "**Preview image:** none captured yet", "acoustics field: decibels", "camera: orbit",
                             "`resonant --run-demo demo-x`", "in the tour `a-tour` (`resonant --run-tour a-tour`)",
                             "**Limitations:** free field only; not yet part of it: a measured comparison", "Thumbnail: none yet",
                             "Exported video: none kept in the repository", "**Steps:** field → db → look"})
        EXPECT_NE(md.find(text), std::string::npos) << text;
}

TEST(DemoAssets, TheBundledCatalogIsCurrent)
{
    std::vector<std::string> problems;
    const std::string generated = catalogMarkdown(loadDemoLibrary(kSource), kSource, &problems);
    for (const std::string& p : problems)
        ADD_FAILURE() << p;
    EXPECT_EQ(readText(kSource / "docs/demos/DEMO_CATALOG.md"), generated)
        << "docs/demos/DEMO_CATALOG.md is out of date: run resonant --demo-catalog docs/demos/DEMO_CATALOG.md";
}
