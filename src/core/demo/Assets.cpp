// Demonstration assets and the catalog (RES-DEMO-010, REQ-CHAT-20261128-055, ADR-000320). See
// docs/demos/DEMO_ASSETS.md and docs/demos/DEMO_CATALOG.md (generated).
#include "demo/Assets.h"

#include "demo/Coverage.h"
#include "demo/Recording.h"

#include <algorithm>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

namespace resonant::demo {

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

bool contains(const std::vector<std::string>& list, const std::string& value)
{
    return std::find(list.begin(), list.end(), value) != list.end();
}

std::string join(const std::vector<std::string>& items, const char* separator = ", ")
{
    std::string out;
    for (const std::string& s : items)
        out += (out.empty() ? "" : separator) + s;
    return out;
}

std::string cell(std::string s)
{
    std::replace(s.begin(), s.end(), '|', '/');
    std::replace(s.begin(), s.end(), '\n', ' ');
    return s.empty() ? std::string("-") : s;
}

std::string code(const std::string& s)
{
    return "`" + s + "`";
}

// A count with its noun: "1 step", "3 steps".
std::string count(std::size_t n, const std::string& one, const std::string& many)
{
    return std::to_string(n) + " " + (n == 1 ? one : many);
}

// "a: 2, b: 1" from counted names, in name order.
std::string counted(const std::map<std::string, int>& counts)
{
    std::vector<std::string> parts;
    for (const auto& [name, n] : counts)
        parts.push_back(name + " " + std::to_string(n));
    return join(parts);
}

// A duration in minutes as the profile states it ("5", "4.5").
std::string minutes(double m)
{
    std::ostringstream s;
    s << m;
    return s.str();
}

// A plain file name: absolute or nested paths are never written into a kept record.
std::string plainName(const std::string& path)
{
    return fs::path(path).filename().string();
}

std::string relativeToRoot(const std::string& file)
{
    return fs::path(file).is_absolute() ? plainName(file) : file;
}

// The numbers a step recorded: its top-level scalars and short lists of numbers.
json numbersOf(const json& result)
{
    json out = json::object();
    if (!result.is_object())
        return out;
    for (auto it = result.begin(); it != result.end(); ++it) {
        if (isMachineMeasurement(it.key()))
            continue;  // how long it took on this machine, not a result
        const json& v = it.value();
        if (v.is_number())
            out[it.key()] = v;
        else if (v.is_array() && !v.empty() && v.size() <= 16 && std::all_of(v.begin(), v.end(), [](const json& x) { return x.is_number(); }))
            out[it.key()] = v;
    }
    return out;
}

// The actions whose steps calculate, check or write a result.
bool calculating(const std::string& action)
{
    static const std::vector<std::string> actions = {"run",    "project-action", "promote", "python", "workflow", "experiment-data",
                                                      "verify", "animate",        "bell",    "pendulum", "fabricator"};
    return contains(actions, action);
}

std::string clip(std::string text, std::size_t most)
{
    if (text.size() > most)
        text = text.substr(0, most - 3) + "...";
    return text;
}

}  // namespace

const std::vector<std::string>& assetKinds()
{
    static const std::vector<std::string> kinds = {"thumbnail", "preview", "screenshot", "camera-sequence",
                                                   "narration", "caption", "video",      "result-summary"};
    return kinds;
}

const std::vector<std::string>& assetProvenances()
{
    static const std::vector<std::string> provenances = {"captured", "derived", "computed", "authored", "supplied"};
    return provenances;
}

json toJson(const AssetFile& f)
{
    json j = {{"file", f.file}, {"kind", f.kind}, {"provenance", f.provenance}, {"source", f.source}, {"sha256", f.sha256}, {"bytes", f.bytes}};
    if (!f.derivedFrom.empty())
        j["derivedFrom"] = f.derivedFrom;
    if (f.width > 0 && f.height > 0) {
        j["width"] = f.width;
        j["height"] = f.height;
    }
    return j;
}

