#include "LumaForgeService.h"

#include "CapabilityMatrix.h"
#include "ChoiceCatalog.h"
#include "DesignWorkflow.h"
#include "LumaPackage.h"
#include "LumaVersion.h"

#include "foundation/Id.h"
#include "foundation/Time.h"

#include <cctype>
#include <fstream>
#include <iterator>
#include <map>

namespace lumaforge {

namespace fs = std::filesystem;
using nlohmann::json;

namespace {

constexpr std::uintmax_t kMaxImportBytes = 64u * 1024u * 1024u;

struct Failure {
    std::string code, message;
};

[[noreturn]] void fail(const std::string& code, const std::string& message)
{
    throw Failure{code, message};
}

std::string stringArgument(const json& args, const char* key, bool required = true)
{
    if (!args.contains(key)) {
        if (required)
            fail("invalid-argument", std::string("the argument '") + key + "' is required");
        return {};
    }
    if (!args[key].is_string())
        fail("invalid-argument", std::string("the argument '") + key + "' must be a string");
    return args[key].get<std::string>();
}

int stageArgument(const json& args)
{
    if (!args.contains("stage"))
        fail("invalid-argument", "the argument 'stage' is required (1 to 6, or a stage id)");
    if (args["stage"].is_number_integer()) {
        const int n = args["stage"].get<int>();
        if (n < 1 || n > 6)
            fail("invalid-argument", "'stage' must be 1 to 6");
        return n;
    }
    if (args["stage"].is_string())
        if (const StageInfo* s = findStage(args["stage"].get<std::string>()))
            return s->number;
    fail("invalid-argument", "'stage' must be 1 to 6 or one of target, light, projection, design, calculate, fabricate");
}

// path -> value of every leaf, for comparing snapshots.
void flatten(const json& value, const std::string& prefix, std::map<std::string, json>& out)
{
    if (value.is_object() && !value.empty()) {
        for (auto it = value.begin(); it != value.end(); ++it)
            flatten(it.value(), prefix.empty() ? it.key() : prefix + "." + it.key(), out);
        return;
    }
    out[prefix] = value;
}

bool insideFolder(const fs::path& path, const fs::path& folder)
{
    std::error_code ec;
    const fs::path a = fs::weakly_canonical(path, ec);
    const fs::path b = fs::weakly_canonical(folder, ec);
    if (ec)
        return false;
    const fs::path relative = a.lexically_relative(b);
    return !relative.empty() && *relative.begin() != ".." && relative != ".";
}

json compareSnapshots(const json& from, const json& to)
{
    std::map<std::string, json> a, b;
    flatten(from, "", a);
    flatten(to, "", b);
    json differences = json::array();
    for (const auto& [path, value] : a) {
        auto other = b.find(path);
        if (other == b.end())
            differences.push_back({{"path", path}, {"from", value}, {"to", nullptr}});
        else if (other->second != value)
            differences.push_back({{"path", path}, {"from", value}, {"to", other->second}});
    }
    for (const auto& [path, value] : b)
        if (!a.count(path))
            differences.push_back({{"path", path}, {"from", nullptr}, {"to", value}});
    return differences;
}

}  // namespace

LumaForgeService::LumaForgeService(fs::path examplesRoot) : examplesRoot_(std::move(examplesRoot)) {}

void LumaForgeService::setExamplesRoot(fs::path root)
{
    examplesRoot_ = std::move(root);
}

const std::vector<OperationInfo>& LumaForgeService::operations()
{
    static const std::vector<OperationInfo> list = {
        {"service.describe", "the service's name, version, API version and operations", false},
        {"choices.list", "the guided workflow's choices: light, projection, architecture, goal, quality, pattern, fabrication, material", false},
        {"capabilities.get", "the physics capability matrix and what this version can calculate", false},
        {"project.new", "start a new design from the preferences' defaults {name?}", true},
        {"project.open", "open a .lumaforge package or a project folder {path}", true},
        {"project.save", "save the project {path?, folder?}; without a path, where it was last saved", true},
        {"project.duplicate", "make an untitled copy of the open project with a new id {name?}", true},
        {"project.close", "close the open project", true},
        {"project.get", "the open project's document, path and modified state", false},
        {"project.rename", "rename the open project {name}", true},
        {"project.setNotes", "replace the project's notes and observations {text}", true},
        {"target.importImage", "import an image file as the target {path}: PNG, JPEG, BMP or SVG, kept in the project", true},
        {"workflow.status", "each stage's state, the current stage, the next step, the recommendation and the notes", false},
        {"workflow.update", "change a stage's settings {stage, settings}", true},
        {"workflow.confirm", "confirm a stage's choices {stage}", true},
        {"examples.list", "the example library's catalogue", false},
        {"examples.open", "open an untitled copy of an example {id}", true},
        {"revisions.list", "the project's revisions", false},
        {"revisions.create", "record the current design as a revision {summary}", true},
        {"revisions.revert", "restore the design of a revision {id}", true},
        {"revisions.compare", "the differences between two revisions, or a revision and the current design {from, to?}", false},
    };
    return list;
}

LumaProject& LumaForgeService::requireProject()
{
    if (!project_)
        fail("failed-precondition", "no project is open");
    return *project_;
}

void LumaForgeService::touch()
{
    modified_ = true;
    ++changes_;
}

json LumaForgeService::call(const std::string& operation, const json& arguments)
{
    try {
        if (!arguments.is_object())
            fail("invalid-argument", "the arguments must be a JSON object");
        return {{"ok", true}, {"result", dispatch(operation, arguments)}};
    } catch (const Failure& f) {
        return {{"ok", false}, {"error", {{"code", f.code}, {"message", f.message}}}};
    } catch (const json::exception& e) {
        return {{"ok", false}, {"error", {{"code", "invalid-argument"}, {"message", e.what()}}}};
    }
}

json LumaForgeService::dispatch(const std::string& op, const json& args)
{
    if (op == "service.describe") {
        json list = json::array();
        for (const OperationInfo& o : operations())
            list.push_back({{"name", o.name}, {"summary", o.summary}, {"mutating", o.mutating}});
        return {{"name", kLumaForgeName}, {"version", kLumaForgeVersion}, {"apiVersion", kServiceApiVersion}, {"operations", list}};
    }
    if (op == "choices.list")
        return choicesJson();
    if (op == "capabilities.get")
        return capabilitiesJson();

    if (op == "project.new") {
        LumaProject p = LumaProject::create(stringArgument(args, "name", false));
        preferences_.applyTo(p);
        project_ = std::move(p);
        path_.clear();
        loadNotes_.clear();
        modified_ = false;
        ++changes_;
        return {{"id", project_->info.id}, {"name", project_->info.name}};
    }
    if (op == "project.open") {
        const fs::path path = stringArgument(args, "path");
        auto loaded = loadLumaProject(path);
        if (!loaded)
            fail("io", loaded.message());
        project_ = std::move(loaded.value().project);
        loadNotes_ = std::move(loaded.value().notes);
        path_ = path;
        // A project inside the example library opens as an untitled copy: the originals stay
        // as they are, however they were opened.
        if (!examplesRoot_.empty() && insideFolder(path, examplesRoot_)) {
            const fs::path folder = fs::weakly_canonical(path).lexically_relative(fs::weakly_canonical(examplesRoot_));
            project_->info.id = resonant::Id::generate().str();
            project_->info.origin = "example:" + folder.begin()->string();
            path_.clear();
            loadNotes_.push_back("opened as a copy: the example library's originals are never changed");
        }
        modified_ = false;
        ++changes_;
        return {{"id", project_->info.id}, {"name", project_->info.name}, {"notes", loadNotes_}, {"path", path_.string()}};
    }
    if (op == "project.save") {
        LumaProject& p = requireProject();
        fs::path path = args.contains("path") ? fs::path(stringArgument(args, "path")) : path_;
        if (path.empty())
            fail("failed-precondition", "the project has not been saved yet: give a path");
        const bool folder = args.value("folder", false);
        LumaProject saved = p;
        saved.info.modifiedUtc = resonant::utcNowIso8601();
        if (Status s = folder ? saveLumaFolder(saved, path) : saveLumaPackage(saved, path); !s)
            fail("io", s.message());
        p.info.modifiedUtc = saved.info.modifiedUtc;
        path_ = path;
        modified_ = false;
        ++changes_;
        return {{"path", path_.string()}};
    }
    if (op == "project.duplicate") {
        LumaProject& p = requireProject();
        const std::string previous = p.info.id;
        p.info.id = resonant::Id::generate().str();
        p.info.origin = "duplicate:" + previous;
        const std::string name = stringArgument(args, "name", false);
        p.info.name = name.empty() ? p.info.name + " (copy)" : name;
        p.info.createdUtc = p.info.modifiedUtc = resonant::utcNowIso8601();
        path_.clear();
        touch();
        return {{"id", p.info.id}, {"name", p.info.name}, {"origin", p.info.origin}};
    }
    if (op == "project.close") {
        project_.reset();
        path_.clear();
        modified_ = false;
        ++changes_;
        return json::object();
    }
    if (op == "project.get") {
        const LumaProject& p = requireProject();
        return {{"document", toDocument(p)}, {"notes", p.notes}, {"path", path_.string()}, {"modified", modified_}};
    }
    if (op == "project.rename") {
        const std::string name = stringArgument(args, "name");
        if (name.find_first_not_of(" \t") == std::string::npos)
            fail("invalid-argument", "a project needs a name");
        requireProject().info.name = name;
        touch();
        return {{"name", name}};
    }
    if (op == "project.setNotes") {
        requireProject().notes = stringArgument(args, "text");
        touch();
        return json::object();
    }

    if (op == "target.importImage") {
        LumaProject& p = requireProject();
        const fs::path path = stringArgument(args, "path");
        std::string extension = path.extension().string();
        for (char& c : extension)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        if (extension == ".jpeg")
            extension = ".jpg";
        if (extension != ".png" && extension != ".jpg" && extension != ".bmp" && extension != ".svg")
            fail("invalid-argument", "LumaForge imports PNG, JPEG, BMP and SVG images");
        std::error_code ec;
        const auto bytes = fs::file_size(path, ec);
        if (ec)
            fail("io", "cannot read " + path.filename().string());
        if (bytes == 0 || bytes > kMaxImportBytes)
            fail("invalid-argument", "the image is empty or larger than 64 MB");
        std::ifstream in(path, std::ios::binary);
        std::string data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (!in && !in.eof())
            fail("io", "cannot read " + path.filename().string());
        for (auto it = p.blobs.begin(); it != p.blobs.end();)
            it = it->first.rfind("target/original.", 0) == 0 ? p.blobs.erase(it) : std::next(it);
        const std::string name = "target/original" + extension;
        p.blobs[name] = std::move(data);
        p.target.kind = "image";
        p.target.image = name;
        p.target.imageName = path.filename().string();
        touch();
        return {{"image", name}, {"imageName", p.target.imageName}, {"bytes", bytes}};
    }
    if (op == "workflow.status") {
        const LumaProject& p = requireProject();
        json status = evaluateWorkflow(p).toJson();
        const Recommendation r = recommendArchitecture(p);
        status["recommendation"] = {{"architecture", r.architecture}, {"why", r.why.toJson()}};
        json notes = json::array();
        for (const Explanation& e : configurationNotes(p))
            notes.push_back(e.toJson());
        status["notes"] = notes;
        return status;
    }
    if (op == "workflow.update") {
        LumaProject& p = requireProject();
        const int stage = stageArgument(args);
        const json settings = args.value("settings", json::object());
        if (!settings.is_object())
            fail("invalid-argument", "'settings' must be an object");
        switch (stage) {
        case 1: {
            auto v = targetFromJson(settings, p.target);
            if (!v)
                fail("invalid-argument", v.message());
            if (v.value().kind == "image" && !v.value().image.empty() && !p.blobs.count(v.value().image))
                fail("invalid-argument", "target.image names '" + v.value().image + "', which the project does not contain");
            p.target = v.take();
            break;
        }
        case 2: {
            auto v = lightFromJson(settings, p.light);
            if (!v)
                fail("invalid-argument", v.message());
            p.light = v.take();
            break;
        }
        case 3: {
            auto v = projectionFromJson(settings, p.projection);
            if (!v)
                fail("invalid-argument", v.message());
            p.projection = v.take();
            break;
        }
        case 4:
        case 5: {
            auto v = designFromJson(settings, p.design);
            if (!v)
                fail("invalid-argument", v.message());
            p.design = v.take();
            break;
        }
        case 6: {
            auto v = fabricationFromJson(settings, p.fabrication);
            if (!v)
                fail("invalid-argument", v.message());
            p.fabrication = v.take();
            break;
        }
        }
        touch();
        return evaluateWorkflow(p).toJson();
    }
    if (op == "workflow.confirm") {
        LumaProject& p = requireProject();
        const int stage = stageArgument(args);
        const WorkflowStatus before = evaluateWorkflow(p);
        if (stage >= 5)
            fail("failed-precondition", "stage " + std::to_string(stage) + " is complete when its results exist, not by confirmation");
        if (!before.stages[std::size_t(stage - 1)].available)
            fail("failed-precondition", "complete the stages before stage " + std::to_string(stage) + " first");
        if (stage == 1 && !p.target.hasContent())
            fail("failed-precondition", "the target is empty: type a word, choose a pattern or import an image");
        p.confirmed.insert(stage);
        touch();
        return evaluateWorkflow(p).toJson();
    }

    if (op == "examples.list") {
        if (examplesRoot_.empty())
            return json::array();
        auto catalog = loadExampleCatalog(examplesRoot_);
        if (!catalog)
            fail("unavailable", catalog.message());
        return catalog.value().toJson();
    }
    if (op == "examples.open") {
        const std::string id = stringArgument(args, "id");
        if (examplesRoot_.empty())
            fail("unavailable", "no example library is installed");
        auto catalog = loadExampleCatalog(examplesRoot_);
        if (!catalog)
            fail("unavailable", catalog.message());
        if (!catalog.value().find(id))
            fail("not-found", "there is no example '" + id + "'");
        auto loaded = openExampleCopy(catalog.value(), id);
        if (!loaded)
            fail("failed-precondition", loaded.message());
        project_ = std::move(loaded.value().project);
        loadNotes_ = std::move(loaded.value().notes);
        path_.clear();
        modified_ = false;
        ++changes_;
        return {{"id", project_->info.id}, {"name", project_->info.name}, {"origin", project_->info.origin}};
    }

    if (op == "revisions.list") {
        json list = json::array();
        for (const Revision& r : requireProject().revisions)
            list.push_back({{"id", r.id}, {"parent", r.parent}, {"createdUtc", r.createdUtc}, {"summary", r.summary}, {"metrics", r.metrics}});
        return list;
    }
    if (op == "revisions.create") {
        LumaProject& p = requireProject();
        Revision r;
        r.id = "rev-" + std::to_string(p.revisions.size() + 1);
        r.parent = p.revisions.empty() ? std::string() : p.revisions.back().id;
        r.createdUtc = resonant::utcNowIso8601();
        r.summary = stringArgument(args, "summary", false);
        r.snapshot = p.designSnapshot();
        p.revisions.push_back(r);
        touch();
        return {{"id", r.id}, {"parent", r.parent}};
    }
    if (op == "revisions.revert") {
        LumaProject& p = requireProject();
        const std::string id = stringArgument(args, "id");
        for (const Revision& r : p.revisions)
            if (r.id == id) {
                if (Status s = p.restoreSnapshot(r.snapshot); !s)
                    fail("failed-precondition", "revision " + id + " cannot be restored: " + s.message());
                touch();
                return {{"restored", id}};
            }
        fail("not-found", "there is no revision '" + id + "'");
    }
    if (op == "revisions.compare") {
        const LumaProject& p = requireProject();
        auto snapshotOf = [&](const std::string& id) -> json {
            if (id.empty() || id == "current")
                return p.designSnapshot();
            for (const Revision& r : p.revisions)
                if (r.id == id)
                    return r.snapshot;
            fail("not-found", "there is no revision '" + id + "'");
        };
        const std::string from = stringArgument(args, "from");
        const std::string to = stringArgument(args, "to", false);
        return {{"from", from}, {"to", to.empty() ? "current" : to}, {"differences", compareSnapshots(snapshotOf(from), snapshotOf(to))}};
    }
    fail("not-found", "there is no operation '" + op + "'");
}

}  // namespace lumaforge
