#include "demo/Demo.h"

#include "demo/Recording.h"
#include "demo/ScientificAnimation.h"
#include "demo/VisualizationChoreography.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>

namespace resonant::demo {

using json = nlohmann::json;

const std::vector<std::string>& stepActions()
{
    static const std::vector<std::string> actions = {
        "open-project",   // params: path (relative to the resource root)
        "workspace",      // params: panel, tab
        "select",         // params: object (id or name)
        "camera",         // params: preset (front|top|right|iso|reset|frame-all|frame-selection) and/or yaw, pitch (deg),
                          //         distance, zoom (a factor), target [x, y, z], grid, axes (bool): applied at once; or a
                          //         shot (RES-DEMO-024): op (move|orbit|pan|zoom|dolly|focus|bookmark|keyframes|path|fly|track),
                          //         seconds, transition, easing, bookmark, object/region/feature, fov, position, keys, path,
                          //         safety, ... (docs/demos/CAMERA_CHOREOGRAPHY.md)
        "visualization",  // params: domain (acoustics|mechanics|em), quantity (visualizationQuantities()), animate (bool)
        "run",            // params: what (acoustics.field|acoustics.focus|full-wave|mechanics.modal|mechanics.harmonic|
                          //         mechanics.transient|mechanics.static|em.analyse|em.pattern|em.array|optimization|experiment|
                          //         computing.request|adaptive.study|programmable.study|harvester.*|structure.analyze|structure.sweep|
                          //         metamaterial.focus|metamaterial.compare|matter.*|optics.*), ...; waits for completion
        "show",           // params: panel, tab, result (index), item
        "help",           // params: topic
        "capture",        // params: name, target (window|viewport|<dock>), page, annotations
        "pause",          // params: text (waits for the presenter's Next; passes at once when unattended)
        "python",         // params: code; runs in the console's worker and waits for it
        "workflow",       // params: id, parameters; runs a workflow template on the open project
        "promote",        // params: candidate (best|<id>)
        "expect",         // params: the checks of `expect` without an action
        "presenter",      // params: on (bool)
        "project-action", // params: id (a workflow action: scene.set, em.steer, acoustics.focus, ...), params; one undoable change
        "experiment-data",// params: op (import-touchstone | compare), experiment, file; labelled measured or synthetic data
        "export",         // params: method (a read-only method of the automation contract), request (its JSON), file (in the run folder)
        "animate",        // params: op (prepare | await | move | present | play | export | expect | close) of the project's wave experiment:
                          //         calculates its configurations (waiting, or in the background and awaited later), moves the camera,
                          //         shows their recorded time steps, plays a piece of simulated time with a camera move
        "bell",           // params: op (prepare | await | show | play | export | expect | close) of the project's Electric Bell: calculates it in the
                          //         background, shows a scene, plays a clock with a camera move; `says` checks the numbers a narration states
        "pendulum",       // params: op (prepare | show | play | export | close) of the project's Resonant Pendulum (REQ-CHAT-20261128-053):
                          //         calculates it in the background, shows a scene, a run and a time, plays a run's time (or the resonance
                          //         sweep) with a camera move, writes its report into the run folder
        "fabricator",     // params: op (prepare | await | show | play | close) of the project's Matter Fabricator Studio experiments
                          //         (REQ-CHAT-20261130-019): runs them in the background, shows a run through the Studio with its
                          //         quantities in the viewport, plays a part of its span (times, "start", "end" or phases) with a camera move
        "layers",         // params: op (animate | spotlight | sync | compare | ensemble: RES-DEMO-026, VisualizationChoreography;
                          //         import | add | update | remove | visible | move | technique | preset | clear | time | probe |
                          //         save-state | restore-state | transition | screenshot) of the visualization workspace (REQ-CHAT-20261128-030)
        "marker",         // params: name, description; records a recording marker (step, time, frame) in the manifest (RES-DEMO-023)
        "wait",           // params: until (idle: every running calculation has finished); event-based, bounded by the time limit
        "verify",         // params: a numerical verification criterion (step or file, pointer, min and/or max, unit, description)
        "playback",       // params: kind (transient | harmonic | modal: RES-DEMO-027, ScientificAnimation) with from, to, rate or seconds;
                          //         frequency, phase, phaseReference, cyclesPerSecond, cycles, amplitudeScale; mode or modes, result,
                          //         dataset; graph {dataset, point, component}; overlay; or op close: plays simulation data on one clock
        "use",            // params: component (a reusable component's id: camera sequence, visualization preset, presentation
                          //         sequence or data display), with (its parameters); replaced by the component's steps before
                          //         the sequence is checked, laid out or run (RES-DEMO-029, DemoComponents)
    };
    return actions;
}

const std::vector<std::string>& captionProvenances()
{
    static const std::vector<std::string> p = {"computed", "idealized", "synthetic", "measured", "explanatory"};
    return p;
}

const std::vector<std::string>& physicsCapabilities()
{
    static const std::vector<std::string> c = {
        // the `run` kinds
        "acoustics.field", "acoustics.focus", "full-wave", "mechanics.modal", "mechanics.harmonic", "mechanics.transient",
        "mechanics.static", "em.analyse", "em.pattern", "em.array", "optimization", "experiment", "computing.request",
        "adaptive.study", "structure.analyze", "structure.sweep", "metamaterial.focus", "metamaterial.compare", "metamaterial.difference",
        "fpcm.evaluate", "distributed.evaluate",
        // architected matter (Demo K: REQ-CHAT-20261128-050)
        "matter.analyze", "matter.view", "matter.visualize", "matter.manufacturability", "matter.compare", "matter.evaluate",
        // Sculpting Light's optical engineering (REQ-CHAT-20261206-007): a configuration kept, a design, a forward
        // validation, an analysis and the six views, through OpticsService
        "optics.scene", "optics.design", "optics.forward", "optics.analysis", "optics.view",
        // the laboratory's operations (Demo L, and Demo G's calibration and validation: REQ-CHAT-20261128-047)
        "laboratory.import", "laboratory.compare", "laboratory.calibrate", "laboratory.validate", "laboratory.apply", "laboratory.preserve",
        "laboratory.report",
        // the calculations of other step actions
        "workflow", "python", "experiment-data", "wave-experiment", "electric-bell", "resonant-pendulum",
        // the Matter Fabricator Studio's runs (Demo W: REQ-CHAT-20261130-019)
        "matter-fabricator"};
    return c;
}

const std::vector<std::pair<std::string, std::vector<std::string>>>& visualizationQuantities()
{
    static const std::vector<std::pair<std::string, std::vector<std::string>>> q = {
        {"acoustics", {"magnitude", "phase", "instantaneous", "intensity", "decibels"}},
        {"mechanics", {"displacement", "normal", "x", "y", "z", "velocity", "acceleration", "von-mises"}},
        {"em", {"magnitude", "phase", "instantaneous", "decibels"}}};
    return q;
}

// --- presentation annotations, pace and transitions (RES-DEMO-025) ---------------------------------

const std::vector<std::string>& annotationKinds()
{
    static const std::vector<std::string> kinds = {"callout", "label", "arrow", "leader", "highlight", "box", "marker", "value", "quantity", "equation", "legend", "title", "set"};
    return kinds;
}

const std::vector<std::string>& paceModes()
{
    static const std::vector<std::string> modes = {"auto", "fixed", "presenter", "condition", "calculation"};
    return modes;
}

namespace {

bool isColour(const std::string& c)
{
    return c.size() == 7 && c[0] == '#' && std::all_of(c.begin() + 1, c.end(), [](char ch) { return std::isxdigit(static_cast<unsigned char>(ch)) != 0; });
}

bool isPointJson(const json& v, size_t n)
{
    return v.is_array() && v.size() == n && std::all_of(v.begin(), v.end(), [](const json& x) { return x.is_number(); });
}

const std::set<std::string>& expectKeys()
{
    static const std::set<std::string> keys = {"object", "minModes", "minCandidates", "acousticResults", "consoleContains", "patternContains", "undoAvailable", "revisions"};
    return keys;
}

// One annotation checked on its own (the steps it reads are checked with the sequence).
std::string annotationProblem(const StepAnnotation& a)
{
    const auto& kinds = annotationKinds();
    if (std::find(kinds.begin(), kinds.end(), a.kind) == kinds.end())
        return "unknown annotation kind '" + a.kind + "'";
    // An annotation set (RES-DEMO-029) names its component and its parameters; the set's own annotations are checked
    // when the sequence is expanded.
    if (a.kind == "set") {
        if (a.set.empty())
            return "an annotation set names its component (set)";
        if (!a.with.is_object())
            return "an annotation set's parameters are an object (with)";
        return {};
    }
    if (!a.set.empty() || !a.with.empty())
        return "only an annotation of kind set names a set (set, with)";
    if (a.anchor != "window" && a.anchor != "viewport" && a.anchor != "world")
        return "an annotation is anchored to the window or to the viewport, or placed in the world";
    if (a.anchor == "world") {
        if (a.point.has_value() == !a.object.empty())
            return "an annotation in the world is at a coordinate (point) or on a scientific object (object), one of them";
        if (a.kind == "legend" || a.kind == "equation" || a.kind == "title")
            return "a " + a.kind + " is placed on the screen (window or viewport), not in the world";
    } else {
        if (!(a.x >= 0.0 && a.x <= 1.0 && a.y >= 0.0 && a.y <= 1.0))
            return "an annotation lies inside its anchor (x and y between 0 and 1)";
        if (a.point || !a.object.empty())
            return "a point or an object places an annotation in the world (anchor world)";
    }
    if (a.kind == "box" && a.object.empty())
        return "a bounding box is an object's (object, anchor world)";
    if (a.kind == "callout" && a.text.empty())
        return "an annotation says what it points at (text)";
    if ((a.kind == "label" || a.kind == "leader" || a.kind == "equation" || a.kind == "quantity" || a.kind == "title") && a.text.empty())
        return "a " + a.kind + " says what it shows (text)";
    if (!a.subtitle.empty() && a.kind != "title")
        return "only a title has a subtitle";
    if (a.kind == "arrow" || a.kind == "leader") {
        const bool screen = isPointJson(a.to, 2) && a.to[0].get<double>() >= 0.0 && a.to[0].get<double>() <= 1.0 && a.to[1].get<double>() >= 0.0 &&
                            a.to[1].get<double>() <= 1.0;
        if (!screen && !isPointJson(a.to, 3) && !(a.to.is_string() && !a.to.get<std::string>().empty()))
            return "an " + a.kind + " points at [x, y] (fractions of its anchor), [x, y, z] (m) or an object (to)";
    } else if (!a.to.is_null()) {
        return "only an arrow or a leader points at something (to)";
    }
    if (a.kind == "highlight") {
        if (!(a.width > 0.0))
            return "a highlight has a size (width; and height on the screen)";
        if (a.anchor != "world" && !(a.height > 0.0 && a.width <= 1.0 && a.height <= 1.0))
            return "a highlight on the screen is a rectangle of width and height, fractions of its anchor";
    }
    if (a.kind == "value" || a.kind == "quantity") {
        const bool hasValue = !a.value.is_null();
        if (a.kind == "value" && !hasValue)
            return "a numerical callout shows a number this run computed: value {step, pointer}";
        if (hasValue && !(a.value.is_object() && a.value.size() == 2 && a.value.contains("step") && a.value["step"].is_string() &&
                          a.value.contains("pointer") && a.value["pointer"].is_string() && a.value["pointer"].get<std::string>().rfind("/", 0) == 0))
            return "a value is {step: an earlier step's id, pointer: a JSON pointer into its result}";
        if (a.unit.empty())
            return "a " + a.kind + " states its unit (unit)";
        if (a.digits < 1 || a.digits > 15)
            return "a value shows 1 to 15 significant digits";
    } else if (!a.value.is_null()) {
        return "only a value or a quantity shows a computed number";
    }
    if (a.kind == "legend") {
        if (a.legend.empty())
            return "a legend has entries [colour, label]";
        for (const auto& [colour, label] : a.legend)
            if (!isColour(colour) || label.empty())
                return "a legend entry is a colour #rrggbb and a label";
    }
    if (!a.color.empty() && !isColour(a.color))
        return "an annotation's colour is #rrggbb";
    if (a.at < 0.0 || a.seconds < 0.0 || a.fadeIn < 0.0 || a.fadeOut < 0.0 || a.at > 3600.0 || a.seconds > 3600.0)
        return "an annotation's time (at, seconds, fadeIn, fadeOut) is from 0 to 3600 s";
    if (a.seconds > 0.0 && a.fadeIn + a.fadeOut > a.seconds + 1e-12)
        return "an annotation's fades fit within the time it is shown";
    return {};
}

}  // namespace

json toJson(const StepAnnotation& a)
{
    json j = {{"text", a.text}, {"anchor", a.anchor}};
    if (a.anchor != "world") {
        j["x"] = a.x;
        j["y"] = a.y;
    }
    if (a.kind != "callout")
        j["kind"] = a.kind;
    if (!a.subtitle.empty())
        j["subtitle"] = a.subtitle;
    if (a.point)
        j["point"] = json::array({a.point->x(), a.point->y(), a.point->z()});
    if (!a.object.empty())
        j["object"] = a.object;
    if (!a.to.is_null())
        j["to"] = a.to;
    if (a.width > 0.0)
        j["width"] = a.width;
    if (a.height > 0.0)
        j["height"] = a.height;
    if (!a.value.is_null())
        j["value"] = a.value;
    if (!a.unit.empty())
        j["unit"] = a.unit;
    if (a.digits != 3)
        j["digits"] = a.digits;
    if (!a.legend.empty()) {
        json entries = json::array();
        for (const auto& [colour, label] : a.legend)
            entries.push_back(json::array({colour, label}));
        j["legend"] = entries;
    }
    if (!a.color.empty())
        j["color"] = a.color;
    for (const auto& [key, v] : {std::pair<const char*, double>{"at", a.at}, {"seconds", a.seconds}, {"fadeIn", a.fadeIn}, {"fadeOut", a.fadeOut}})
        if (v > 0.0)
            j[key] = v;
    if (!a.set.empty())
        j["set"] = a.set;
    if (!a.with.empty())
        j["with"] = a.with;
    return j;
}

Result<StepAnnotation> annotationFromJson(const json& j)
{
    using R = Result<StepAnnotation>;
    if (!j.is_object())
        return R::failure("an annotation is an object");
    static const std::set<std::string> keys = {"x", "y", "text", "anchor", "kind", "point", "object", "to", "width", "height", "value",
                                               "unit", "digits", "legend", "color", "at", "seconds", "fadeIn", "fadeOut", "set", "with", "subtitle"};
    for (const auto& [key, value] : j.items())
        if (!keys.count(key))
            return R::failure("unknown annotation field '" + key + "'");
    try {
        StepAnnotation a;
        a.x = j.value("x", 0.5);
        a.y = j.value("y", 0.5);
        a.text = j.value("text", std::string());
        a.subtitle = j.value("subtitle", std::string());
        a.anchor = j.value("anchor", std::string("window"));
        a.kind = j.value("kind", std::string("callout"));
        if (j.contains("point")) {
            if (!isPointJson(j["point"], 3))
                return R::failure("an annotation's point is [x, y, z] (m)");
            a.point = Vec3(j["point"][0].get<double>(), j["point"][1].get<double>(), j["point"][2].get<double>());
        }
        a.object = j.value("object", std::string());
        if (j.contains("to"))
            a.to = j["to"];
        a.width = j.value("width", 0.0);
        a.height = j.value("height", 0.0);
        if (j.contains("value"))
            a.value = j["value"];
        a.unit = j.value("unit", std::string());
        a.digits = j.value("digits", 3);
        const json legend = j.value("legend", json::array());
        for (const json& e : legend) {
            if (!(e.is_array() && e.size() == 2 && e[0].is_string() && e[1].is_string()))
                return R::failure("a legend entry is [colour, label]");
            a.legend.emplace_back(e[0].get<std::string>(), e[1].get<std::string>());
        }
        a.color = j.value("color", std::string());
        a.at = j.value("at", 0.0);
        a.seconds = j.value("seconds", 0.0);
        a.fadeIn = j.value("fadeIn", 0.0);
        a.fadeOut = j.value("fadeOut", 0.0);
        a.set = j.value("set", std::string());
        if (j.contains("with"))
            a.with = j["with"];
        if (const std::string problem = annotationProblem(a); !problem.empty())
            return R::failure(problem);
        return a;
    } catch (const std::exception& e) {
        return R::failure(std::string("annotation: ") + e.what());
    }
}

namespace {

std::string paceProblem(const StepPace& p)
{
    const auto& modes = paceModes();
    if (!p.mode.empty() && std::find(modes.begin(), modes.end(), p.mode) == modes.end())
        return "unknown pace '" + p.mode + "' (auto, fixed, presenter, condition, calculation)";
    if (p.mode == "fixed" && !(p.seconds > 0.0 && p.seconds <= 3600.0))
        return "a fixed pace shows the step for 0 to 3600 seconds (seconds)";
    if (p.mode != "fixed" && p.seconds != 0.0)
        return "only a fixed pace has seconds";
    if (p.mode == "condition") {
        if (!p.until.is_object() || p.until.empty())
            return "a pace that waits for a condition names it (until: checks of expect)";
        for (const auto& [key, value] : p.until.items())
            if (!expectKeys().count(key))
                return "unknown condition '" + key + "' (" + std::string("object, minModes, minCandidates, acousticResults, consoleContains, patternContains, undoAvailable, revisions") + ")";
    } else if (!p.until.empty()) {
        return "only a pace that waits for a condition has until";
    }
    return {};
}

std::string transitionProblem(const StepTransition& t)
{
    if (t.kind.empty())
        return {};
    if (t.kind != "dissolve" && t.kind != "fade")
        return "a scene transition is a dissolve or a fade";
    if (!(t.seconds > 0.0 && t.seconds <= 30.0))
        return "a scene transition takes 0 to 30 seconds";
    if (!easingFromName(t.easing))
        return "a scene transition's easing is linear, ease-in, ease-out, ease-in-out or smooth";
    if (!isColour(t.color))
        return "a fade's colour is #rrggbb";
    return {};
}

}  // namespace

Status validateCameraParams(const json& p)
{
    if (!p.is_object())
        return Status::failure("a camera description is an object");
    if (isCameraShot(p))
        return validateCameraShot(p);
    static const std::set<std::string> keys = {"preset", "yaw", "pitch", "distance", "zoom", "target", "grid", "axes"};
    static const std::set<std::string> presets = {"front", "top", "right", "iso", "reset", "frame-all", "frame-selection"};
    for (const auto& [key, value] : p.items()) {
        if (!keys.count(key))
            return Status::failure("unknown camera parameter '" + key + "'");
        if (key == "preset" && (!value.is_string() || !presets.count(value.get<std::string>())))
            return Status::failure("unknown camera preset '" + (value.is_string() ? value.get<std::string>() : value.dump()) + "'");
        if ((key == "yaw" || key == "pitch" || key == "distance" || key == "zoom") && !value.is_number())
            return Status::failure("the camera's " + key + " is a number");
        if ((key == "distance" || key == "zoom") && !(value.get<double>() > 0.0))
            return Status::failure("the camera's " + key + " is positive");
        if (key == "target" && !(value.is_array() && value.size() == 3 &&
                                 std::all_of(value.begin(), value.end(), [](const json& v) { return v.is_number(); })))
            return Status::failure("the camera's target is [x, y, z]");
        if ((key == "grid" || key == "axes") && !value.is_boolean())
            return Status::failure("the camera's " + key + " is true or false");
    }
    return Status::success();
}

Status validateVisualizationParams(const json& p)
{
    if (!p.is_object())
        return Status::failure("visualization parameters are an object");
    for (const auto& [key, value] : p.items())
        if (key != "domain" && key != "quantity" && key != "animate")
            return Status::failure("unknown visualization parameter '" + key + "'");
    const std::string domain = p.value("domain", std::string("acoustics"));
    const auto& all = visualizationQuantities();
    const auto it = std::find_if(all.begin(), all.end(), [&](const auto& d) { return d.first == domain; });
    if (it == all.end())
        return Status::failure("unknown visualization domain '" + domain + "'");
    if (p.contains("quantity")) {
        const std::string q = p["quantity"].is_string() ? p["quantity"].get<std::string>() : std::string();
        if (std::find(it->second.begin(), it->second.end(), q) == it->second.end())
            return Status::failure("unknown " + domain + " quantity '" + q + "'");
    }
    if (p.contains("animate") && !p["animate"].is_boolean())
        return Status::failure("animate is true or false");
    if (p.contains("animate") && domain == "em")
        return Status::failure("the electromagnetic view is not animated by a visualization step");
    return Status::success();
}

namespace {
bool plainRunFile(const std::string& file)
{
    return !file.empty() && file.find("..") == std::string::npos && file.front() != '/' && file.find('/') == std::string::npos;
}
}  // namespace

Status VerificationCriterion::validate(bool needsId) const
{
    const std::string who = id.empty() ? std::string("a verification criterion") : "the verification criterion '" + id + "'";
    if (needsId && id.empty())
        return Status::failure("a verification criterion needs an id");
    if (step.empty() == file.empty())
        return Status::failure(who + " reads the result of one step or one file of the run (step or file)");
    if (!file.empty() && !plainRunFile(file))
        return Status::failure(who + ": its file is a plain name inside the run folder");
    if (pointer.empty() || pointer.front() != '/')
        return Status::failure(who + ": its pointer is a JSON pointer such as /modes/0/frequency");
    try {
        (void)json::json_pointer(pointer);
    } catch (const std::exception&) {
        return Status::failure(who + ": '" + pointer + "' is not a JSON pointer");
    }
    if (!min && !max)
        return Status::failure(who + " checks a range: give min, max or both");
    if (min && max && !(*min <= *max))
        return Status::failure(who + ": min is not above max");
    return Status::success();
}

json toJson(const VerificationCriterion& c)
{
    json j = json::object();
    if (!c.id.empty())
        j["id"] = c.id;
    if (!c.description.empty())
        j["description"] = c.description;
    if (!c.step.empty())
        j["step"] = c.step;
    if (!c.file.empty())
        j["file"] = c.file;
    j["pointer"] = c.pointer;
    if (!c.unit.empty())
        j["unit"] = c.unit;
    if (c.min)
        j["min"] = *c.min;
    if (c.max)
        j["max"] = *c.max;
    return j;
}

Result<VerificationCriterion> criterionFromJson(const json& j)
{
    using R = Result<VerificationCriterion>;
    if (!j.is_object())
        return R::failure("a verification criterion is an object");
    VerificationCriterion c;
    c.id = j.value("id", std::string());
    c.description = j.value("description", std::string());
    c.step = j.value("step", std::string());
    c.file = j.value("file", std::string());
    c.pointer = j.value("pointer", std::string());
    c.unit = j.value("unit", std::string());
    for (const char* key : {"min", "max"})
        if (j.contains(key) && !j[key].is_number())
            return R::failure(std::string("a verification criterion's ") + key + " is a number");
    if (j.contains("min"))
        c.min = j["min"].get<double>();
    if (j.contains("max"))
        c.max = j["max"].get<double>();
    return c;
}

VerificationResult evaluateCriterion(const VerificationCriterion& c, const json& source)
{
    VerificationResult r;
    r.id = c.id;
    const std::string where = c.step.empty() ? c.file : "the result of step '" + c.step + "'";
    try {
        const json::json_pointer ptr(c.pointer);
        if (!source.contains(ptr)) {
            r.message = where + " has no value at " + c.pointer;
            return r;
        }
        const json& v = source.at(ptr);
        if (!v.is_number()) {
            r.message = where + " holds no number at " + c.pointer + " (" + std::string(v.type_name()) + ")";
            return r;
        }
        const double x = v.get<double>();
        r.value = x;
        const auto number = [](double d) {
            std::ostringstream os;
            os << std::setprecision(6) << d;
            return os.str();
        };
        const std::string unit = c.unit.empty() ? std::string() : " " + c.unit;
        const std::string range = std::string("[") + (c.min ? number(*c.min) : "-inf") + ", " + (c.max ? number(*c.max) : "+inf") + "]" + unit;
        if ((c.min && x < *c.min) || (c.max && x > *c.max) || !std::isfinite(x)) {
            r.message = number(x) + unit + " at " + c.pointer + " of " + where + " is outside " + range;
            return r;
        }
        r.passed = true;
        r.message = number(x) + unit + " within " + range;
    } catch (const std::exception& e) {
        r.message = std::string("cannot read ") + c.pointer + ": " + e.what();
    }
    return r;
}

json toJson(const VerificationResult& r)
{
    json j = {{"id", r.id}, {"passed", r.passed}, {"message", r.message}};
    if (r.value)
        j["value"] = *r.value;
    return j;
}

std::string narrationText(const DemoStep& step)
{
    if (!step.narration.text.empty())
        return step.narration.text;
    if (step.action == "pause") {
        const auto text = step.params.find("text");
        return text != step.params.end() && text->is_string() ? text->get<std::string>() : step.description;
    }
    return {};
}

std::string narrationProvenance(const DemoStep& step)
{
    return step.caption.empty() || step.provenance.empty() ? std::string("explanatory") : step.provenance;
}

std::string narrationProblem(const DemoStep& step)
{
    const std::string text = narrationText(step);
    if (text.empty() || narrationProvenance(step) != "explanatory")
        return {};
    if (std::any_of(text.begin(), text.end(), [](unsigned char c) { return c >= '0' && c <= '9'; }))
        return "explanatory narration holds no number: give the step a caption that states where the number comes from "
               "(computed, idealized, synthetic or measured), or say it in words";
    return {};
}

std::string notesText(const DemoStep& step)
{
    std::string text = step.notes;
    const auto add = [&text](const std::string& line) { text += (text.empty() ? "" : "\n") + line; };
    const StepNotes& n = step.notesParts;
    for (const std::string& w : n.warnings)
        add("Warning: " + w);
    for (const std::string& p : n.talkingPoints)
        add("- " + p);
    if (!n.explanation.empty())
        add("Explanation: " + n.explanation);
    for (const std::string& r : n.keyResults)
        add("Key result: " + r);
    if (n.narrationSeconds > 0.0) {
        char seconds[48];
        std::snprintf(seconds, sizeof seconds, "Suggested narration: about %.0f s", n.narrationSeconds);
        add(seconds);
    }
    return text;
}

namespace {
// The level and place of a clip: a volume factor up to 4 and times up to a minute, never negative.
std::string soundProblem(double volume, double fadeIn, double fadeOut, double first, double second)
{
    if (!(volume >= 0.0 && volume <= 4.0))
        return "a volume is a factor between 0 and 4";
    for (double t : {fadeIn, fadeOut, first, second})
        if (!(t >= 0.0 && t <= 60.0))
            return "delays, pauses, offsets and fades are between 0 and 60 seconds";
    return {};
}
bool wavInsideResources(const std::string& file)
{
    return !file.empty() && file.front() != '/' && file.find("..") == std::string::npos && file.size() >= 5 && file.substr(file.size() - 4) == ".wav";
}

template <class T>
std::vector<T> listOf(const json& j, const char* key)
{
    return j.contains(key) && j[key].is_array() ? j[key].get<std::vector<T>>() : std::vector<T>{};
}
}  // namespace

Status DemoSequence::validate() const
{
    if (id.empty())
        return Status::failure("a demonstration sequence needs an id");
    if (steps.empty())
        return Status::failure("the sequence '" + id + "' has no steps");
    std::set<std::string> ids;
    const auto& known = stepActions();
    for (const DemoStep& s : steps) {
        if (s.id.empty())
            return Status::failure(id + ": a step has no id");
        if (!ids.insert(s.id).second)
            return Status::failure(id + ": the step id '" + s.id + "' is used twice");
        if (std::find(known.begin(), known.end(), s.action) == known.end())
            return Status::failure(id + "/" + s.id + ": unknown action '" + s.action + "'");
        if (!(s.timeoutSeconds > 0.0))
            return Status::failure(id + "/" + s.id + ": the timeout must be positive");
        const auto need = [&](const char* key) -> Status {
            if (!s.params.contains(key))
                return Status::failure(id + "/" + s.id + ": the action '" + s.action + "' needs the parameter '" + key + "'");
            return Status::success();
        };
        if (s.action == "open-project")
            if (Status st = need("path"); !st)
                return st;
        if (s.action == "export") {
            for (const char* key : {"method", "file"})
                if (Status st = need(key); !st)
                    return st;
            const std::string file = s.params.value("file", std::string());
            if (file.empty() || file.find("..") != std::string::npos || file.front() == '/' || file.find('/') != std::string::npos)
                return Status::failure(id + "/" + s.id + ": an export's file is a plain name inside the run folder");
        }
        if (!s.caption.empty()) {
            const auto& provenances = captionProvenances();
            if (std::find(provenances.begin(), provenances.end(), s.provenance) == provenances.end())
                return Status::failure(id + "/" + s.id + ": a caption states its provenance (computed, idealized, synthetic, measured or explanatory)");
        }
        if (!s.narration.text.empty()) {
            // Checked for a written narration; a pause text of an older sequence is left as it was.
            if (const std::string problem = narrationProblem(s); !problem.empty())
                return Status::failure(id + "/" + s.id + ": " + problem);
        }
        if (!s.narration.audio.empty()) {
            const std::string& file = s.narration.audio;
            if (s.narration.text.empty())
                return Status::failure(id + "/" + s.id + ": a narration recording needs the narration's text (it is what is shown)");
            if (!wavInsideResources(file))
                return Status::failure(id + "/" + s.id + ": a narration recording is a .wav file inside the resources (a relative path)");
        }
        {
            const StepNarration& n = s.narration;
            const bool placed = n.delay != 0.0 || n.pauseAfter != 0.0 || n.volume != 1.0 || n.fadeIn != 0.0 || n.fadeOut != 0.0;
            if (placed && narrationText(s).empty())
                return Status::failure(id + "/" + s.id + ": a delay, pause, volume or fade needs a narration");
            if (const std::string problem = soundProblem(n.volume, n.fadeIn, n.fadeOut, n.delay, n.pauseAfter); !problem.empty())
                return Status::failure(id + "/" + s.id + ": narration - " + problem);
        }
        for (const StepSound& sound : s.sounds) {
            if (!sound.output.empty()) {
                // A computed sound: written by the run itself into its folder, so only its name is checked here.
                if (!sound.file.empty())
                    return Status::failure(id + "/" + s.id + ": a sound is either supplied (file) or computed (output), not both");
                if (!wavInsideResources(sound.output))
                    return Status::failure(id + "/" + s.id + ": a computed sound is a .wav file in the run folder (a relative path)");
                if (sound.label.empty())
                    return Status::failure(id + "/" + s.id + ": a computed sound says what it is and what computed it (label)");
            } else if (!wavInsideResources(sound.file)) {
                return Status::failure(id + "/" + s.id + ": a sound is a .wav file inside the resources (a relative path)");
            }
            // A sound is supplied material: the manifest must be able to say what it is.
            if (sound.label.empty())
                return Status::failure(id + "/" + s.id + ": a sound says what it is (label): it is supplied material, not application output");
            if (const std::string problem = soundProblem(sound.volume, sound.fadeIn, sound.fadeOut, sound.offset, 0.0); !problem.empty())
                return Status::failure(id + "/" + s.id + ": sound - " + problem);
        }
        for (const StepAnnotation& a : s.annotations) {
            if (const std::string problem = annotationProblem(a); !problem.empty())
                return Status::failure(id + "/" + s.id + ": " + problem);
            // A number shown is one this run computed before the step: an earlier step's result.
            if (!a.value.is_null()) {
                const std::string source = a.value["step"].get<std::string>();
                const auto self = std::find_if(steps.begin(), steps.end(), [&](const DemoStep& d) { return &d == &s; });
                if (std::find_if(steps.begin(), self, [&](const DemoStep& d) { return d.id == source; }) == self)
                    return Status::failure(id + "/" + s.id + ": a value reads the result of an earlier step ('" + source + "' is not one)");
            }
        }
        if (const std::string problem = paceProblem(s.pace); !problem.empty())
            return Status::failure(id + "/" + s.id + ": " + problem);
        if (const std::string problem = transitionProblem(s.transition); !problem.empty())
            return Status::failure(id + "/" + s.id + ": " + problem);
        if (s.notesParts.narrationSeconds < 0.0 || s.notesParts.narrationSeconds > 600.0)
            return Status::failure(id + "/" + s.id + ": a suggested narration duration is between 0 and 600 seconds");
        if (s.action == "workspace")
            if (Status st = need("panel"); !st)
                return st;
        if (s.action == "select")
            if (Status st = need("object"); !st)
                return st;
        if (s.action == "run")
            if (Status st = need("what"); !st)
                return st;
        if (s.action == "help")
            if (Status st = need("topic"); !st)
                return st;
        if (s.action == "capture")
            if (Status st = need("name"); !st)
                return st;
        if (s.action == "python")
            if (Status st = need("code"); !st)
                return st;
        if (s.action == "experiment-data")
            if (Status st = need("op"); !st)
                return st;
        if (s.action == "workflow" || s.action == "project-action")
            if (Status st = need("id"); !st)
                return st;
        if (s.action == "capture") {
            const std::string file = s.params["name"].get<std::string>();
            if (file.find('/') != std::string::npos || file.size() < 5 || file.substr(file.size() - 4) != ".png")
                return Status::failure(id + "/" + s.id + ": a screenshot name is a file name ending in .png");
        }
        // The parameters the engine reads, checked before a run (RES-DEMO-022, RES-DEMO-023).
        if (s.action == "camera")
            if (Status st = validateCameraParams(s.params); !st)
                return Status::failure(id + "/" + s.id + ": " + st.message());
        if (s.action == "visualization")
            if (Status st = validateVisualizationParams(s.params); !st)
                return Status::failure(id + "/" + s.id + ": " + st.message());
        // The visualization choreography's operations (RES-DEMO-026); the workspace's own are checked when they run.
        if (s.action == "layers" && s.params.is_object() && isChoreography(s.params.value("op", std::string())))
            if (Status st = validateChoreography(s.params); !st)
                return Status::failure(id + "/" + s.id + ": " + st.message());
        // Scientific animation (RES-DEMO-027): the kind and its clock, checked before a run; the data decide the rest when it plays.
        if (s.action == "playback")
            if (Status st = validatePlayback(s.params); !st)
                return Status::failure(id + "/" + s.id + ": " + st.message());
        if (s.action == "marker") {
            const auto markerName = s.params.find("name");
            if (markerName == s.params.end() || !markerName->is_string() || markerName->get<std::string>().empty())
                return Status::failure(id + "/" + s.id + ": a marker needs a name");
        }
        if (s.action == "wait") {
            if (s.params.value("until", std::string()) != "idle")
                return Status::failure(id + "/" + s.id + ": a wait waits until 'idle' (every running calculation has finished)");
        }
        if (s.action == "use") {
            const auto component = s.params.find("component");
            if (component == s.params.end() || !component->is_string() || component->get<std::string>().empty())
                return Status::failure(id + "/" + s.id + ": a use names its component");
            for (const auto& [key, value] : s.params.items())
                if (key != "component" && key != "with")
                    return Status::failure(id + "/" + s.id + ": a use has a component and its parameters (with), not '" + key + "'");
            if (s.params.contains("with") && !s.params["with"].is_object())
                return Status::failure(id + "/" + s.id + ": a use's parameters (with) are an object");
        }
        if (s.action == "verify") {
            auto c = criterionFromJson(s.params);
            if (!c)
                return Status::failure(id + "/" + s.id + ": " + c.message());
            if (Status st = c.value().validate(false); !st)
                return Status::failure(id + "/" + s.id + ": " + st.message());
            if (!c.value().step.empty()) {
                // A step's result is read once it is recorded: the step comes earlier in the sequence.
                const std::string& target = c.value().step;
                const auto self = std::find_if(steps.begin(), steps.end(), [&](const DemoStep& d) { return &d == &s; });
                if (std::find_if(steps.begin(), self, [&](const DemoStep& d) { return d.id == target; }) == self)
                    return Status::failure(id + "/" + s.id + ": a verification reads the result of an earlier step ('" + target + "' is not one)");
            }
        }
    }
    return Status::success();
}

const std::vector<std::string>& datasetOrigins()
{
    static const std::vector<std::string> origins = {"measured", "synthetic", "computed", "supplied", "unstated"};
    return origins;
}

json toJson(const DatasetReference& d)
{
    json j = json::object();
    if (!d.file.empty())
        j["file"] = d.file;
    if (!d.description.empty())
        j["description"] = d.description;
    j["origin"] = d.origin;
    if (!d.source.empty())
        j["source"] = d.source;
    if (!d.licence.empty())
        j["licence"] = d.licence;
    if (!d.redistributable)
        j["redistributable"] = false;
    return j;
}

Status DemoProfile::validate() const
{
    if (id.empty() || name.empty())
        return Status::failure("a demonstration profile needs an id and a name");
    if (status != "available" && status != "partial" && status != "planned")
        return Status::failure(id + ": the status must be available, partial or planned");
    if (status != "planned" && sequence.empty())
        return Status::failure(id + ": an available demonstration needs a sequence");
    if (status == "partial" && remaining.empty())
        return Status::failure(id + ": a partial demonstration says what remains");
    if (story.problem.empty() || story.calculate.empty() || story.assumptions.empty())
        return Status::failure(id + ": the story must say the problem, what Resonant calculates and the assumptions");
    // The demonstration's revision and its datasets (RES-DEMO-030).
    if (profileVersion.empty())
        return Status::failure(id + ": the profile needs its own version (profileVersion)");
    for (const DatasetReference& d : datasets) {
        if (d.file.empty() && d.description.empty())
            return Status::failure(id + ": a dataset needs its file or a description");
        const auto& origins = datasetOrigins();
        if (std::find(origins.begin(), origins.end(), d.origin) == origins.end())
            return Status::failure(id + ": the dataset '" + (d.file.empty() ? d.description : d.file) +
                                   "' has an unknown origin '" + d.origin + "' (measured, synthetic, computed, supplied or unstated)");
    }
    // The definition (RES-DEMO-022).
    const auto& known = physicsCapabilities();
    for (const std::string& c : capabilities)
        if (std::find(known.begin(), known.end(), c) == known.end())
            return Status::failure(id + ": unknown physics capability '" + c + "' (see DEMO_PROFILE_FORMAT.md)");
    for (const auto* list : {&learningObjectives, &geometry, &materials})
        for (const std::string& item : *list)
            if (item.empty())
                return Status::failure(id + ": an empty entry in its learning objectives, geometry or materials");
    if (!simulation.is_object())
        return Status::failure(id + ": the simulation configuration is an object");
    if (!(budgetSeconds >= 0.0 && budgetSeconds <= 86400.0))
        return Status::failure(id + ": a time budget is between 0 and 86400 seconds");
    std::set<std::string> criteria;
    for (const VerificationCriterion& c : verification) {
        if (Status st = c.validate(); !st)
            return Status::failure(id + ": " + st.message());
        if (!criteria.insert(c.id).second)
            return Status::failure(id + ": the verification criterion id '" + c.id + "' is used twice");
    }
    if (!camera.empty())
        if (Status st = validateCameraParams(camera); !st)
            return Status::failure(id + ": initial camera - " + st.message());
    if (!visualization.empty()) {
        if (!visualization.is_object())
            return Status::failure(id + ": the initial visualization is an object of domain: quantity");
        for (const auto& [shownDomain, quantity] : visualization.items())
            if (Status st = validateVisualizationParams(json{{"domain", shownDomain}, {"quantity", quantity}}); !st)
                return Status::failure(id + ": initial visualization - " + st.message());
    }
    if (!exportConfig.recordingProfile.empty() && !findRecordingProfile(exportConfig.recordingProfile))
        return Status::failure(id + ": unknown recording profile '" + exportConfig.recordingProfile + "' in its export configuration");
    return Status::success();
}

std::string stepCalculation(const DemoStep& step)
{
    const std::string op = step.params.value("op", std::string());
    if (step.action == "run")
        return step.params.value("what", std::string());
    if (step.action == "workflow" || step.action == "python" || step.action == "experiment-data")
        return step.action;
    if (op == "prepare" && step.action == "animate")
        return "wave-experiment";
    if (op == "prepare" && step.action == "bell")
        return "electric-bell";
    if (op == "prepare" && step.action == "pendulum")
        return "resonant-pendulum";
    if (op == "prepare" && step.action == "fabricator")
        return "matter-fabricator";
    return std::string();
}

bool presentationAction(const std::string& action)
{
    return action == "animate" || action == "bell" || action == "pendulum" || action == "fabricator";
}

Status checkDefinition(const DemoProfile& profile, const DemoSequence& sequence)
{
    const auto need = [&](const std::string& capability, const DemoStep& step) -> Status {
        if (profile.capabilities.empty() ||
            std::find(profile.capabilities.begin(), profile.capabilities.end(), capability) != profile.capabilities.end())
            return Status::success();
        return Status::failure(profile.id + "/" + step.id + ": the step uses '" + capability + "', which the profile's capabilities do not declare");
    };
    std::set<std::string> exported;
    for (const DemoStep& step : sequence.steps) {
        Status st = Status::success();
        if (step.action == "run")
            st = need(step.params.value("what", std::string()), step);
        else if (const std::string calculation = stepCalculation(step); !calculation.empty())
            st = need(calculation, step);
        if (!st)
            return st;
        if (step.action == "export")
            exported.insert(step.params.value("file", std::string()));
    }
    for (const VerificationCriterion& c : profile.verification) {
        if (!c.step.empty() && std::none_of(sequence.steps.begin(), sequence.steps.end(), [&](const DemoStep& d) { return d.id == c.step; }))
            return Status::failure(profile.id + ": the verification criterion '" + c.id + "' reads the step '" + c.step + "', which the sequence does not have");
        if (!c.file.empty() && !exported.count(c.file))
            return Status::failure(profile.id + ": the verification criterion '" + c.id + "' reads '" + c.file + "', which no export step of the sequence writes");
    }
    return Status::success();
}

Result<DemoSequence> sequenceFromJson(const json& input)
{
    using R = Result<DemoSequence>;
    try {
        if (input.value("format", std::string()) != kSequenceFormat)
            return R::failure(std::string("not a demonstration sequence (format must be '") + kSequenceFormat + "')");
        // Its version, through the migrations (RES-DEMO-030): an older one is read as the current.
        json migrated = input;
        if (auto m = migrateDocument(migrated, kSequenceFormat); !m)
            return R::failure(m.message());
        const json& j = migrated;
        DemoSequence s;
        s.id = j.at("id").get<std::string>();
        s.version = j.value("sequenceVersion", std::string("1"));
        s.name = j.value("name", s.id);
        for (const json& step : j.at("steps")) {
            DemoStep d;
            d.id = step.at("id").get<std::string>();
            d.action = step.at("action").get<std::string>();
            d.description = step.value("description", std::string());
            d.params = step.value("params", json::object());
            d.expect = step.value("expect", json::object());
            d.timeoutSeconds = step.value("timeoutSeconds", 60.0);
            const std::string f = step.value("onFailure", std::string("stop"));
            if (f != "stop" && f != "continue")
                return R::failure(s.id + "/" + d.id + ": onFailure must be stop or continue");
            d.onFailure = f == "continue" ? FailureBehaviour::Continue : FailureBehaviour::Stop;
            if (step.contains("notes") && step["notes"].is_object()) {
                // Notes in parts; "text" keeps the free text beside them.
                const json& n = step["notes"];
                d.notes = n.value("text", std::string());
                d.notesParts.talkingPoints = listOf<std::string>(n, "talkingPoints");
                d.notesParts.keyResults = listOf<std::string>(n, "keyResults");
                d.notesParts.warnings = listOf<std::string>(n, "warnings");
                d.notesParts.explanation = n.value("explanation", std::string());
                d.notesParts.narrationSeconds = n.value("narrationSeconds", 0.0);
            } else
                d.notes = step.value("notes", std::string());
            const json annotations = step.value("annotations", json::array());
            for (const json& a : annotations) {
                auto annotation = annotationFromJson(a);
                if (!annotation)
                    return R::failure(s.id + "/" + d.id + ": " + annotation.message());
                d.annotations.push_back(annotation.take());
            }
            if (step.contains("pace")) {
                const json& pace = step["pace"];
                if (pace.is_string())
                    d.pace.mode = pace.get<std::string>();
                else if (pace.is_object()) {
                    for (const auto& [key, value] : pace.items())
                        if (key != "mode" && key != "seconds" && key != "until")
                            return R::failure(s.id + "/" + d.id + ": unknown pace field '" + key + "'");
                    d.pace.mode = pace.value("mode", std::string());
                    d.pace.seconds = pace.value("seconds", 0.0);
                    d.pace.until = pace.value("until", json::object());
                } else
                    return R::failure(s.id + "/" + d.id + ": a pace is a mode or {mode, seconds, until}");
            }
            if (step.contains("transition")) {
                const json& t = step["transition"];
                if (!t.is_object())
                    return R::failure(s.id + "/" + d.id + ": a scene transition is {kind, seconds, easing, color}");
                for (const auto& [key, value] : t.items())
                    if (key != "kind" && key != "seconds" && key != "easing" && key != "color")
                        return R::failure(s.id + "/" + d.id + ": unknown scene transition field '" + key + "'");
                d.transition.kind = t.value("kind", std::string());
                d.transition.seconds = t.value("seconds", 0.0);
                d.transition.easing = t.value("easing", std::string("smooth"));
                d.transition.color = t.value("color", std::string("#000000"));
            }
            for (const json& sound : step.value("sounds", json::array()))
                d.sounds.push_back({sound.value("file", std::string()), sound.value("label", std::string()), sound.value("offset", 0.0),
                                    sound.value("volume", 1.0), sound.value("fadeIn", 0.0), sound.value("fadeOut", 0.0),
                                    sound.value("output", std::string())});
            d.screenshot = step.value("screenshot", std::string());
            if (step.contains("caption")) {
                const json& c = step["caption"];
                d.caption = c.is_string() ? c.get<std::string>() : c.value("text", std::string());
                d.provenance = c.is_object() ? c.value("provenance", std::string()) : std::string();
            }
            if (step.contains("narration")) {
                const json& n = step["narration"];
                if (n.is_string())
                    d.narration.text = n.get<std::string>();
                else if (n.is_object()) {
                    d.narration.text = n.value("text", std::string());
                    d.narration.audio = n.value("audio", std::string());
                    d.narration.delay = n.value("delay", 0.0);
                    d.narration.pauseAfter = n.value("pauseAfter", 0.0);
                    d.narration.volume = n.value("volume", 1.0);
                    d.narration.fadeIn = n.value("fadeIn", 0.0);
                    d.narration.fadeOut = n.value("fadeOut", 0.0);
                } else
                    return R::failure(s.id + "/" + d.id + ": a narration is a text or {text, audio}");
                if (d.narration.text.empty() && d.action != "pause")
                    return R::failure(s.id + "/" + d.id + ": a narration needs its text");
            }
            s.steps.push_back(std::move(d));
        }
        if (j.contains("bookmarks")) {
            auto bookmarks = bookmarkLibraryFromJson({{"format", kCameraBookmarksFormat}, {"version", 1}, {"bookmarks", j["bookmarks"]}});
            if (!bookmarks)
                return R::failure(s.id + ": " + bookmarks.message());
            s.bookmarks = bookmarks.take();
            for (CameraBookmark& b : s.bookmarks)
                b.origin = "sequence";
        }
        if (Status st = s.validate(); !st)
            return R::failure(st.message());
        return s;
    } catch (const std::exception& e) {
        return R::failure(std::string("demonstration sequence: ") + e.what());
    }
}

json toJson(const DemoSequence& s)
{
    json steps = json::array();
    for (const DemoStep& d : s.steps) {
        json step = {{"id", d.id}, {"action", d.action}, {"description", d.description}, {"params", d.params},
                     {"timeoutSeconds", d.timeoutSeconds}, {"onFailure", d.onFailure == FailureBehaviour::Continue ? "continue" : "stop"}};
        if (!d.expect.empty())
            step["expect"] = d.expect;
        if (!d.notesParts.empty()) {
            json notes = json::object();
            if (!d.notes.empty())
                notes["text"] = d.notes;
            if (!d.notesParts.talkingPoints.empty())
                notes["talkingPoints"] = d.notesParts.talkingPoints;
            if (!d.notesParts.explanation.empty())
                notes["explanation"] = d.notesParts.explanation;
            if (!d.notesParts.keyResults.empty())
                notes["keyResults"] = d.notesParts.keyResults;
            if (!d.notesParts.warnings.empty())
                notes["warnings"] = d.notesParts.warnings;
            if (d.notesParts.narrationSeconds > 0.0)
                notes["narrationSeconds"] = d.notesParts.narrationSeconds;
            step["notes"] = notes;
        } else if (!d.notes.empty())
            step["notes"] = d.notes;
        if (!d.annotations.empty()) {
            json annotations = json::array();
            for (const StepAnnotation& a : d.annotations)
                annotations.push_back(toJson(a));
            step["annotations"] = annotations;
        }
        if (!d.pace.empty()) {
            json pace = {{"mode", d.pace.mode}};
            if (d.pace.seconds > 0.0)
                pace["seconds"] = d.pace.seconds;
            if (!d.pace.until.empty())
                pace["until"] = d.pace.until;
            step["pace"] = pace;
        }
        if (!d.transition.empty())
            step["transition"] = {{"kind", d.transition.kind}, {"seconds", d.transition.seconds}, {"easing", d.transition.easing}, {"color", d.transition.color}};
        if (!d.sounds.empty()) {
            json sounds = json::array();
            for (const StepSound& sound : d.sounds) {
                json item = sound.output.empty() ? json{{"file", sound.file}, {"label", sound.label}} : json{{"output", sound.output}, {"label", sound.label}};
                if (sound.offset != 0.0)
                    item["offset"] = sound.offset;
                if (sound.volume != 1.0)
                    item["volume"] = sound.volume;
                if (sound.fadeIn != 0.0)
                    item["fadeIn"] = sound.fadeIn;
                if (sound.fadeOut != 0.0)
                    item["fadeOut"] = sound.fadeOut;
                sounds.push_back(item);
            }
            step["sounds"] = sounds;
        }
        if (!d.screenshot.empty())
            step["screenshot"] = d.screenshot;
        if (!d.caption.empty())
            step["caption"] = {{"text", d.caption}, {"provenance", d.provenance}};
        {
            const StepNarration& n = d.narration;
            const bool placed = n.delay != 0.0 || n.pauseAfter != 0.0 || n.volume != 1.0 || n.fadeIn != 0.0 || n.fadeOut != 0.0;
            if (n.text.empty() && !placed)
                ;  // the step says nothing of its own
            else if (n.audio.empty() && !placed)
                step["narration"] = n.text;
            else {
                json narration = json::object();
                if (!n.text.empty())
                    narration["text"] = n.text;
                if (!n.audio.empty())
                    narration["audio"] = n.audio;
                if (n.delay != 0.0)
                    narration["delay"] = n.delay;
                if (n.pauseAfter != 0.0)
                    narration["pauseAfter"] = n.pauseAfter;
                if (n.volume != 1.0)
                    narration["volume"] = n.volume;
                if (n.fadeIn != 0.0)
                    narration["fadeIn"] = n.fadeIn;
                if (n.fadeOut != 0.0)
                    narration["fadeOut"] = n.fadeOut;
                step["narration"] = narration;
            }
        }
        steps.push_back(step);
    }
    json out = {{"format", kSequenceFormat}, {"version", kFormatVersion}, {"id", s.id}, {"sequenceVersion", s.version}, {"name", s.name}, {"steps", steps}};
    if (!s.bookmarks.empty())
        out["bookmarks"] = bookmarkLibraryToJson(s.bookmarks)["bookmarks"];
    return out;
}

Result<DemoProfile> profileFromJson(const json& input)
{
    using R = Result<DemoProfile>;
    try {
        if (input.value("format", std::string()) != kProfileFormat)
            return R::failure(std::string("not a demonstration profile (format must be '") + kProfileFormat + "')");
        // Its version, through the migrations (RES-DEMO-030): a version 1 profile is read as a version 2 one,
        // and what that changed is kept with it.
        json migrated = input;
        auto migration = migrateDocument(migrated, kProfileFormat);
        if (!migration)
            return R::failure(migration.message());
        const json& j = migrated;
        DemoProfile p;
        p.migration = migration.take();
        p.id = j.at("id").get<std::string>();
        p.profileVersion = j.value("profileVersion", std::string());
        p.name = j.at("name").get<std::string>();
        p.description = j.value("description", std::string());
        p.audience = j.value("audience", std::string());
        p.domain = j.value("domain", std::string());
        p.status = j.value("status", std::string("available"));
        p.project = j.value("project", std::string());
        p.workspace = j.value("workspace", std::string());
        p.requires_ = listOf<std::string>(j, "requires");
        for (const json& d : j.value("datasets", json::array())) {
            if (!d.is_object())
                return R::failure(p.id + ": a dataset is {file or description, origin, source, licence, redistributable}");
            for (const auto& [key, value] : d.items())
                if (key != "file" && key != "description" && key != "origin" && key != "source" && key != "licence" && key != "redistributable")
                    return R::failure(p.id + ": unknown dataset field '" + key + "'");
            p.datasets.push_back({d.value("file", std::string()), d.value("description", std::string()), d.value("origin", std::string("unstated")),
                                  d.value("source", std::string()), d.value("licence", std::string()), d.value("redistributable", true)});
        }
        p.sequence = j.value("sequence", std::string());
        p.expected = listOf<std::string>(j, "expected");
        p.camera = j.value("camera", json::object());
        p.visualization = j.value("visualization", json::object());
        p.screenshots = listOf<std::string>(j, "screenshots");
        p.notes = j.value("notes", std::string());
        p.durationMinutes = j.value("durationMinutes", 0.0);
        p.completion = listOf<std::string>(j, "completion");
        p.limitations = listOf<std::string>(j, "limitations");
        p.remaining = listOf<std::string>(j, "remaining");
        const json story = j.value("story", json::object());
        p.story = {story.value("problem", std::string()),   story.value("configure", std::string()), story.value("calculate", std::string()),
                   story.value("meaning", std::string()),   story.value("inspect", std::string()),   story.value("value", std::string()),
                   story.value("assumptions", std::string())};
        p.objective = j.value("objective", std::string());
        p.learningObjectives = listOf<std::string>(j, "learningObjectives");
        p.capabilities = listOf<std::string>(j, "capabilities");
        p.simulation = j.value("simulation", json::object());
        p.geometry = listOf<std::string>(j, "geometry");
        p.materials = listOf<std::string>(j, "materials");
        if (j.contains("timing")) {
            const json& t = j["timing"];
            if (!t.is_object() || (t.contains("budgetSeconds") && !t["budgetSeconds"].is_number()))
                return R::failure(p.id + ": timing is {budgetSeconds}");
            p.budgetSeconds = t.value("budgetSeconds", 0.0);
        }
        for (const json& c : j.value("verification", json::array())) {
            auto criterion = criterionFromJson(c);
            if (!criterion)
                return R::failure(p.id + ": " + criterion.message());
            p.verification.push_back(criterion.take());
        }
        if (j.contains("export")) {
            const json& e = j["export"];
            if (!e.is_object())
                return R::failure(p.id + ": export is {recordingProfile, package}");
            p.exportConfig.recordingProfile = e.value("recordingProfile", std::string());
            p.exportConfig.package = e.value("package", false);
        }
        if (Status st = p.validate(); !st)
            return R::failure(st.message());
        return p;
    } catch (const std::exception& e) {
        return R::failure(std::string("demonstration profile: ") + e.what());
    }
}

json toJson(const DemoProfile& p)
{
    json datasets = json::array();
    for (const DatasetReference& d : p.datasets)
        datasets.push_back(toJson(d));
    json j = {{"format", kProfileFormat},
            {"version", currentSchemaVersion(kProfileFormat)},
            {"profileVersion", p.profileVersion},
            {"id", p.id},
            {"name", p.name},
            {"description", p.description},
            {"audience", p.audience},
            {"domain", p.domain},
            {"status", p.status},
            {"project", p.project},
            {"workspace", p.workspace},
            {"requires", p.requires_},
            {"datasets", datasets},
            {"sequence", p.sequence},
            {"expected", p.expected},
            {"camera", p.camera},
            {"visualization", p.visualization},
            {"screenshots", p.screenshots},
            {"notes", p.notes},
            {"durationMinutes", p.durationMinutes},
            {"completion", p.completion},
            {"limitations", p.limitations},
            {"remaining", p.remaining},
            {"story",
             {{"problem", p.story.problem},
              {"configure", p.story.configure},
              {"calculate", p.story.calculate},
              {"meaning", p.story.meaning},
              {"inspect", p.story.inspect},
              {"value", p.story.value},
              {"assumptions", p.story.assumptions}}}};
    if (!p.objective.empty())
        j["objective"] = p.objective;
    if (!p.learningObjectives.empty())
        j["learningObjectives"] = p.learningObjectives;
    if (!p.capabilities.empty())
        j["capabilities"] = p.capabilities;
    if (!p.simulation.empty())
        j["simulation"] = p.simulation;
    if (!p.geometry.empty())
        j["geometry"] = p.geometry;
    if (!p.materials.empty())
        j["materials"] = p.materials;
    if (p.budgetSeconds > 0.0)
        j["timing"] = {{"budgetSeconds", p.budgetSeconds}};
    if (!p.verification.empty()) {
        json v = json::array();
        for (const VerificationCriterion& c : p.verification)
            v.push_back(toJson(c));
        j["verification"] = v;
    }
    if (!p.exportConfig.empty())
        j["export"] = {{"recordingProfile", p.exportConfig.recordingProfile}, {"package", p.exportConfig.package}};
    return j;
}

Result<DemoSequence> loadSequence(const std::filesystem::path& file)
{
    std::ifstream in(file);
    if (!in)
        return Result<DemoSequence>::failure("cannot read " + file.string());
    try {
        auto s = sequenceFromJson(json::parse(in));
        if (!s)
            return Result<DemoSequence>::failure(file.filename().string() + ": " + s.message());
        return s;
    } catch (const std::exception& e) {
        return Result<DemoSequence>::failure(file.filename().string() + ": " + e.what());
    }
}

const LoadedDemo* DemoLibrary::find(const std::string& id) const
{
    for (const LoadedDemo& d : demos)
        if (d.profile.id == id)
            return &d;
    return nullptr;
}

void loadTours(const std::filesystem::path& root, DemoLibrary& library);  // Tour.cpp

DemoLibrary loadDemoLibrary(const std::filesystem::path& root)
{
    DemoLibrary library;
    std::error_code error;
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(root / "demos" / "profiles", error))
        if (entry.path().extension() == ".json")
            files.push_back(entry.path());
    if (error)
        library.errors.push_back("no demonstration profiles under " + (root / "demos" / "profiles").string());
    std::sort(files.begin(), files.end());
    for (const auto& file : files) {
        try {
            auto p = profileFromJson(json::parse(std::ifstream(file)));
            if (!p) {
                library.errors.push_back(file.filename().string() + ": " + p.message());
                continue;
            }
            LoadedDemo d{p.take(), {}};
            d.root = root;
            if (!d.profile.sequence.empty()) {
                auto s = loadSequence(root / d.profile.sequence);
                if (!s) {
                    library.errors.push_back(d.profile.id + ": " + s.message());
                    continue;
                }
                d.sequence = s.take();
                if (Status st = checkDefinition(d.profile, d.sequence); !st) {
                    library.errors.push_back(st.message());
                    continue;
                }
                // A recording a step names must be there: a missing voice-over is reported, not skipped.
                bool missing = false;
                for (const DemoStep& step : d.sequence.steps) {
                    if (!step.narration.audio.empty() && !std::filesystem::exists(root / step.narration.audio)) {
                        library.errors.push_back(d.profile.id + "/" + step.id + ": the narration recording " + step.narration.audio + " does not exist");
                        missing = true;
                    }
                    for (const StepSound& sound : step.sounds)
                        if (sound.output.empty() && !std::filesystem::exists(root / sound.file)) {
                            library.errors.push_back(d.profile.id + "/" + step.id + ": the sound " + sound.file + " does not exist");
                            missing = true;
                        }
                }
                if (missing)
                    continue;
            }
            library.demos.push_back(std::move(d));
        } catch (const std::exception& e) {
            library.errors.push_back(file.filename().string() + ": " + e.what());
        }
    }
    loadTours(root, library);
    // The camera bookmarks every demonstration can use (RES-DEMO-024), and the bundled sequences' references to them.
    const std::filesystem::path bookmarks = root / "demos" / "cameras" / "bookmarks.json";
    if (std::filesystem::exists(bookmarks)) {
        try {
            auto b = bookmarkLibraryFromJson(json::parse(std::ifstream(bookmarks)));
            if (b) {
                library.bookmarks = b.take();
                for (CameraBookmark& bookmark : library.bookmarks)
                    bookmark.origin = "bundled";
            } else
                library.errors.push_back("demos/cameras/bookmarks.json: " + b.message());
        } catch (const std::exception& e) {
            library.errors.push_back(std::string("demos/cameras/bookmarks.json: ") + e.what());
        }
    }
    for (const LoadedDemo& d : library.demos)
        for (const DemoStep& step : d.sequence.steps) {
            std::vector<std::string> named;
            if (step.action == "camera" && step.params.contains("bookmark"))
                named.push_back(step.params["bookmark"].get<std::string>());
            const json keys = step.action == "camera" ? step.params.value("keys", json::array()) : json::array();
            for (const json& key : keys)
                if (key.contains("bookmark"))
                    named.push_back(key["bookmark"].get<std::string>());
            for (const std::string& id : named)
                if (!findBookmark(library.bookmarks, id) && !findBookmark(d.sequence.bookmarks, id))
                    library.errors.push_back(d.profile.id + "/" + step.id + ": there is no camera bookmark '" + id + "'");
        }
    return library;
}