const AssetFile* AssetRecord::find(const std::string& kind) const
{
    for (const AssetFile& f : files)
        if (f.kind == kind)
            return &f;
    return nullptr;
}

Status AssetRecord::validate() const
{
    if (demonstration.empty())
        return Status::failure("an asset record names no demonstration");
    std::set<std::string> names;
    for (const AssetFile& f : files) {
        const std::string where = demonstration + "/" + f.file;
        if (f.file.empty() || f.file != plainName(f.file) || f.file == "assets.json")
            return Status::failure(demonstration + ": an asset's file must be a plain name in the asset folder (not '" + f.file + "')");
        if (!names.insert(f.file).second)
            return Status::failure(where + " is listed twice");
        if (!contains(assetKinds(), f.kind))
            return Status::failure(where + ": unknown kind '" + f.kind + "' (" + join(assetKinds()) + ")");
        if (!contains(assetProvenances(), f.provenance))
            return Status::failure(where + ": unknown provenance '" + f.provenance + "' (" + join(assetProvenances()) + ")");
        if (f.source.empty())
            return Status::failure(where + " does not say how it was made (source)");
        if (f.provenance == "derived" && (f.derivedFrom.empty() || !names.count(f.derivedFrom)))
            return Status::failure(where + " is derived from a file listed before it (derivedFrom), not '" + f.derivedFrom + "'");
        if (f.sha256.size() != 64)
            return Status::failure(where + " has no SHA-256");
    }
    if ((find("preview") || find("result-summary")) && run.value("startedUtc", std::string()).empty())
        return Status::failure(demonstration + ": captured and computed assets name the run they come from (run.startedUtc)");
    if (find("preview") && previewStep.empty())
        return Status::failure(demonstration + ": the preview names the step it was captured after (preview.step)");
    return Status::success();
}

Result<AssetRecord> assetRecordFromJson(const json& j)
{
    using R = Result<AssetRecord>;
    try {
        if (j.value("format", std::string()) != kAssetsFormat)
            return R::failure(std::string("not a demonstration asset record (format must be '") + kAssetsFormat + "')");
        if (j.value("version", 0) != 1)
            return R::failure("asset record version " + std::to_string(j.value("version", 0)) + " is not supported (1)");
        AssetRecord r;
        r.demonstration = j.at("demonstration").get<std::string>();
        const json preview = j.value("preview", json::object());
        r.previewStep = preview.value("step", std::string());
        r.run = j.value("run", json::object());
        r.command = j.value("command", std::string());
        const json files = j.value("files", json::array());
        for (const json& f : files) {
            AssetFile a;
            a.file = f.at("file").get<std::string>();
            a.kind = f.at("kind").get<std::string>();
            a.provenance = f.at("provenance").get<std::string>();
            a.source = f.value("source", std::string());
            a.derivedFrom = f.value("derivedFrom", std::string());
            a.sha256 = f.value("sha256", std::string());
            a.bytes = f.value("bytes", std::uint64_t{0});
            a.width = f.value("width", 0);
            a.height = f.value("height", 0);
            r.files.push_back(a);
        }
        if (Status st = r.validate(); !st)
            return R::failure(st.message());
        return r;
    } catch (const std::exception& e) {
        return R::failure(std::string("asset record: ") + e.what());
    }
}

json toJson(const AssetRecord& r)
{
    json files = json::array();
    for (const AssetFile& f : r.files)
        files.push_back(toJson(f));
    json j = {{"format", kAssetsFormat}, {"version", 1}, {"demonstration", r.demonstration}, {"run", r.run}, {"command", r.command}, {"files", files}};
    if (!r.previewStep.empty())
        j["preview"] = {{"step", r.previewStep}};
    return j;
}

Result<AssetRecord> loadAssetRecord(const fs::path& file)
{
    std::ifstream in(file);
    if (!in)
        return Result<AssetRecord>::failure("cannot read " + file.filename().string());
    try {
        return assetRecordFromJson(json::parse(in));
    } catch (const std::exception& e) {
        return Result<AssetRecord>::failure(file.filename().string() + ": " + e.what());
    }
}

