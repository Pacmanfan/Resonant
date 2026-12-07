#include "demo/DemoValidation.h"

#include "demo/Recording.h"
#include "demo/VisualizationChoreography.h"

#include <algorithm>
#include <map>
#include <set>
#include <sstream>

#include <fcntl.h>
#include <unistd.h>

namespace resonant::demo {

using json = nlohmann::json;

const std::vector<std::string>& validationCategories()
{
    static const std::vector<std::string> c = {"physics", "datasets", "geometry", "visualization", "dependencies", "camera", "recording", "output",
                                               "components"};
    return c;
}

const std::vector<RunKind>& runKinds()
{
    static const std::vector<RunKind> kinds = {
        {"acoustics.field", "acoustics"},       {"acoustics.focus", "acoustics"},     {"full-wave", "full-wave"},
        {"mechanics.modal", "mechanics"},       {"mechanics.harmonic", "mechanics"},  {"mechanics.transient", "mechanics"},
        {"mechanics.static", "mechanics"},      {"em.analyse", "electromagnetics"},   {"em.pattern", "electromagnetics"},
        {"em.array", "electromagnetics"},       {"optimization", "optimization"},     {"experiment", "experiments"},
        {"computing.request", "computing"},     {"adaptive.study", "adaptive"},       {"programmable.study", "programmable"},
        {"harvester.scene", "harvester"},       {"harvester.analysis", "harvester"},  {"harvester.study", "harvester"},
        {"harvester.compare", "harvester"},     {"harvester.check", "harvester"},     {"laboratory.import", "laboratory"},
        {"laboratory.calibrate", "laboratory"}, {"laboratory.validate", "laboratory"}, {"laboratory.apply", "laboratory"},
        {"laboratory.compare", "laboratory"},   {"laboratory.report", "laboratory"},  {"laboratory.preserve", "laboratory"},
        {"accounting.run", "accounting"},       {"accounting.scene", "accounting"},   {"accounting.flow", "accounting"},
        {"structure.analyze", "functional-structures"}, {"structure.sweep", "functional-structures"},
        {"metamaterial.focus", "metamaterial"}, {"metamaterial.compare", "metamaterial"}, {"metamaterial.difference", "metamaterial"},
        {"fpcm.evaluate", "fpcm"},              {"distributed.evaluate", "distributed"},
        {"matter.analyze", "matter"},           {"matter.view", "matter"},            {"matter.visualize", "matter"},
        {"matter.manufacturability", "matter"}, {"matter.compare", "matter"},         {"matter.evaluate", "matter"},
        {"optics.scene", "optics"},             {"optics.design", "optics"},          {"optics.forward", "optics"},
        {"optics.analysis", "optics"},          {"optics.view", "optics"}};
    return kinds;
}

const std::vector<std::string>& physicsEngines()
{
    static const std::vector<std::string> engines = [] {
        std::vector<std::string> e;
        for (const RunKind& k : runKinds())
            if (std::find(e.begin(), e.end(), k.engine) == e.end())
                e.push_back(k.engine);
        for (const char* other : {"workflow", "python", "experiment-data", "wave-experiment", "electric-bell", "resonant-pendulum", "matter-fabricator"})
            e.push_back(other);
        return e;
    }();
    return engines;
}

namespace {

// Whether this process can create files in an existing folder (write and search permission). The
// operating system is asked, for the effective user: the permission bits alone are not the answer.
// Root writes into a folder with no write bit (Fedora's /root is 0550); an ACL can grant or deny what
// the bits do not say; a read-only file system refuses what the bits allow (REQ-AUTO-20261207-001).
bool canCreateIn(const std::filesystem::path& folder)
{
    return ::faccessat(AT_FDCWD, folder.c_str(), W_OK | X_OK, AT_EACCESS) == 0;
}

std::string str(const json& j, const char* key)
{
    const auto it = j.find(key);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}

std::string runEngine(const std::string& what)
{
    for (const RunKind& k : runKinds())
        if (k.what == what)
            return k.engine;
    return "unknown:" + what;
}

// The engine of a profile's declared physics capability (physicsCapabilities()).
std::string capabilityEngine(const std::string& capability)
{
    if (capability == "workflow" || capability == "python" || capability == "experiment-data" || capability == "wave-experiment" ||
        capability == "electric-bell" || capability == "resonant-pendulum" || capability == "matter-fabricator")
        return capability;
    return runEngine(capability);
}

bool contains(const std::vector<std::string>& list, const std::string& item)
{
    return std::find(list.begin(), list.end(), item) != list.end();
}

// What prepares a presentation (the wave experiment, the bell, the pendulum, the Matter Fabricator's runs): later
// operations need it.
bool needsPreparation(const DemoStep& step)
{
    if (!presentationAction(step.action))
        return false;
    const std::string op = str(step.params, "op");
    return !op.empty() && op != "prepare" && op != "close";
}

// Steps after which the scene may hold objects the project file does not (or lack some it had).
bool changesScene(const DemoStep& step)
{
    if (step.action == "project-action" || step.action == "workflow" || step.action == "python" || step.action == "promote" ||
        step.action == "experiment-data")
        return true;
    if (step.action == "run") {
        const std::string what = str(step.params, "what");
        return what == "optimization" || (what.size() > 6 && what.compare(what.size() - 6, 6, ".scene") == 0);
    }
    return (step.action == "animate" || step.action == "bell" || step.action == "pendulum") && str(step.params, "op") == "prepare";
}

// Words, not object names: the camera's own subjects.
bool cameraKeyword(const std::string& s)
{
    return s == "scene" || s == "selection" || s == "field" || s == "ahead";
}

// The scene objects and bookmarks a camera description names (a shot, its path and its keys).
void cameraReferences(const json& p, std::vector<std::string>& objects, std::vector<std::string>& bookmarks)
{
    if (!p.is_object())
        return;
    for (const char* key : {"object", "region", "around", "relativeTo", "focus", "look", "subject"}) {
        const std::string s = str(p, key);
        if (!s.empty() && !cameraKeyword(s))
            objects.push_back(s);
    }
    if (const std::string b = str(p, "bookmark"); !b.empty())
        bookmarks.push_back(b);
    if (const auto path = p.find("path"); path != p.end())
        cameraReferences(*path, objects, bookmarks);
    if (const auto keys = p.find("keys"); keys != p.end() && keys->is_array())
        for (const json& k : *keys)
            cameraReferences(k, objects, bookmarks);
}



class Checker {
public:
    Checker(const DemoSequence& sequence, const DemoProfile* profile, const ValidationEnvironment& env)
        : sequence_(sequence), profile_(profile), env_(env)
    {
        report_.demonstration = profile && !profile->id.empty() ? profile->id : sequence.id;
        for (const std::string& c : validationCategories())
            counts_[c] = 0;
    }

