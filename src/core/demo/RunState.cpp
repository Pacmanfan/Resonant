#include "demo/RunState.h"

#include <algorithm>

namespace resonant::demo {

std::string_view toString(DemoState state)
{
    switch (state) {
    case DemoState::NotStarted: return "not-started";
    case DemoState::Initializing: return "initializing";
    case DemoState::Ready: return "ready";
    case DemoState::Running: return "running";
    case DemoState::Paused: return "paused";
    case DemoState::WaitingForPresenter: return "waiting-for-presenter";
    case DemoState::Recording: return "recording";
    case DemoState::Completed: return "completed";
    case DemoState::Failed: return "failed";
    case DemoState::Cancelled: return "cancelled";
    }
    return "not-started";
}

const std::vector<DemoState>& demoStates()
{
    static const std::vector<DemoState> states = {DemoState::NotStarted, DemoState::Initializing, DemoState::Ready,
                                                  DemoState::Running, DemoState::Paused, DemoState::WaitingForPresenter,
                                                  DemoState::Recording, DemoState::Completed, DemoState::Failed,
                                                  DemoState::Cancelled};
    return states;
}

std::optional<DemoState> demoStateFromString(std::string_view text)
{
    for (DemoState s : demoStates())
        if (toString(s) == text)
            return s;
    return std::nullopt;
}

bool isTerminal(DemoState state)
{
    return state == DemoState::Completed || state == DemoState::Failed || state == DemoState::Cancelled;
}

bool canTransition(DemoState from, DemoState to)
{
    using S = DemoState;
    if (from == to)
        return false;
    // A new run starts from no run, or after the previous one ended.
    if (to == S::Initializing)
        return from == S::NotStarted || isTerminal(from);
    switch (from) {
    case S::NotStarted:
        return false;
    case S::Initializing:
        return to == S::Ready || to == S::Failed || to == S::Cancelled;
    case S::Ready:
        return to == S::Running || to == S::Recording || to == S::Paused || to == S::Completed || to == S::Failed ||
               to == S::Cancelled;
    case S::Running:
    case S::Recording:
        return to == S::Paused || to == S::WaitingForPresenter || to == S::Completed || to == S::Failed || to == S::Cancelled;
    case S::Paused:
        return to == S::Running || to == S::Recording || to == S::WaitingForPresenter || to == S::Completed ||
               to == S::Failed || to == S::Cancelled;
    case S::WaitingForPresenter:
        return to == S::Running || to == S::Recording || to == S::Paused || to == S::Failed || to == S::Cancelled;
    case S::Completed:
    case S::Failed:
    case S::Cancelled:
        return false;
    }
    return false;
}

std::string_view toString(RunMode mode)
{
    switch (mode) {
    case RunMode::Interactive: return "interactive";
    case RunMode::Presenter: return "presenter";
    case RunMode::Unattended: return "unattended";
    case RunMode::Recording: return "recording";
    case RunMode::Replay: return "replay";
    }
    return "unattended";
}

RunMode runModeOf(bool attended, bool presenter, bool recording, bool frameClock)
{
    if (recording)
        return frameClock ? RunMode::Replay : RunMode::Recording;
    if (attended)
        return presenter ? RunMode::Presenter : RunMode::Interactive;
    return RunMode::Unattended;
}

const std::vector<std::string>& stepKinds()
{
    static const std::vector<std::string> kinds = {"scientific", "visualization", "camera",     "data",       "annotation",
                                                   "text",       "wait",          "verification", "screenshot", "marker"};
    return kinds;
}

namespace {
std::string opOf(const DemoStep& step)
{
    const auto it = step.params.find("op");
    return it != step.params.end() && it->is_string() ? it->get<std::string>() : std::string();
}
}  // namespace

std::string primaryKind(const DemoStep& step)
{
    const std::string& a = step.action;
    if (a == "run" || a == "workflow" || a == "python" || a == "project-action" || a == "promote" || a == "experiment-data")
        return "scientific";
    if (presentationAction(a)) {
        const std::string op = opOf(step);
        if (op == "prepare" || op == "await" || op == "sound")  // `sound`: the bell's ringing computed at a listener
            return "scientific";
        if (op == "export")
            return "data";
        if (op == "expect")
            return "verification";
        return "visualization";  // move, present, play, show, close
    }
    if (a == "visualization" || a == "show" || a == "workspace" || a == "presenter" || a == "help" || a == "layers" || a == "playback")
        return "visualization";
    if (a == "camera")
        return "camera";
    if (a == "open-project" || a == "select" || a == "export")
        return "data";
    if (a == "expect" || a == "verify")
        return "verification";
    if (a == "capture")
        return "screenshot";
    if (a == "marker")
        return "marker";
    if (a == "pause" || a == "wait")
        return "wait";
    return "scientific";  // an action not classified here counts as significant: a failure of it always stops the run
}

std::vector<std::string> stepOperations(const DemoStep& step)
{
    std::vector<std::string> ops = {primaryKind(step)};
    const auto add = [&ops](const std::string& kind) {
        if (std::find(ops.begin(), ops.end(), kind) == ops.end())
            ops.push_back(kind);
    };
    const std::string& a = step.action;
    const std::string op = opOf(step);
    const bool waits = a == "run" || a == "workflow" || a == "python" || a == "pause" || a == "wait" ||
                       ((a == "animate" || a == "bell") && (op == "prepare" || op == "await" || op == "move" || op == "play" || op == "show")) ||
                       (a == "pendulum" && (op == "prepare" || op == "play")) ||
                       (a == "fabricator" && (op == "await" || op == "show" || op == "play")) || (a == "camera" && plannedSeconds(step.params) > 0.0) ||
                       (a == "layers" && (op == "animate" || op == "spotlight" || op == "compare") && step.params.value("seconds", 0.0) > 0.0) ||
                       (a == "playback" && op != "close") ||  // a scientific animation plays (RES-DEMO-027)
                       !step.pace.empty();  // a camera shot plays (RES-DEMO-024); a pace waits (RES-DEMO-025)
    if (waits)
        add("wait");
    if (!step.annotations.empty())
        add("annotation");
    if (!narrationText(step).empty() || !step.caption.empty())
        add("text");
    if (!step.expect.empty())
        add("verification");
    if (!step.screenshot.empty())
        add("screenshot");
    return ops;
}

bool mayContinueAfterFailure(const DemoStep& step)
{
    const std::vector<std::string> ops = stepOperations(step);
    return ops.front() != "scientific" && std::find(ops.begin(), ops.end(), "verification") == ops.end();
}

resonant::Status checkFailureBehaviour(const DemoSequence& sequence)
{
    for (const DemoStep& step : sequence.steps)
        if (step.onFailure == FailureBehaviour::Continue && !mayContinueAfterFailure(step))
            return resonant::Status::failure(sequence.id + "/" + step.id + ": onFailure 'continue' is not allowed on a " + primaryKind(step) +
                                             " step or a step with checks: a run never goes on after a calculation or a check failed");
    return resonant::Status::success();
}

}  // namespace resonant::demo