std::vector<std::string> checkAssetFolder(const AssetRecord& record, const fs::path& folder)
{
    std::vector<std::string> problems;
    const std::string id = record.demonstration;
    for (const AssetFile& f : record.files) {
        const fs::path path = folder / f.file;
        std::error_code ec;
        if (!fs::is_regular_file(path, ec)) {
            problems.push_back(id + "/" + f.file + " is listed in assets.json but missing");
            continue;
        }
        if (fs::file_size(path, ec) != f.bytes)
            problems.push_back(id + "/" + f.file + " is not the file assets.json lists (its size differs)");
        else if (sha256OfFile(path) != f.sha256)
            problems.push_back(id + "/" + f.file + " is not the file assets.json lists (its SHA-256 differs)");
    }
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(folder, ec)) {
        const std::string name = entry.path().filename().string();
        if (name == "assets.json")
            continue;
        if (std::none_of(record.files.begin(), record.files.end(), [&](const AssetFile& f) { return f.file == name; }))
            problems.push_back(id + "/" + name + " has no identifiable provenance: assets.json does not list it");
    }
    return problems;
}

json runIdentity(const DemoRun& run, const DemoProfile* profile)
{
    const json definition = run.definition;
    json j = {{"profile", run.profileId},
              {"profileVersion", profile ? profile->profileVersion : definition.value("profileVersion", std::string())},
              {"sequence", run.sequenceId},
              {"sequenceVersion", run.sequenceVersion},
              {"applicationVersion", run.applicationVersion},
              {"project", relativeToRoot(run.projectFile)},
              {"projectSha256", run.projectSha256},
              {"startedUtc", run.startedUtc},
              {"finishedUtc", run.finishedUtc},
              {"status", run.status},
              {"mode", run.mode}};
    return j;
}

json scientificResultSummary(const DemoRun& run, const DemoProfile* profile)
{
    json verification = json::array();
    for (const json& v : run.verification) {
        const json criterion = v.value("criterion", json::object());
        json item = {{"id", v.value("id", std::string())},
                     {"description", criterion.value("description", std::string())},
                     {"unit", criterion.value("unit", std::string())},
                     {"passed", v.value("passed", false)},
                     {"message", v.value("message", std::string())}};
        if (v.contains("value") && v["value"].is_number())
            item["value"] = v["value"];
        verification.push_back(item);
    }
    json steps = json::array();
    for (const StepRun& s : run.steps) {
        if (!calculating(s.action))
            continue;
        json numbers = numbersOf(s.result);
        std::string text;
        for (const char* key : {"summary", "status", "message"})
            if (s.result.is_object() && s.result.contains(key) && s.result[key].is_string()) {
                text = s.result[key].get<std::string>();
                break;
            }
        if (numbers.empty() && text.empty())
            continue;
        json step = {{"id", s.id}, {"action", s.action}, {"outcome", std::string(toString(s.outcome))}};
        if (s.action == "run" && s.result.is_object())
            step["what"] = s.result.value("what", std::string());
        if (!s.provenance.empty())
            step["provenance"] = s.provenance;
        if (!numbers.empty())
            step["numbers"] = numbers;
        if (!text.empty())
            step["text"] = clip(text, 400);
        steps.push_back(step);
    }
    json exports = json::array();
    for (const RunExport& e : run.exports)
        exports.push_back({{"step", e.step}, {"file", plainName(e.file)}, {"method", e.method}, {"sha256", e.sha256}, {"bytes", e.bytes}});
    json screenshots = json::array();
    for (const std::string& s : run.screenshots)
        screenshots.push_back(plainName(s));
    json data = json::array();
    if (profile)
        for (const DatasetReference& d : profile->datasets)
            data.push_back({{"dataset", d.file.empty() ? d.description : d.file}, {"origin", d.origin}});
    return {{"format", kResultSummaryFormat},
            {"version", 1},
            {"demonstration", run.profileId},
            {"name", profile ? profile->name : run.profileId},
            {"run", runIdentity(run, profile)},
            {"provenance", "computed by Resonant in the run named above; every number below is what that run recorded, not a measurement"},
            {"datasets", data},
            {"verification", verification},
            {"steps", steps},
            {"exports", exports},
            {"screenshots", screenshots}};
}