    ValidationReport run()
    {
        physics();
        datasets();
        stepByStep();
        recording();
        output();
        for (const std::string& c : validationCategories())
            report_.checked.emplace_back(c, counts_[c]);
        return std::move(report_);
    }

private:
    void issue(const std::string& category, const std::string& severity, const std::string& step, const std::string& message)
    {
        report_.issues.push_back({category, severity, step, message});
    }
    void error(const std::string& category, const std::string& step, const std::string& message) { issue(category, "error", step, message); }
    void warning(const std::string& category, const std::string& step, const std::string& message) { issue(category, "warning", step, message); }
    void count(const std::string& category, int n = 1) { counts_[category] += n; }

    bool fileExists(const std::string& relative) const
    {
        if (relative.empty())
            return false;
        std::error_code ec;
        const std::filesystem::path p = std::filesystem::path(relative).is_absolute() ? std::filesystem::path(relative) : env_.resources / relative;
        return std::filesystem::is_regular_file(p, ec);
    }

    // --- physics ---------------------------------------------------------------------------------
    bool engineAvailable(const std::string& engine) const { return contains(env_.engines, engine); }

    std::string missingEngine(const std::string& engine) const
    {
        if (engine == "python")
            return "Python, which this installation cannot run" + (env_.pythonProblem.empty() ? std::string() : " (" + env_.pythonProblem + ")");
        return "the " + engine + " engine, which this installation does not provide";
    }

