#include "demo/DemoAuthoring.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace resonant::demo {

using json = nlohmann::json;

namespace {

constexpr double kDegrees = 180.0 / 3.14159265358979323846;

Result<DemoSequence> checked(DemoSequence s)
{
    if (Status st = s.validate(); !st)
        return Result<DemoSequence>::failure(st.message());
    return s;
}

std::vector<DemoStep>::iterator stepIn(DemoSequence& s, const std::string& id)
{
    return std::find_if(s.steps.begin(), s.steps.end(), [&](const DemoStep& d) { return d.id == id; });
}

bool used(const DemoSequence& s, const std::string& id)
{
    return std::any_of(s.steps.begin(), s.steps.end(), [&](const DemoStep& d) { return d.id == id; });
}

std::string freshId(const DemoSequence& s, const std::string& stem)
{
    for (int n = 1;; ++n) {
        const std::string id = stem + "-" + std::to_string(n);
        if (!used(s, id))
            return id;
    }
}

// The parameters a new step of each action starts with: what it needs, with placeholders the author
// replaces where only the author can know (an object's name, a workflow).
json templateParams(const std::string& action, const DemoSequence& s, const std::string& id)
{
    if (action == "open-project")
        return {{"path", "examples/foundation/primitives.resonant"}};
    if (action == "workspace" || action == "show")
        return {{"panel", "scene"}};
    if (action == "select")
        return {{"object", "object-name"}};
    if (action == "camera")
        return {{"op", "move"}, {"bookmark", "overview"}, {"seconds", 2.0}};
    if (action == "visualization")
        return {{"domain", "acoustics"}, {"quantity", "magnitude"}};
    if (action == "run")
        return {{"what", "acoustics.field"}};
    if (action == "help")
        return {{"topic", "demo-studio"}};
    if (action == "capture")
        return {{"name", id + ".png"}, {"target", "window"}};
    if (action == "pause")
        return {{"text", "What the presenter says here."}};
    if (action == "python")
        return {{"code", "print('hello from the demonstration')"}};
    if (action == "workflow")
        return {{"id", "workflow-id"}};
    if (action == "promote")
        return {{"candidate", "best"}};
    if (action == "presenter")
        return {{"on", true}};
    if (action == "project-action")
        return {{"id", "scene.set"}, {"params", json::object()}};
    if (action == "experiment-data")
        return {{"op", "import-touchstone"}, {"experiment", "experiment-id"}, {"file", "examples/experiments/data.s2p"}};
    if (action == "export")
        return {{"method", "ResultsService/ListResults"}, {"request", json::object()}, {"file", id + ".json"}};
    if (action == "animate" || action == "bell" || action == "pendulum")
        return {{"op", "prepare"}};
    if (action == "layers")
        return {{"op", "clear"}};
    if (action == "marker")
        return {{"name", id}};
    if (action == "wait")
        return {{"until", "idle"}};
    if (action == "playback")  // RES-DEMO-027: a millisecond of simulated time over ten seconds; the author names the data
        return {{"kind", "transient"}, {"from", 0.0}, {"to", 1e-3}, {"rate", 1e-4}};
    if (action == "use")
        return {{"component", "orbit-reveal"}};  // a reusable component (RES-DEMO-029); its parameters go in `with`
    if (action == "verify") {
        // A number of the last step so far (the author points it at the right one).
        const std::string source = s.steps.empty() ? std::string("step-id") : s.steps.back().id;
        return {{"step", source}, {"pointer", "/value"}, {"min", 0.0}, {"description", "what the number shows"}};
    }
    return json::object();
}

// The fields of a keyframe-track camera step that are not its keys' (they are kept when the keys change).
bool keepsWithKeys(const std::string& key)
{
    return key == "safety" || key == "easing" || key == "transition" || key == "grid" || key == "axes";
}

}  // namespace

json stepToJson(const DemoStep& step)
{
    DemoSequence s;
    s.id = "step";
    s.steps.push_back(step);
    return toJson(s)["steps"][0];
}

Result<DemoStep> stepFromJson(const json& j)
{
    if (!j.is_object())
        return Result<DemoStep>::failure("a step is a JSON object");
    // The steps it reads (a verification, numbers shown) stand in front of it as markers: whether they
    // come before it is the sequence's check, not the step's.
    json steps = json::array();
    std::set<std::string> read;
    const auto reads = [&](const json& v) {
        if (v.is_object() && v.contains("step") && v["step"].is_string() && v["step"].get<std::string>() != j.value("id", std::string()))
            read.insert(v["step"].get<std::string>());
    };
    if (j.value("action", std::string()) == "verify")
        reads(j.value("params", json::object()));
    if (j.contains("annotations") && j["annotations"].is_array())
        for (const json& a : j["annotations"])
            if (a.is_object())
                reads(a.value("value", json()));
    for (const std::string& id : read)
        steps.push_back({{"id", id}, {"action", "marker"}, {"params", {{"name", id}}}});
    steps.push_back(j);
    const json doc = {{"format", kSequenceFormat}, {"version", kFormatVersion}, {"id", "step"}, {"steps", steps}};
    try {
        auto s = sequenceFromJson(doc);
        if (!s)
            return Result<DemoStep>::failure(s.message());
        return s.value().steps.back();
    } catch (const std::exception& e) {
        return Result<DemoStep>::failure(std::string("the step cannot be read: ") + e.what());
    }
}