std::vector<std::string> sequenceCalculations(const DemoSequence& sequence)
{
    std::vector<std::string> out;
    for (const DemoStep& s : sequence.steps)
        if (const std::string c = stepCalculation(s); !c.empty() && !contains(out, c))
            out.push_back(c);
    return out;
}

const AssetEntry* DemoAssetInventory::find(const std::string& kind) const
{
    for (const AssetEntry& e : entries)
        if (e.kind == kind)
            return &e;
    return nullptr;
}

DemoAssetInventory inventoryAssets(const LoadedDemo& demo, const fs::path& root)
{
    DemoAssetInventory inv;
    const DemoProfile& p = demo.profile;
    const DemoSequence& seq = demo.sequence;
    inv.id = p.id;
    const std::string folder = "demos/assets/" + p.id;
    const fs::path recordFile = root / folder / "assets.json";
    std::error_code ec;
    if (fs::exists(recordFile, ec)) {
        auto record = loadAssetRecord(recordFile);
        if (!record)
            inv.problems.push_back(p.id + ": " + record.message());
        else {
            if (record.value().demonstration != p.id)
                inv.problems.push_back(folder + "/assets.json names the demonstration '" + record.value().demonstration + "'");
            for (const std::string& problem : checkAssetFolder(record.value(), root / folder))
                inv.problems.push_back(problem);
            inv.record = record.take();
        }
    }
    const json run = inv.record ? inv.record->run : json::object();
    const std::string ran = run.value("startedUtc", std::string()).substr(0, 10);
    const std::string runText = "a run on " + ran + " (application " + run.value("applicationVersion", std::string()) + ", profile version " +
                                run.value("profileVersion", std::string()) + ")";
    const bool earlier = inv.record && run.value("profileVersion", std::string()) != p.profileVersion;
    const std::string stale = earlier ? "; the demonstration has changed since (profile version " + p.profileVersion + ")" : std::string();

    // Thumbnail and preview: kept, captured from the application.
    for (const char* kind : {"thumbnail", "preview"}) {
        AssetEntry e;
        e.kind = kind;
        const AssetFile* f = inv.record ? inv.record->find(kind) : nullptr;
        if (f) {
            e.kept = true;
            e.files.push_back(folder + "/" + f->file);
            e.summary = code(folder + "/" + f->file) + " (" + std::to_string(f->width) + " x " + std::to_string(f->height) + ")";
            e.provenance = f->provenance == "derived" ? f->derivedFrom + " scaled to " + std::to_string(f->width) + " pixels wide" + stale
                                                      : "captured from the application's window after step " + code(inv.record->previewStep) + " of " +
                                                            runText + stale;
        } else {
            e.summary = "none yet";
            e.provenance = "captured by `resonant --run-demo " + p.id + " --demo-assets demos/assets` (DEMO_ASSETS.md)";
        }
        inv.entries.push_back(e);
    }

    // Screenshots: the help's (captured by the screenshot manifest) and those its run writes.
    {
        AssetEntry e;
        e.kind = "screenshot";
        std::set<std::string> manifested;
        try {
            const json manifest = json::parse(std::ifstream(root / "help" / "screenshots" / "manifest.json"));
            const json shots = manifest.value("screenshots", json::array());
            for (const json& s : shots)
                manifested.insert(s.value("name", std::string()));
        } catch (const std::exception&) {
            inv.problems.push_back("the screenshot manifest help/screenshots/manifest.json cannot be read");
        }
        std::vector<std::string> help, captures;
        for (const std::string& s : p.screenshots) {
            const std::string file = "help/src/images/screenshots/" + s;
            help.push_back(code(s));
            if (!fs::exists(root / file, ec))
                inv.problems.push_back(p.id + ": the screenshot " + s + " does not exist");
            else if (!manifested.count(s))
                inv.problems.push_back(p.id + ": the screenshot " + s + " is not captured by the screenshot manifest");
            else {
                e.files.push_back(file);
                e.kept = true;
            }
        }
        for (const DemoStep& s : seq.steps)
            if (s.action == "capture")
                captures.push_back(s.params.value("name", s.id));
        std::vector<std::string> parts;
        if (!help.empty())
            parts.push_back("the help's " + join(help) + ", captured from the application by `help/screenshots/manifest.json`");
        if (!captures.empty())
            parts.push_back(count(captures.size(), "capture", "captures") + " written into the run folder by its `capture` steps, each with its size in the run manifest");
        e.summary = parts.empty() ? std::string("none") : join(parts, "; ");
        e.provenance = help.empty() && captures.empty() ? std::string("a step's `capture` writes one into the run folder")
                                                        : std::string("the help's are captured again with `resonant --capture-screenshots help/screenshots/manifest.json`");
        inv.entries.push_back(e);
    }

    // Camera sequences: authored in the sequence (shots, bookmarks, components).
    {
        AssetEntry e;
        e.kind = "camera-sequence";
        std::map<std::string, int> ops;
        std::set<std::string> bookmarks;
        int components = 0;
        for (const DemoStep& s : seq.steps) {
            if (s.action == "camera") {
                std::string op = s.params.value("op", std::string());
                if (op.empty())
                    op = s.params.contains("seconds") ? "shot" : "cut";
                ++ops[op];
                if (s.params.contains("bookmark") && s.params["bookmark"].is_string())
                    bookmarks.insert(s.params["bookmark"].get<std::string>());
            } else if (s.action == "use")
                ++components;
        }
        int steps = 0;
        for (const auto& [op, n] : ops)
            steps += n;
        std::vector<std::string> parts;
        parts.push_back(steps == 0 ? std::string("no camera step") : count(static_cast<std::size_t>(steps), "camera step", "camera steps") + " (" + counted(ops) + ")");
        if (!bookmarks.empty())
            parts.push_back("bookmarks " + join(std::vector<std::string>(bookmarks.begin(), bookmarks.end())) + " (`demos/cameras/bookmarks.json`)");
        if (!seq.bookmarks.empty())
            parts.push_back(count(seq.bookmarks.size(), "bookmark", "bookmarks") + " of its own");
        if (components > 0)
            parts.push_back(count(static_cast<std::size_t>(components), "component", "components") + " (`use` steps)");
        e.summary = join(parts, "; ");
        e.provenance = "authored in " + code(p.sequence) + "; every run records the camera's poses in its reproduction record";
        e.files.push_back(p.sequence);
        e.kept = true;
        inv.entries.push_back(e);
    }

    // Narration: authored in the sequence; recorded voice-overs where a step names one.
    {
        AssetEntry e;
        e.kind = "narration";
        std::map<std::string, int> provenances;
        int narrated = 0, recorded = 0;
        for (const DemoStep& s : seq.steps) {
            if (narrationText(s).empty())
                continue;
            ++narrated;
            ++provenances[narrationProvenance(s)];
            if (!s.narration.audio.empty()) {
                ++recorded;
                if (!fs::exists(root / s.narration.audio, ec))
                    inv.problems.push_back(p.id + "/" + s.id + ": the voice-over " + s.narration.audio + " does not exist");
                else
                    e.files.push_back(s.narration.audio);
            }
        }
        e.summary = narrated == 0 ? std::string("none")
                                  : count(static_cast<std::size_t>(narrated), "narrated step", "narrated steps") + " (" + counted(provenances) + ")";
        e.provenance = "authored in " + code(p.sequence) + "; " +
                       (recorded > 0 ? count(static_cast<std::size_t>(recorded), "recorded voice-over (supplied)", "recorded voice-overs (supplied)") +
                                           ", the others spoken by a synthesizer when one is installed"
                                     : std::string("spoken by a synthesizer when one is installed (no recorded voice-over)")) +
                       "; each run manifest states the voice used";
        e.files.push_back(p.sequence);
        e.kept = true;
        inv.entries.push_back(e);
    }

    // Captions: authored with their provenance; subtitles written with a video.
    {
        AssetEntry e;
        e.kind = "caption";
        std::map<std::string, int> provenances;
        int captions = 0;
        for (const DemoStep& s : seq.steps)
            if (!s.caption.empty()) {
                ++captions;
                ++provenances[s.provenance.empty() ? std::string("unstated") : s.provenance];
            }
        e.summary = captions == 0 ? std::string("none")
                                  : count(static_cast<std::size_t>(captions), "caption", "captions") + " (" + counted(provenances) + ")";
        e.provenance = "authored in " + code(p.sequence) + ", each with the provenance of what it states; a narrated video's run writes `narration.srt` (SubRip subtitles on the video's clock)";
        e.files.push_back(p.sequence);
        e.kept = true;
        inv.entries.push_back(e);
    }

    // Exported videos: never kept in the repository; written by a recorded run.
    {
        AssetEntry e;
        e.kind = "video";
        const std::string profile = p.exportConfig.recordingProfile.empty() ? std::string("standard") : p.exportConfig.recordingProfile;
        e.summary = "none kept in the repository; `--demo-video` writes `" + p.id + ".mp4` into the run folder (recording profile " + profile +
                    (p.exportConfig.package ? ", with a presentation package" : "") + ")";
        e.provenance = "computed by the recorded run: the run manifest holds the video's check, the reproduction record and the recording's diagnostics (VIDEO_PRODUCTION_GUIDE.md)";
        inv.entries.push_back(e);
    }

    // The scientific result summary: kept from the recorded run; every run writes its manifest.
    {
        AssetEntry e;
        e.kind = "result-summary";
        const AssetFile* f = inv.record ? inv.record->find("result-summary") : nullptr;
        if (f) {
            e.kept = true;
            e.files.push_back(folder + "/" + f->file);
            e.summary = code(folder + "/" + f->file) + " from " + runText + stale;
        } else
            e.summary = "none kept yet";
        e.provenance = "computed: the run manifest's verification results, the numbers its calculating steps recorded and its exports; every run writes `run-manifest.json`";
        inv.entries.push_back(e);
    }
    return inv;
}