    void physics()
    {
        for (const DemoStep& s : sequence_.steps) {
            const std::string engine = engineOf(s);
            if (engine.empty())
                continue;
            count("physics");
            if (engine.rfind("unknown:", 0) == 0) {
                error("physics", s.id, "an unknown calculation '" + engine.substr(8) + "' (a run step calculates one of the kinds in DEMO_SEQUENCE_FORMAT.md)");
                continue;
            }
            if (!engineAvailable(engine))
                error("physics", s.id, "needs " + missingEngine(engine));
            if (s.action == "workflow") {
                const std::string id = str(s.params, "id");
                if (!contains(env_.workflows, id))
                    error("physics", s.id, "runs the workflow '" + id + "', which the workflow library does not have");
            }
        }
        if (!profile_)
            return;
        for (const std::string& capability : profile_->capabilities) {
            count("physics");
            const std::string engine = capabilityEngine(capability);
            if (engine.rfind("unknown:", 0) == 0)
                error("physics", {}, "declares the capability '" + capability + "', which no engine provides");
            else if (!engineAvailable(engine))
                error("physics", {}, "declares '" + capability + "', which needs " + missingEngine(engine));
        }
        const auto& actions = stepActions();
        for (const std::string& r : profile_->requires_) {
            count("physics");
            if (r == "python") {
                if (!engineAvailable("python"))
                    error("physics", {}, "requires " + missingEngine("python"));
            } else if (contains(env_.workflows, r) || contains(actions, r) || contains(physicsEngines(), r)) {
                if (contains(physicsEngines(), r) && !engineAvailable(r))
                    error("physics", {}, "requires " + missingEngine(r));
            } else {
                warning("physics", {}, "requires '" + r + "', which is neither Python, a workflow, a step action nor an engine");
            }
        }
    }

    // --- datasets ----------------------------------------------------------------------------------
    void dataset(const std::string& step, const std::string& file, const std::string& what)
    {
        count("datasets");
        if (!fileExists(file))
            error("datasets", step, what + " '" + file + "' is missing from the resources");
    }

    void datasets()
    {
        // The profile's datasets (RES-DEMO-030: a file or a description, with its origin).
        if (profile_)
            for (const DatasetReference& d : profile_->datasets) {
                if (d.file.empty()) {
                    count("datasets");
                    warning("datasets", {}, "the dataset '" + d.description + "' names no file, so it cannot be checked");
                } else {
                    dataset({}, d.file, "the dataset");
                }
            }
        for (const DemoStep& s : sequence_.steps) {
            if (s.action == "experiment-data" && str(s.params, "op") == "import-touchstone")
                dataset(s.id, str(s.params, "file"), "the measured or synthetic data file");
            if (s.action == "run" && str(s.params, "what") == "laboratory.import")
                dataset(s.id, str(s.params, "file"), "the laboratory data file");
        }
    }

    // --- the steps in order: geometry, visualization, dependencies, camera -------------------------
    struct SceneView {
        bool known = false;                // the objects are known (a project was read)
        std::vector<std::string> objects;  // names and ids
        std::string changedBy;             // a step that may have changed the scene since
        std::string project;               // which project (for the message)
    };

    void reference(const std::string& category, const std::string& step, const std::string& object, const std::string& role, bool failsTheStep)
    {
        count(category);
        if (!scene_.known || contains(scene_.objects, object))
            return;
        const std::string where = scene_.project.empty() ? "the project open now" : "the project '" + scene_.project + "'";
        if (!scene_.changedBy.empty())
            warning(category, step, role + " '" + object + "' is not in " + where + " as it opens; the step '" + scene_.changedBy + "' may create it");
        else if (failsTheStep)
            error(category, step, role + " '" + object + "' is not in " + where);
        else
            warning(category, step, role + " '" + object + "' is not in " + where + ": the calculation keeps its own selection");
    }

    void openProject(const DemoStep& s)
    {
        const std::string path = str(s.params, "path");
        count("geometry");
        scene_ = SceneView{};
        scene_.project = path;
        if (!fileExists(path)) {
            error("geometry", s.id, "the project '" + path + "' is missing from the resources");
            return;
        }
        if (!env_.projectObjects)
            return;
        std::string why;
        if (auto objects = env_.projectObjects(path, why)) {
            scene_.known = true;
            scene_.objects = std::move(*objects);
        } else {
            error("geometry", s.id, "the project '" + path + "' cannot be read: " + why);
        }
    }