std::string_view toString(StepOutcome o)
{
    switch (o) {
    case StepOutcome::Done: return "done";
    case StepOutcome::Failed: return "failed";
    case StepOutcome::Skipped: return "skipped";
    case StepOutcome::Cancelled: return "cancelled";
    }
    return "failed";
}

json toJson(const DemoRun& r)
{
    json steps = json::array();
    for (const StepRun& s : r.steps)
    {
        json step{{"id", s.id}, {"action", s.action}, {"outcome", toString(s.outcome)}, {"message", s.message},
                  {"startedUtc", s.startedUtc}, {"seconds", s.seconds}, {"result", s.result}};
        if (!s.caption.empty())
            step["caption"] = {{"text", s.caption}, {"provenance", s.provenance}};
        if (!s.narration.empty())
            step["narration"] = s.narration;
        if (!s.sounds.empty())
            step["sounds"] = s.sounds;
        if (!s.operations.empty())
            step["operations"] = s.operations;
        steps.push_back(step);
    }
    json exports = json::array();
    for (const RunExport& e : r.exports)
        exports.push_back({{"step", e.step}, {"file", e.file}, {"method", e.method}, {"sha256", e.sha256}, {"bytes", e.bytes}});
    json out = {{"format", kRunFormat},
            {"version", kFormatVersion},
            {"profile", r.profileId},
            {"sequence", r.sequenceId},
            {"sequenceVersion", r.sequenceVersion},
            {"applicationVersion", r.applicationVersion},
            {"project", {{"file", r.projectFile}, {"id", r.projectId}, {"sha256", r.projectSha256}}},
            {"simulation", r.simulation},
            {"screenshots", r.screenshots},
            {"notes", r.notes},
            {"status", r.status},
            {"message", r.message},
            {"startedUtc", r.startedUtc},
            {"finishedUtc", r.finishedUtc},
            {"steps", steps},
            {"exports", exports},
            {"frames", r.frames},
            // What this folder holds (REQ-CHAT-20261128-011): only application output. Graphics,
            // titles or music added in post-production are not in it and are not application output.
            {"applicationOutput", "everything in this run folder - the manifest, screenshots and their annotated copies, exports, frames, "
                                  "synthesized narration clips and the video assembled from them - was produced by the application during "
                                  "this run; a recorded voice-over is supplied material, copied here and named as recorded; "
                                  "post-production additions are not in it"}};
    if (!r.narration.empty())
        out["narration"] = r.narration;
    if (!r.video.empty())
        out["video"] = r.video;
    if (!r.captions.empty())
        out["captions"] = r.captions;
    if (!r.navigation.empty())
        out["navigation"] = r.navigation;
    if (!r.tour.empty())
        out["tour"] = r.tour;
    if (!r.reproduction.empty())
        out["reproduction"] = r.reproduction;
    if (!r.recording.empty())
        out["recording"] = r.recording;
    if (!r.package.empty())
        out["package"] = r.package;
    if (!r.definition.empty())
        out["definition"] = r.definition;
    if (!r.verification.empty())
        out["verification"] = r.verification;
    if (!r.mode.empty())
        out["mode"] = r.mode;
    if (!r.states.empty())
        out["states"] = r.states;
    if (!r.markers.empty())
        out["markers"] = r.markers;
    if (!r.failure.empty())
        out["failure"] = r.failure;
    if (!r.validation.empty())
        out["validation"] = r.validation;
    return out;
}