namespace {

std::string kindTitle(const std::string& kind)
{
    static const std::map<std::string, std::string> titles = {
        {"thumbnail", "Thumbnail"}, {"preview", "Preview image"},   {"screenshot", "Screenshots"}, {"camera-sequence", "Camera sequences"},
        {"narration", "Narration"}, {"caption", "Captions"},        {"video", "Exported video"},   {"result-summary", "Scientific result summary"}};
    const auto it = titles.find(kind);
    return it == titles.end() ? kind : it->second;
}

// What a recorded run found, in one line.
std::string recordedRun(const DemoAssetInventory& inv, const fs::path& root)
{
    if (!inv.record)
        return std::string();
    const AssetFile* f = inv.record->find("result-summary");
    if (!f)
        return std::string();
    json summary;
    try {
        summary = json::parse(std::ifstream(root / "demos" / "assets" / inv.id / f->file));
    } catch (const std::exception&) {
        return std::string();
    }
    const json run = summary.value("run", json::object());
    std::string line = run.value("startedUtc", std::string()).substr(0, 10) + ", application " + run.value("applicationVersion", std::string()) +
                       ", profile version " + run.value("profileVersion", std::string()) + ": " + run.value("status", std::string());
    const json steps = summary.value("steps", json::array());
    line += "; " + count(steps.size(), "calculating step recorded", "calculating steps recorded");
    const json checks = summary.value("verification", json::array());
    std::vector<std::string> results;
    for (const json& v : checks)
        results.push_back(v.value("id", std::string()) + " " + v.value("message", std::string()) + (v.value("passed", false) ? " (passed)" : " (failed)"));
    if (!results.empty())
        line += "; " + join(results, "; ");
    const json exports = summary.value("exports", json::array());
    std::vector<std::string> files;
    for (const json& x : exports)
        files.push_back(code(x.value("file", std::string())));
    if (!files.empty())
        line += "; exported " + join(files);
    return line + ". Summary: " + code("demos/assets/" + inv.id + "/" + f->file);
}

}  // namespace