    void annotations(const DemoStep& s)
    {
        for (const StepAnnotation& a : s.annotations) {
            if (a.anchor == "world" && !a.object.empty())
                reference("geometry", s.id, a.object, "an annotation's object", true);
            if (a.to.is_string())
                reference("geometry", s.id, a.to.get<std::string>(), "an annotation points at the object", true);
            if (!a.value.is_null() && a.value.is_object()) {
                count("dependencies");
                const std::string source = str(a.value, "step");
                if (!done_.count(source))
                    error("dependencies", s.id, "an annotation shows a number of the step '" + source + "', which does not come before it");
            }
        }
    }

    void camera(const std::string& step, const json& params, const std::string& what)
    {
        count("camera");
        if (Status st = validateCameraParams(params); !st)
            error("camera", step, what + ": " + st.message());
        std::vector<std::string> objects, bookmarks;
        cameraReferences(params, objects, bookmarks);
        for (const std::string& o : objects)
            reference("camera", step, o, "the camera frames the object", true);
        for (const std::string& b : bookmarks) {
            count("camera");
            const auto has = [&](const std::vector<CameraBookmark>& list) {
                return std::any_of(list.begin(), list.end(), [&](const CameraBookmark& k) { return k.id == b; });
            };
            if (!has(env_.bookmarks) && !has(sequence_.bookmarks))
                error("camera", step, "the camera bookmark '" + b + "' is neither bundled, the user's nor the sequence's own");
        }
    }

    // The layers of the visualization workspace as far as the sequence says (unknown until a clear).
    void layers(const DemoStep& s)
    {
        const json& p = s.params;
        const std::string op = str(p, "op");
        count("visualization");
        static const std::set<std::string> ops = {"import", "add", "update", "remove", "visible", "move", "technique", "preset", "clear", "time",
                                                  "probe", "save-state", "restore-state", "transition", "screenshot", "animate", "spotlight",
                                                  "sync", "compare", "ensemble"};
        if (!ops.count(op)) {
            error("visualization", s.id, "an unknown layers operation '" + op + "'");
            return;
        }
        if (isChoreography(op))
            if (Status st = validateChoreography(p); !st)
                error("visualization", s.id, st.message());
        const auto layer = [&](const std::string& id) {
            count("visualization");
            if (id.empty() || layers_.count(id))
                return;
            if (layersKnown_)
                error("visualization", s.id, "the layer '" + id + "' is not in the workspace at this point (it was not added after the last clear)");
            else
                warning("visualization", s.id, "the layer '" + id + "' is not added earlier in the sequence: the workspace must already hold it");
        };
        const auto state = [&](const std::string& name) {
            count("visualization");
            if (!name.empty() && !states_.count(name))
                warning("visualization", s.id, "the saved state '" + name + "' is not saved earlier in the sequence: the workspace must already hold it");
        };
        if (op == "clear") {
            layers_.clear();
            layersKnown_ = true;
        } else if (op == "add") {
            const std::string id = str(p.value("layer", json::object()), "id");
            if (id.empty())
                layersKnown_ = false;  // named by the workspace
            else
                layers_.insert(id);
        } else if (op == "ensemble") {
            if (p.value("replace", false)) {
                layers_.clear();
                layersKnown_ = true;
            }
            for (const json& l : p.value("layers", json::array())) {
                const std::string id = str(l, "id");
                if (id.empty())
                    layersKnown_ = false;
                else
                    layers_.insert(id);
            }
        } else if (op == "remove") {
            layer(str(p, "layer"));
            layers_.erase(str(p, "layer"));
        } else if (op == "update" || op == "visible" || op == "move" || op == "technique" || op == "animate") {
            layer(str(p, "layer"));
        } else if (op == "spotlight") {
            for (const json& l : p.value("layers", json::array()))
                if (l.is_string())
                    layer(l.get<std::string>());
        } else if (op == "preset" || op == "restore-state") {
            layersKnown_ = false;
            if (op == "restore-state")
                state(str(p, "name"));
        } else if (op == "save-state") {
            states_.insert(str(p, "name"));
        } else if (op == "transition") {
            state(str(p, "name"));
        } else if (op == "compare") {
            state(str(p, "from"));
            state(str(p, "to"));
        }
    }