// --- SHA-256 (FIPS 180-4), for the project version recorded in a run manifest.
namespace {
constexpr std::array<uint32_t, 64> kK = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be,
    0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
    0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
    0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
    0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f,
    0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
inline uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
}  // namespace

std::string sha256OfFile(const std::filesystem::path& file)
{
    std::error_code error;
    if (!std::filesystem::is_regular_file(file, error))
        return {};  // a folder or nothing: no digest (reading a folder would throw)
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return {};
    return sha256OfText(std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()));
}

std::string sha256OfText(const std::string& text)
{
    std::string data = text;
    const uint64_t bits = static_cast<uint64_t>(data.size()) * 8;
    data.push_back(static_cast<char>(0x80));
    while (data.size() % 64 != 56)
        data.push_back('\0');
    for (int i = 7; i >= 0; --i)
        data.push_back(static_cast<char>((bits >> (8 * i)) & 0xff));
    std::array<uint32_t, 8> h = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    for (size_t chunk = 0; chunk < data.size(); chunk += 64) {
        std::array<uint32_t, 64> w{};
        for (int i = 0; i < 16; ++i)
            w[i] = (static_cast<uint32_t>(static_cast<unsigned char>(data[chunk + 4 * i])) << 24) |
                   (static_cast<uint32_t>(static_cast<unsigned char>(data[chunk + 4 * i + 1])) << 16) |
                   (static_cast<uint32_t>(static_cast<unsigned char>(data[chunk + 4 * i + 2])) << 8) |
                   static_cast<uint32_t>(static_cast<unsigned char>(data[chunk + 4 * i + 3]));
        for (int i = 16; i < 64; ++i) {
            const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], k = h[7];
        for (int i = 0; i < 64; ++i) {
            const uint32_t t1 = k + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + kK[i] + w[i];
            const uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
            k = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = b;
            b = a;
            a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += k;
    }
    std::ostringstream out;
    for (uint32_t v : h)
        out << std::hex << std::setw(8) << std::setfill('0') << v;
    return out.str();
}

}  // namespace resonant::demo