DemoStep stepTemplate(const std::string& action, const DemoSequence& sequence)
{
    DemoStep d;
    d.id = freshId(sequence, action.empty() ? std::string("step") : action);
    d.action = action;
    d.params = templateParams(action, sequence, d.id);
    return d;
}

Result<DemoSequence> insertStep(const DemoSequence& sequence, int index, const DemoStep& step)
{
    if (index < 0 || index > static_cast<int>(sequence.steps.size()))
        return Result<DemoSequence>::failure("a step goes at a place between 1 and " + std::to_string(sequence.steps.size() + 1));
    if (used(sequence, step.id))
        return Result<DemoSequence>::failure("the sequence already has a step '" + step.id + "'");
    DemoSequence s = sequence;
    s.steps.insert(s.steps.begin() + index, step);
    return checked(std::move(s));
}

Result<DemoSequence> removeStep(const DemoSequence& sequence, const std::string& id)
{
    DemoSequence s = sequence;
    const auto it = stepIn(s, id);
    if (it == s.steps.end())
        return Result<DemoSequence>::failure("the sequence has no step '" + id + "'");
    if (s.steps.size() == 1)
        return Result<DemoSequence>::failure("a demonstration keeps at least one step");
    s.steps.erase(it);
    if (Status st = s.validate(); !st)
        return Result<DemoSequence>::failure("the step '" + id + "' cannot be removed: " + st.message());
    return s;
}

Result<DemoSequence> duplicateStep(const DemoSequence& sequence, const std::string& id)
{
    DemoSequence s = sequence;
    const auto it = stepIn(s, id);
    if (it == s.steps.end())
        return Result<DemoSequence>::failure("the sequence has no step '" + id + "'");
    DemoStep copy = *it;
    std::string stem = id;
    // "orbit-2" copies as "orbit-3", not "orbit-2-1".
    if (const auto dash = stem.rfind('-'); dash != std::string::npos && dash + 1 < stem.size() &&
                                           std::all_of(stem.begin() + static_cast<long>(dash) + 1, stem.end(), [](char c) { return c >= '0' && c <= '9'; }))
        stem = stem.substr(0, dash);
    copy.id = freshId(s, stem);
    if (copy.action == "capture" && copy.params.contains("name"))
        copy.params["name"] = copy.id + ".png";
    if (copy.action == "export" && copy.params.contains("file"))
        copy.params["file"] = copy.id + ".json";
    if (copy.action == "marker")
        copy.params["name"] = copy.id;
    const long at = std::distance(s.steps.begin(), it) + 1;
    s.steps.insert(s.steps.begin() + at, std::move(copy));
    return checked(std::move(s));
}

Result<DemoSequence> replaceStep(const DemoSequence& sequence, const std::string& id, const DemoStep& content)
{
    DemoSequence s = sequence;
    const auto it = stepIn(s, id);
    if (it == s.steps.end())
        return Result<DemoSequence>::failure("the sequence has no step '" + id + "'");
    if (content.id.empty())
        return Result<DemoSequence>::failure("a step needs an id");
    if (content.id != id && used(s, content.id))
        return Result<DemoSequence>::failure("the sequence already has a step '" + content.id + "'");
    *it = content;
    if (content.id != id)
        for (DemoStep& d : s.steps) {
            if (d.action == "verify" && d.params.value("step", std::string()) == id)
                d.params["step"] = content.id;
            for (StepAnnotation& a : d.annotations)
                if (a.value.is_object() && a.value.value("step", std::string()) == id)
                    a.value["step"] = content.id;
        }
    return checked(std::move(s));
}

Result<DemoSequence> setStepNotes(const DemoSequence& sequence, const std::string& id, const std::string& text, const StepNotes& parts)
{
    DemoSequence s = sequence;
    const auto it = stepIn(s, id);
    if (it == s.steps.end())
        return Result<DemoSequence>::failure("the sequence has no step '" + id + "'");
    StepNotes cleaned = parts;
    for (auto* list : {&cleaned.talkingPoints, &cleaned.keyResults, &cleaned.warnings})
        list->erase(std::remove_if(list->begin(), list->end(), [](const std::string& line) { return line.find_first_not_of(" \t") == std::string::npos; }),
                    list->end());
    it->notes = text;
    it->notesParts = cleaned;
    return checked(std::move(s));
}