    void stepByStep()
    {
        if (env_.openProjectKnown) {
            scene_.known = true;
            scene_.objects = env_.openObjects;
        }
        // The profile's initial view (applied after the first open-project).
        if (profile_ && !profile_->camera.empty())
            camera({}, profile_->camera, "the initial camera");
        if (profile_ && !profile_->visualization.empty()) {
            count("visualization");
            if (!profile_->visualization.is_object())
                error("visualization", {}, "the initial visualization is an object of domain: quantity");
            else
                for (const auto& [domain, quantity] : profile_->visualization.items())
                    if (Status st = validateVisualizationParams(json{{"domain", domain}, {"quantity", quantity}}); !st)
                        error("visualization", {}, "the initial visualization: " + st.message());
        }
        std::set<std::string> prepared;
        std::set<std::string> written;  // files earlier steps write into the run folder
        for (const DemoStep& s : sequence_.steps) {
            const json& p = s.params;
            if (s.action == "open-project")
                openProject(s);
            if (s.action == "select")
                reference("geometry", s.id, str(p, "object"), "the object to select", true);
            if (s.action == "expect" && p.contains("object") && p["object"].is_string())
                reference("geometry", s.id, p["object"].get<std::string>(), "the object expected", true);
            if (s.expect.contains("object") && s.expect["object"].is_string()) {
                // Checked after the step's action: a step that changes the scene expects what it made.
                if (changesScene(s))
                    count("geometry");
                else
                    reference("geometry", s.id, s.expect["object"].get<std::string>(), "the object expected", true);
            }
            if (s.action == "run") {
                const std::string what = str(p, "what");
                static const std::map<std::string, std::vector<const char*>> objectKeys = {
                    {"acoustics.field", {"region"}}, {"acoustics.focus", {"array", "target"}}, {"full-wave", {"region"}}, {"mechanics.modal", {"structure"}},
                    {"mechanics.harmonic", {"structure"}}, {"mechanics.transient", {"structure"}}, {"mechanics.static", {"structure"}}};
                if (const auto k = objectKeys.find(what); k != objectKeys.end())
                    for (const char* key : k->second)
                        if (const std::string o = str(p, key); !o.empty())
                            reference("geometry", s.id, o, "the " + std::string(key), false);
            }
            if (s.action == "camera")
                camera(s.id, p, "the camera");
            if (s.action == "visualization") {
                count("visualization");
                if (Status st = validateVisualizationParams(p); !st)
                    error("visualization", s.id, st.message());
            }
            if (s.action == "layers")
                layers(s);
            annotations(s);
            // Dependencies: what a step reads is made by an earlier one.
            if (needsPreparation(s)) {
                count("dependencies");
                if (!prepared.count(s.action))
                    error("dependencies", s.id, "the " + s.action + " operation '" + str(p, "op") + "' needs an earlier '" + s.action +
                                                    "' step with op 'prepare'");
            }
            if (s.action == "promote") {
                count("dependencies");
                if (!optimized_)
                    warning("dependencies", s.id, "promotes a candidate, and no earlier step runs an optimization: the project must already hold one");
            }
            if (s.action == "verify") {
                count("dependencies");
                const std::string step = str(p, "step");
                const std::string file = str(p, "file");
                if (!step.empty() && !done_.count(step))
                    error("dependencies", s.id, "verifies a number of the step '" + step + "', which does not come before it");
                if (!file.empty() && !written.count(file))
                    error("dependencies", s.id, "verifies a number in '" + file + "', which no earlier step writes");
            }
            for (const StepSound& sound : s.sounds)
                if (!sound.output.empty()) {
                    count("dependencies");
                    if (!written.count(sound.output))
                        error("dependencies", s.id, "plays the computed sound '" + sound.output + "', which no earlier step writes");
                } else {
                    count("recording");
                    if (!fileExists(sound.file))
                        error("recording", s.id, "the sound '" + sound.file + "' is missing from the resources");
                }
            if (!s.narration.audio.empty()) {
                count("recording");
                if (!fileExists(s.narration.audio))
                    error("recording", s.id, "the recorded voice-over '" + s.narration.audio + "' is missing from the resources");
            }
            // What this step makes for the later ones.
            if (presentationAction(s.action) && str(p, "op") == "prepare")
                prepared.insert(s.action);
            if (s.action == "run" && str(p, "what") == "optimization")
                optimized_ = true;
            if (const std::string f = str(p, "file"); !f.empty() && f.find('/') == std::string::npos)
                written.insert(f);
            if (changesScene(s) && scene_.changedBy.empty())
                scene_.changedBy = s.id;
            done_.insert(s.id);
        }
        // The profile's criteria read steps and files of the sequence.
        if (profile_)
            for (const VerificationCriterion& c : profile_->verification) {
                count("dependencies");
                if (!c.step.empty() && !done_.count(c.step))
                    error("dependencies", {}, "the check '" + c.id + "' reads the step '" + c.step + "', which the sequence does not have");
                if (!c.file.empty() && !written.count(c.file))
                    error("dependencies", {}, "the check '" + c.id + "' reads '" + c.file + "', which no step writes");
            }
    }