std::string catalogMarkdown(const DemoLibrary& library, const fs::path& root, std::vector<std::string>* problems)
{
    std::ostringstream md;
    std::vector<DemoAssetInventory> inventories;
    for (const LoadedDemo& d : library.demos)
        if (d.origin == "bundled")
            inventories.push_back(inventoryAssets(d, root));
    int previews = 0;
    for (const DemoAssetInventory& inv : inventories) {
        previews += inv.record && inv.record->find("preview") ? 1 : 0;
        if (problems)
            problems->insert(problems->end(), inv.problems.begin(), inv.problems.end());
    }
    md << "# Demonstration catalog\n\n"
       << "**Requirements:** RES-DEMO-009, RES-DEMO-010. Generated by `resonant --demo-catalog docs/demos/DEMO_CATALOG.md`\n"
       << "from the demonstrations (`demos/profiles`, `demos/sequences`), their assets (`demos/assets/<id>/`) and\n"
       << "the screenshot manifest; the profiles are the source (`DEMO_ASSETS.md`). The test\n"
       << "`DemoAssets.TheBundledCatalogIsCurrent` fails when it is out of date.\n\n"
       << "Every demonstration was run unattended from a clean application state by\n"
       << "`tests/app/test_demo_studio.cpp` (and `resonant --run-demo <id>`): all complete, with every number\n"
       << "calculated by Resonant in the run. Each one's preview image was captured from the running application\n"
       << "in a recorded run, whose results are summarized with it; the recorded run, its date and the versions it\n"
       << "ran with are named under each demonstration.\n\n"
       << "Which capabilities of the application each demonstration shows, with the steps that show them and how\n"
       << "they are checked, is in the coverage report `DEMONSTRATION_COVERAGE.md` (generated from\n"
       << "`demos/coverage.json`).\n\n"
       << "Every demonstration is narrated and follows `DEMO_STANDARD.md`: it is walked live step by step,\n"
       << "recorded with `--run-demo <id> --demo-video`, and is a stop of the tour `standard-tour`\n"
       << "(`--run-tour standard-tour`).\n\n"
       << "**" << inventories.size() << " demonstrations**, " << previews << " with a preview image.\n\n"
       << "| Preview | Demonstration | Status | Domain | Minutes | Steps | Calculations |\n"
       << "|---|---|---|---|---|---|---|\n";
    for (std::size_t i = 0; i < inventories.size(); ++i) {
        const LoadedDemo* d = library.find(inventories[i].id);
        const DemoProfile& p = d->profile;
        const AssetFile* thumb = inventories[i].record ? inventories[i].record->find("thumbnail") : nullptr;
        const std::string image = thumb ? "![" + p.name + "](../../demos/assets/" + p.id + "/" + thumb->file + ")" : std::string("-");
        md << "| " << image << " | " << cell(p.name) << " (" << code(p.id) << ") | " << p.status << " | " << p.domain << " | "
           << minutes(p.durationMinutes) << " | " << d->sequence.steps.size() << " | " << cell(join(sequenceCalculations(d->sequence))) << " |\n";
    }
    for (const DemoAssetInventory& inv : inventories) {
        const LoadedDemo* d = library.find(inv.id);
        const DemoProfile& p = d->profile;
        const DemoSequence& seq = d->sequence;
        md << "\n## " << p.name << "\n\n";
        const AssetFile* preview = inv.record ? inv.record->find("preview") : nullptr;
        const AssetFile* thumb = inv.record ? inv.record->find("thumbnail") : nullptr;
        if (preview) {
            const std::string base = "../../demos/assets/" + p.id + "/";
            md << "[![" << p.name << ": the application after step " << inv.record->previewStep << "](" << base << (thumb ? thumb->file : preview->file)
               << ")](" << base << preview->file << ")\n\n";
        }
        md << p.description << "\n\n";
        md << "- **Scientific objective:** " << (p.objective.empty() ? p.story.problem + " (the problem it answers; the profile states no separate objective)" : p.objective)
           << "\n";
        md << "- **Duration:** about " << minutes(p.durationMinutes) << " minutes, " << count(seq.steps.size(), "step", "steps");
        if (p.budgetSeconds > 0.0)
            md << "; an unattended run is stopped after " << minutes(p.budgetSeconds) << " s";
        md << "\n";
        std::vector<std::string> needs;
        const std::vector<std::string> calculations = sequenceCalculations(seq);
        needs.push_back(calculations.empty() ? std::string("no calculation") : "calculations " + join(calculations));
        if (!p.capabilities.empty())
            needs.push_back("declared physics " + join(p.capabilities));
        for (const std::string& r : p.requires_)
            needs.push_back(r == "python" ? std::string("Python 3 with NumPy and the resonant package") : r);
        if (!p.project.empty())
            needs.push_back("the project " + code(p.project));
        if (!p.workspace.empty())
            needs.push_back("the " + p.workspace + " workspace");
        md << "- **Required capabilities:** " << join(needs, "; ") << "\n";
        md << "- **Preview image:** "
           << (preview ? code("demos/assets/" + p.id + "/" + preview->file) + ", captured after step " + code(inv.record->previewStep)
                       : std::string("none captured yet"))
           << "\n";
        const std::vector<std::string> techniques = visualizationTechniques(seq);
        md << "- **Visualization techniques:** " << (techniques.empty() ? std::string("results shown in their panels") : join(techniques)) << "\n";
        std::vector<std::string> tours;
        for (const DemoTour& t : library.tours)
            if (std::any_of(t.entries.begin(), t.entries.end(), [&](const TourEntry& e) { return e.demo == p.id; }))
                tours.push_back(code(t.id) + " (" + code("resonant --run-tour " + t.id) + ")");
        md << "- **Execution:** " << (p.status == "planned" ? std::string("planned: it cannot be run yet. ") : std::string())
           << "Tools > Demo Studio, select it, **Run** (with *Presenter at the controls*, Next at each narrated step; *Run in presenter mode* "
              "for an audience); unattended: "
           << code("resonant --run-demo " + p.id) << "; as a narrated video: "
           << code("resonant --run-demo " + p.id + " --demo-video --demo-output <folder>");
        if (!tours.empty())
            md << "; in the tour " << join(tours);
        md << "\n";
        std::vector<std::string> limits = p.limitations;
        for (const std::string& r : p.remaining)
            limits.push_back("not yet part of it: " + r);
        md << "- **Limitations:** " << (limits.empty() ? std::string("none stated") : join(limits, "; ")) << "\n";
        md << "- **Problem:** " << p.story.problem << "\n";
        md << "- **Calculated:** " << p.story.calculate << "\n";
        md << "- **Assumptions:** " << p.story.assumptions << "\n";
        if (!p.datasets.empty()) {
            std::vector<std::string> data;
            for (const DatasetReference& ds : p.datasets)
                data.push_back((ds.file.empty() ? ds.description : ds.file) + " (" + ds.origin + ")");
            md << "- **Data:** " << join(data) << "\n";
        }
        if (!p.verification.empty()) {
            std::vector<std::string> checks;
            for (const VerificationCriterion& c : p.verification)
                checks.push_back(c.description.empty() ? c.id : c.description);
            md << "- **Checked in every run:** " << join(checks, "; ") << "\n";
        }
        if (const std::string recorded = recordedRun(inv, root); !recorded.empty())
            md << "- **Recorded run:** " << recorded << "\n";
        md << "- **Assets:**\n";
        for (const AssetEntry& e : inv.entries)
            md << "  - " << kindTitle(e.kind) << ": " << e.summary << "; " << e.provenance << "\n";
        std::vector<std::string> ids;
        for (const DemoStep& s : seq.steps)
            ids.push_back(s.id);
        md << "- **Steps:** " << join(ids, " → ") << "\n";
    }
    return md.str();
}

}  // namespace resonant::demo