Result<DemoSequence> setStepParams(const DemoSequence& sequence, const std::string& id, const json& params)
{
    if (!params.is_object())
        return Result<DemoSequence>::failure("a step's parameters are a JSON object");
    DemoSequence s = sequence;
    const auto it = stepIn(s, id);
    if (it == s.steps.end())
        return Result<DemoSequence>::failure("the sequence has no step '" + id + "'");
    it->params = params;
    return checked(std::move(s));
}

std::vector<json> cameraKeys(const DemoStep& step)
{
    std::vector<json> keys;
    if (step.action != "camera")
        return keys;
    const auto k = step.params.find("keys");
    if (k != step.params.end() && k->is_array())
        for (const json& key : *k)
            keys.push_back(key);
    return keys;
}

json cameraKey(double time, const CameraState& c)
{
    const auto round = [](double v, double unit) { return std::round(v / unit) * unit; };
    return {{"time", round(time, 1e-3)},
            {"target", json::array({round(c.target.x(), 1e-6), round(c.target.y(), 1e-6), round(c.target.z(), 1e-6)})},
            {"yaw", round(c.yaw * kDegrees, 1e-3)},
            {"pitch", round(c.pitch * kDegrees, 1e-3)},
            {"distance", round(c.distance, 1e-6)},
            {"fov", round(c.fov * kDegrees, 1e-3)}};
}

Result<DemoSequence> setCameraKeys(const DemoSequence& sequence, const std::string& id, std::vector<json> keys)
{
    DemoSequence s = sequence;
    const auto it = stepIn(s, id);
    if (it == s.steps.end())
        return Result<DemoSequence>::failure("the sequence has no step '" + id + "'");
    if (it->action != "camera")
        return Result<DemoSequence>::failure("the step '" + id + "' is not a camera step");
    if (keys.empty())
        return Result<DemoSequence>::failure("a keyframe track needs at least one key");
    for (const json& k : keys)
        if (!k.is_object() || !k.contains("time") || !k["time"].is_number())
            return Result<DemoSequence>::failure("every camera keyframe has a time");
    std::stable_sort(keys.begin(), keys.end(), [](const json& a, const json& b) { return a["time"].get<double>() < b["time"].get<double>(); });
    json params = {{"op", "keyframes"}, {"keys", keys}};
    for (const auto& [key, value] : it->params.items())
        if (keepsWithKeys(key))
            params[key] = value;
    // (A lead-in belongs to paths, fly-throughs and tracks: a keyframe track moves to its first key by that key's time.)
    it->params = params;
    if (Status st = s.validate(); !st)
        return Result<DemoSequence>::failure("the keys are refused: " + st.message());
    return s;
}

std::vector<json> visualizationState(const json& layers)
{
    if (!layers.is_array() || layers.empty())
        return {};
    if (layers.size() == 1)
        return {json{{"op", "clear"}}, json{{"op", "add"}, {"layer", layers[0]}}};
    return {json{{"op", "ensemble"}, {"replace", true}, {"layers", layers}}};
}

Result<DemoProfile> editProfile(const DemoProfile& profile, const json& changes)
{
    if (!changes.is_object())
        return Result<DemoProfile>::failure("the profile's changes are a JSON object");
    json j = toJson(profile);
    for (const auto& [key, value] : changes.items()) {
        if (key == "id" || key == "format" || key == "version")
            return Result<DemoProfile>::failure("a profile's " + key + " is not changed here (save it under a new id instead)");
        if (key == "story" && value.is_object() && j["story"].is_object()) {
            for (const auto& [part, text] : value.items())
                j["story"][part] = text;
            continue;
        }
        if (value.is_null())
            j.erase(key);
        else
            j[key] = value;
    }
    try {
        auto edited = profileFromJson(j);
        if (!edited)
            return edited;
        if (Status st = edited.value().validate(); !st)
            return Result<DemoProfile>::failure(st.message());
        return edited;
    } catch (const std::exception& e) {
        return Result<DemoProfile>::failure(std::string("the profile cannot be read: ") + e.what());
    }
}

Result<DemoDraft> newDemonstration(const std::string& id, const std::string& name)
{
    using R = Result<DemoDraft>;
    if (id.empty() || id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") != std::string::npos)
        return R::failure("a demonstration's id is lower-case letters, digits and hyphens");
    if (name.empty())
        return R::failure("a demonstration needs a name");
    DemoDraft d;
    d.sequence.id = id;
    d.sequence.name = name;
    DemoStep first = stepTemplate("workspace", d.sequence);
    first.id = "start";
    first.description = "The first step: the scene tree.";
    d.sequence.steps.push_back(first);
    d.profile.id = id;
    d.profile.name = name;
    d.profile.sequence = "demos/sequences/" + id + ".json";
    d.profile.story.problem = "The problem this demonstration shows (to be written).";
    d.profile.story.calculate = "What Resonant calculates in it (to be written).";
    d.profile.story.assumptions = "The models' assumptions (to be written).";
    if (Status st = d.sequence.validate(); !st)
        return R::failure(st.message());
    if (Status st = d.profile.validate(); !st)
        return R::failure(st.message());
    return d;
}

}  // namespace resonant::demo