    // --- recording ----------------------------------------------------------------------------------
    void recording()
    {
        if (profile_ && !profile_->exportConfig.recordingProfile.empty()) {
            count("recording");
            if (!findRecordingProfile(profile_->exportConfig.recordingProfile))
                error("recording", {}, "the default recording profile '" + profile_->exportConfig.recordingProfile + "' does not exist");
        }
        if (!env_.recordingProfile.empty()) {
            count("recording");
            if (const RecordingProfile* r = findRecordingProfile(env_.recordingProfile); !r)
                error("recording", {}, "the recording profile '" + env_.recordingProfile + "' does not exist");
            else if (Status st = r->validate(); !st)
                error("recording", {}, "the recording profile '" + env_.recordingProfile + "': " + st.message());
        }
        if (env_.frames || env_.video) {
            count("recording");
            if (env_.frameRate < 0.0 || env_.frameRate > 240.0 || (env_.frames && !env_.video && env_.frameRate == 0.0))
                error("recording", {}, "a frame rate between 0 and 240 frames per second is needed to record");
        }
        if (env_.video) {
            count("recording");
            if (!env_.encoderAvailable)
                error("recording", {}, "a video is asked for, and no video encoder (ffmpeg) was found: install ffmpeg or record frames only");
        }
        if (env_.package && !env_.video) {
            count("recording");
            warning("recording", {}, "a presentation package is asked for without a video: it will hold the manifests and results only");
        }
        if (env_.voice && !env_.synthesizerAvailable) {
            int unvoiced = 0;
            for (const DemoStep& s : sequence_.steps)
                if (!narrationText(s).empty() && s.narration.audio.empty())
                    ++unvoiced;
            count("recording");
            if (unvoiced > 0)
                warning("recording", {}, std::to_string(unvoiced) + " narrated step(s) have no recorded voice-over and no voice synthesizer was found: "
                                                                     "their narration is shown, not spoken");
        }
    }

    // --- output -------------------------------------------------------------------------------------
    void output()
    {
        count("output");
        if (env_.output.empty()) {
            error("output", {}, "no output folder is set for the run");
        } else {
            std::error_code ec;
            std::filesystem::path existing = env_.output;
            while (!existing.empty() && !std::filesystem::exists(existing, ec) && existing.has_parent_path() && existing.parent_path() != existing)
                existing = existing.parent_path();
            if (std::filesystem::exists(env_.output, ec) && !std::filesystem::is_directory(env_.output, ec))
                error("output", {}, "the output location is a file, not a folder");
            else if (existing.empty() || !std::filesystem::is_directory(existing, ec))
                error("output", {}, "the output folder cannot be created (no existing folder above it)");
            else if (!canCreateIn(existing))
                error("output", {}, "the output folder is not writable");
        }
        if ((env_.frames || env_.video) && env_.freeBytes >= 0.0 && env_.freeBytes < 1e9) {
            count("output");
            warning("output", {}, "less than 1 GB is free where the run writes: a recording's frames may not fit");
        }
        std::map<std::string, std::string> exports, captures;
        for (const DemoStep& s : sequence_.steps) {
            if (s.action == "export") {
                count("output");
                const std::string f = str(s.params, "file");
                if (const auto [it, fresh] = exports.emplace(f, s.id); !fresh)
                    warning("output", s.id, "writes '" + f + "' again (the step '" + it->second + "' writes it first): the first is overwritten");
            }
            if (s.action == "capture") {
                count("output");
                const std::string f = str(s.params, "name");
                if (const auto [it, fresh] = captures.emplace(f, s.id); !fresh)
                    warning("output", s.id, "captures '" + f + "' again (the step '" + it->second + "' captures it first): the first is overwritten");
            }
        }
    }

