#include "demo/PresentationTimeline.h"

#include "demo/CameraChoreography.h"
#include "demo/ScientificAnimation.h"

#include <algorithm>
#include <cmath>

namespace resonant::demo {

using json = nlohmann::json;

namespace {

constexpr double kNarrationGap = 0.6;  // a breath between two narrations (as the engine holds them)

std::string opOf(const DemoStep& s)
{
    const auto it = s.params.find("op");
    return it != s.params.end() && it->is_string() ? it->get<std::string>() : std::string();
}

double numberOf(const json& p, const char* key)
{
    const auto it = p.find(key);
    return it != p.end() && it->is_number() ? it->get<double>() : 0.0;
}

// What the step's action does with time: its planned seconds, or that it waits for something.
struct ActionTime {
    double seconds = 0.0;
    bool open = false;
    std::string waitsFor;
};

ActionTime actionTime(const DemoStep& s, const TimelineOptions& o)
{
    const std::string& a = s.action;
    const std::string op = opOf(s);
    if (a == "camera")
        return {plannedSeconds(s.params) / std::max(o.cameraTimeScale, 1e-9), false, {}};
    if ((a == "animate" || a == "pendulum" || a == "bell") && (op == "play" || op == "move"))
        return {numberOf(s.params, "seconds") / std::max(o.playbackTimeScale, 1e-9), false, {}};
    if (a == "playback" && op != "close") {
        // Its length as planned; a transient given by its rate depends on the data's range: at least the open length.
        const auto plan = playbackPlanFromJson(s.params);
        const double seconds = plan ? plan.value().playbackSeconds() : 0.0;
        if (seconds > 0.0)
            return {seconds / std::max(o.playbackTimeScale, 1e-9), false, {}};
        return {0.0, true, "calculation"};
    }
    if (a == "run" || a == "workflow" || a == "python" || a == "wait" || ((a == "animate" || a == "bell" || a == "pendulum") && (op == "prepare" || op == "await")))
        return {0.0, true, "calculation"};
    if (a == "pause")
        return {0.0, true, "presenter"};
    return {};
}

bool simulationEvent(const DemoStep& s)
{
    const std::string& a = s.action;
    const std::string op = opOf(s);
    return a == "run" || a == "workflow" || a == "python" || a == "wait" || a == "project-action" || a == "promote" || a == "experiment-data" ||
           ((a == "animate" || a == "bell" || a == "pendulum") && (op == "prepare" || op == "await" || op == "play" || op == "sound")) ||
           (a == "playback" && op != "close");  // simulated time (or a phase) played
}

bool visualizationChange(const DemoStep& s)
{
    const std::string& a = s.action;
    const std::string op = opOf(s);
    return a == "visualization" || a == "layers" || a == "playback" || ((a == "animate" || a == "bell" || a == "pendulum") && (op == "present" || op == "show")) ||
           (a == "show" && (s.params.contains("domain") || s.params.contains("result") || s.params.contains("pattern3d")));
}

bool graphChange(const DemoStep& s)
{
    // Panels with plots and tables shown or hidden: a panel or tab shown, the docks arranged.
    return (s.action == "show" && (s.params.contains("panel") || s.params.contains("tab") || s.params.contains("curve"))) ||
           (s.action == "playback" && s.params.contains("graph")) ||  // a graph on the simulation clock (RES-DEMO-027)
           (s.action == "workspace" && (s.params.contains("docks") || s.params.contains("tab") || s.params.contains("panel")));
}

bool cameraMove(const DemoStep& s)
{
    return s.action == "camera" || ((s.action == "animate" || s.action == "pendulum" || s.action == "bell") && s.params.contains("camera"));
}

}  // namespace

const std::vector<std::string>& timelineLanes()
{
    static const std::vector<std::string> lanes = {"steps", "camera", "simulation", "visualization", "annotations", "graphs", "callouts", "narration", "markers"};
    return lanes;
}

std::string_view toString(TimelineLane lane)
{
    return timelineLanes()[static_cast<size_t>(lane)];
}

PresentationTimeline buildTimeline(const DemoSequence& sequence, const TimelineOptions& o)
{
    PresentationTimeline t;
    double clock = 0.0;
    for (size_t k = 0; k < sequence.steps.size(); ++k) {
        const DemoStep& s = sequence.steps[k];
        const int index = static_cast<int>(k);
        const ActionTime action = actionTime(s, o);
        TimelineStep st;
        st.index = index;
        st.id = s.id;
        st.action = s.action;
        st.pace = s.pace.empty() ? "auto" : s.pace.mode;
        st.start = clock;
        double seconds = action.seconds;
        bool open = action.open;
        std::string waitsFor = action.waitsFor;
        // The narration, read or spoken, holds a narrated step when it sets the pace.
        const std::string text = narrationText(s);
        const double spoken = k < o.narrationSeconds.size() && o.narrationSeconds[k] > 0.0 ? o.narrationSeconds[k] : (text.empty() ? 0.0 : readingSeconds(text));
        if (!text.empty() && o.followNarration)
            seconds = std::max(seconds, s.narration.delay + spoken + s.narration.pauseAfter + kNarrationGap);
        if (!s.transition.empty())
            seconds = std::max(seconds, s.transition.seconds);
        // The step's own pace.
        if (s.pace.mode == "fixed")
            seconds = std::max(seconds, s.pace.seconds);
        else if (s.pace.mode == "presenter" || s.pace.mode == "condition" || s.pace.mode == "calculation") {
            open = true;
            waitsFor = s.pace.mode;
        }
        // Annotations shown for a time hold the step until they have been seen.
        for (const StepAnnotation& a : s.annotations)
            if (a.seconds > 0.0)
                seconds = std::max(seconds, a.at + a.seconds);
        if (open)
            seconds = std::max(seconds, o.openSeconds);
        st.seconds = seconds;
        st.open = open;
        st.waitsFor = waitsFor;
        t.steps.push_back(st);

        TimelineItem step{TimelineLane::Steps, index, s.id + " (" + s.action + ")", clock, seconds, open, waitsFor, -1, s.transition.kind};
        t.items.push_back(step);
        if (cameraMove(s)) {
            const double move = s.action == "camera" ? action.seconds : numberOf(s.params, "seconds") / std::max(o.playbackTimeScale, 1e-9);
            const std::string what = s.action == "camera" ? (s.params.contains("op") ? s.params["op"].get<std::string>() : std::string(isCameraShot(s.params) ? "move" : "cut"))
                                                          : "with " + s.action;
            t.items.push_back({TimelineLane::Camera, index, "camera " + what, clock, move, false, {}, -1, {}});
        }
        if (simulationEvent(s))
            t.items.push_back({TimelineLane::Simulation, index, s.action + (opOf(s).empty() ? "" : " " + opOf(s)) +
                                                                    (s.params.contains("what") ? " " + s.params["what"].get<std::string>() : ""),
                               clock, action.open ? std::max(o.openSeconds, seconds) : action.seconds, action.open, action.waitsFor, -1, {}});
        if (visualizationChange(s))
            t.items.push_back({TimelineLane::Visualization, index, s.action + (opOf(s).empty() ? "" : " " + opOf(s)), clock, action.seconds, false, {}, -1, {}});
        if (graphChange(s))
            t.items.push_back({TimelineLane::Graphs, index,
                               s.action == "playback" ? "playback graph " + (s.params["graph"].is_object() ? s.params["graph"].value("dataset", std::string()) : std::string())
                                                      : s.action + " " + (s.params.contains("tab") ? s.params.value("tab", std::string()) : s.params.value("panel", std::string())),
                               clock, seconds, open, {}, -1, {}});
        for (size_t n = 0; n < s.annotations.size(); ++n) {
            const StepAnnotation& a = s.annotations[n];
            const bool number = a.kind == "value" || a.kind == "quantity";
            const double shown = a.seconds > 0.0 ? a.seconds : std::max(0.0, seconds - a.at);
            t.items.push_back({number ? TimelineLane::Callouts : TimelineLane::Annotations, index, a.kind + (a.text.empty() ? "" : ": " + a.text),
                               clock + a.at, shown, a.seconds <= 0.0 && open, {}, static_cast<int>(n), {}});
        }
        if (!text.empty())
            t.items.push_back({TimelineLane::Narration, index, text, clock + s.narration.delay, spoken, false, {}, -1, {}});
        if (s.action == "marker")
            t.items.push_back({TimelineLane::Markers, index, s.params.value("name", s.id), clock, 0.0, false, {}, -1, {}});
        clock += seconds;
    }
    t.seconds = clock;
    return t;
}

int PresentationTimeline::stepAt(double time) const
{
    int found = -1;
    for (const TimelineStep& s : steps)
        if (s.start <= time + 1e-12)
            found = s.index;
    return found;
}

double PresentationTimeline::startOf(int step) const
{
    for (const TimelineStep& s : steps)
        if (s.index == step)
            return s.start;
    return 0.0;
}

std::vector<const TimelineItem*> PresentationTimeline::at(double time) const
{
    std::vector<const TimelineItem*> on;
    for (const TimelineItem& i : items)
        if (i.start <= time + 1e-12 && (time < i.start + i.seconds || (i.seconds <= 0.0 && std::abs(time - i.start) <= 1e-12)))
            on.push_back(&i);
    std::stable_sort(on.begin(), on.end(), [](const TimelineItem* a, const TimelineItem* b) { return a->lane < b->lane; });
    return on;
}

std::vector<const TimelineItem*> PresentationTimeline::inLane(TimelineLane lane) const
{
    std::vector<const TimelineItem*> out;
    for (const TimelineItem& i : items)
        if (i.lane == lane)
            out.push_back(&i);
    return out;
}

json PresentationTimeline::toJson() const
{
    json list = json::array();
    for (const TimelineItem& i : items) {
        json j = {{"lane", std::string(toString(i.lane))}, {"step", i.step}, {"label", i.label}, {"start", i.start}, {"seconds", i.seconds}};
        if (i.open)
            j["open"] = i.waitsFor.empty() ? json(true) : json(i.waitsFor);
        if (i.annotation >= 0)
            j["annotation"] = i.annotation;
        if (!i.transition.empty())
            j["transition"] = i.transition;
        list.push_back(j);
    }
    return {{"seconds", seconds}, {"items", list}};
}

// --- the editor's changes ---------------------------------------------------------------------------

namespace {

Result<DemoSequence> checked(DemoSequence s)
{
    if (Status st = s.validate(); !st)
        return Result<DemoSequence>::failure(st.message());
    return s;
}

DemoStep* stepOf(DemoSequence& s, const std::string& id)
{
    for (DemoStep& d : s.steps)
        if (d.id == id)
            return &d;
    return nullptr;
}

}  // namespace

Result<DemoSequence> setStepDuration(const DemoSequence& sequence, const std::string& step, double seconds)
{
    DemoSequence s = sequence;
    DemoStep* d = stepOf(s, step);
    if (!d)
        return Result<DemoSequence>::failure("the sequence has no step '" + step + "'");
    if (seconds > 0.0)
        d->pace = {"fixed", seconds, json::object()};
    else if (d->pace.mode == "fixed")
        d->pace = {};
    return checked(std::move(s));
}

Result<DemoSequence> setStepPace(const DemoSequence& sequence, const std::string& step, const StepPace& pace)
{
    DemoSequence s = sequence;
    DemoStep* d = stepOf(s, step);
    if (!d)
        return Result<DemoSequence>::failure("the sequence has no step '" + step + "'");
    d->pace = pace.mode == "auto" ? StepPace{} : pace;
    return checked(std::move(s));
}

Result<DemoSequence> positionAnnotation(const DemoSequence& sequence, const std::string& step, int annotation, double at, double seconds)
{
    DemoSequence s = sequence;
    DemoStep* d = stepOf(s, step);
    if (!d)
        return Result<DemoSequence>::failure("the sequence has no step '" + step + "'");
    if (annotation < 0 || annotation >= static_cast<int>(d->annotations.size()))
        return Result<DemoSequence>::failure("the step '" + step + "' has no annotation " + std::to_string(annotation + 1));
    StepAnnotation& a = d->annotations[static_cast<size_t>(annotation)];
    a.at = at;
    a.seconds = seconds;
    if (seconds > 0.0 && a.fadeIn + a.fadeOut > seconds) {
        // The fades shrink with the time it is shown, in proportion.
        const double f = seconds / (a.fadeIn + a.fadeOut);
        a.fadeIn *= f;
        a.fadeOut *= f;
    }
    return checked(std::move(s));
}

Result<DemoSequence> positionNarration(const DemoSequence& sequence, const std::string& step, double delay)
{
    DemoSequence s = sequence;
    DemoStep* d = stepOf(s, step);
    if (!d)
        return Result<DemoSequence>::failure("the sequence has no step '" + step + "'");
    if (d->narration.empty())
        return Result<DemoSequence>::failure("the step '" + step + "' says nothing: it has no narration to place");
    if (delay < 0.0 || delay > 600.0)
        return Result<DemoSequence>::failure("a narration begins 0 to 600 seconds after its step");
    d->narration.delay = delay;
    return checked(std::move(s));
}

Result<DemoSequence> moveStep(const DemoSequence& sequence, const std::string& step, int index)
{
    DemoSequence s = sequence;
    const auto it = std::find_if(s.steps.begin(), s.steps.end(), [&](const DemoStep& d) { return d.id == step; });
    if (it == s.steps.end())
        return Result<DemoSequence>::failure("the sequence has no step '" + step + "'");
    if (index < 0 || index >= static_cast<int>(s.steps.size()))
        return Result<DemoSequence>::failure("a step moves to a place between 1 and " + std::to_string(s.steps.size()));
    DemoStep moved = *it;
    s.steps.erase(it);
    s.steps.insert(s.steps.begin() + index, std::move(moved));
    // A step that reads a result (a verification, a value shown) still comes after the step that calculates it.
    if (Status st = s.validate(); !st)
        return Result<DemoSequence>::failure("the step cannot move there: " + st.message());
    // A demonstration opens its project before any other step needs it.
    const auto open = std::find_if(sequence.steps.begin(), sequence.steps.end(), [](const DemoStep& d) { return d.action == "open-project"; });
    if (open != sequence.steps.end() && open == sequence.steps.begin() && s.steps.front().action != "open-project")
        return Result<DemoSequence>::failure("the step cannot move there: the demonstration opens its project first");
    return s;
}

Result<DemoSequence> setStepTransition(const DemoSequence& sequence, const std::string& step, const StepTransition& transition)
{
    DemoSequence s = sequence;
    DemoStep* d = stepOf(s, step);
    if (!d)
        return Result<DemoSequence>::failure("the sequence has no step '" + step + "'");
    d->transition = transition.kind.empty() ? StepTransition{} : transition;
    return checked(std::move(s));
}

}  // namespace resonant::demo