    const DemoSequence& sequence_;
    const DemoProfile* profile_;
    const ValidationEnvironment& env_;
    ValidationReport report_;
    std::map<std::string, int> counts_;
    SceneView scene_;
    std::set<std::string> done_;  // the steps before the one checked
    std::set<std::string> layers_, states_;
    bool layersKnown_ = false;
    bool optimized_ = false;
};

}  // namespace

std::string engineOf(const DemoStep& step)
{
    if (step.action == "run")
        return runEngine(str(step.params, "what"));
    if (step.action == "workflow" || step.action == "python" || step.action == "experiment-data")
        return step.action;
    if (str(step.params, "op") == "prepare") {
        if (step.action == "animate")
            return "wave-experiment";
        if (step.action == "bell")
            return "electric-bell";
        if (step.action == "pendulum")
            return "resonant-pendulum";
        if (step.action == "fabricator")
            return "matter-fabricator";
    }
    return {};
}

std::string ValidationIssue::text() const
{
    return category + ": " + (step.empty() ? std::string() : step + ": ") + message;
}

bool ValidationReport::ok() const
{
    return errors() == 0;
}

int ValidationReport::errors() const
{
    return static_cast<int>(std::count_if(issues.begin(), issues.end(), [](const ValidationIssue& i) { return i.severity == "error"; }));
}

int ValidationReport::warnings() const
{
    return static_cast<int>(issues.size()) - errors();
}

std::vector<const ValidationIssue*> ValidationReport::in(const std::string& category) const
{
    std::vector<const ValidationIssue*> out;
    for (const ValidationIssue& i : issues)
        if (i.category == category)
            out.push_back(&i);
    return out;
}

std::string ValidationReport::summary() const
{
    int checks = 0;
    for (const auto& [category, n] : checked)
        checks += n;
    std::ostringstream s;
    const int e = errors(), w = warnings();
    if (e == 0 && w == 0) {
        s << "Ready: " << checks << " checks, no problems.";
        return s.str();
    }
    s << (e == 0 ? "Ready" : "Not ready") << ": " << checks << " checks, " << e << (e == 1 ? " error" : " errors") << ", " << w
      << (w == 1 ? " warning." : " warnings.");
    for (const ValidationIssue& i : issues)
        if (i.severity == "error")
            s << " " << i.text() << ".";
    return s.str();
}

json ValidationReport::toJson() const
{
    json issuesJson = json::array();
    for (const ValidationIssue& i : issues) {
        json j = {{"category", i.category}, {"severity", i.severity}, {"message", i.message}};
        if (!i.step.empty())
            j["step"] = i.step;
        issuesJson.push_back(j);
    }
    json checks = json::object();
    for (const auto& [category, n] : checked)
        checks[category] = n;
    return {{"demonstration", demonstration}, {"ok", ok()}, {"errors", errors()}, {"warnings", warnings()}, {"checked", checks}, {"issues", issuesJson}};
}

ValidationReport validateDemonstration(const DemoSequence& sequence, const DemoProfile* profile, const ValidationEnvironment& environment)
{
    // The components first (RES-DEMO-029): the other parts check the steps they become.
    if (!usesComponents(sequence)) {
        ValidationReport r = Checker(sequence, profile, environment).run();
        return r;
    }
    std::vector<ComponentUse> uses;
    Result<DemoSequence> expanded = environment.components ? expandComponents(sequence, *environment.components, &uses)
                                                           : Result<DemoSequence>::failure("the sequence uses components, and none are known here");
    if (!expanded) {
        ValidationReport r;
        r.demonstration = profile && !profile->id.empty() ? profile->id : sequence.id;
        r.issues.push_back({"components", "error", {}, expanded.message()});
        for (const std::string& c : validationCategories())
            r.checked.emplace_back(c, c == "components" ? 1 : 0);
        return r;
    }
    ValidationReport r = Checker(expanded.value(), profile, environment).run();
    for (auto& [category, n] : r.checked)
        if (category == "components")
            n += static_cast<int>(uses.size());
    for (const ComponentUse& u : uses)
        if (u.origin == "user")
            r.issues.push_back({"components", "warning", u.step,
                                "uses the component '" + u.component + "' of this user: another installation needs it too (a package carries it)"});
    return r;
}

}  // namespace resonant::demo
