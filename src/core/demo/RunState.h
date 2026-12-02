// The explicit states of a demonstration run, the only transitions between them, the modes a run
// is executed in, and the kinds of operation a step performs (RES-DEMO-023, ADR-000297).
//
// The engine (src/app/DemoController) derives its state from what it is doing at defined points
// and records every transition with its time; a transition this table does not allow is an
// engine error, reported and visible in the run manifest, never silently accepted.
#pragma once

#include "demo/Demo.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace resonant::demo {

enum class DemoState {
    NotStarted,           // no run yet
    Initializing,         // the run folder, the narration clips, the window and the clock are being prepared
    Ready,                // prepared; no step has run yet
    Running,              // a step runs or the next one is about to
    Paused,               // the presenter paused: no further step starts until Resume or Next
    WaitingForPresenter,  // a step is done and waits for the presenter's Next
    Recording,            // running while frames (and a video) are recorded; also while the video is assembled
    Completed,
    Failed,
    Cancelled,
};

std::string_view toString(DemoState state);
std::optional<DemoState> demoStateFromString(std::string_view text);
const std::vector<DemoState>& demoStates();  // in declaration order
bool isTerminal(DemoState state);             // completed, failed or cancelled
// Whether a run may go from `from` straight to `to` (a new run starts from NotStarted or a terminal state).
bool canTransition(DemoState from, DemoState to);

// How a run is executed. `replay` is a recording on the frame clock: the same configuration gives
// the same frames (RES-DEMO-019); `recording` records frames or a video on the wall clock.
enum class RunMode { Interactive, Presenter, Unattended, Recording, Replay };
std::string_view toString(RunMode mode);
RunMode runModeOf(bool attended, bool presenter, bool recording, bool frameClock);

// The operations a step performs, beside its action: its primary kind (from the action and, for
// the wave experiment and the bell, the operation) plus annotation, text (narration or caption),
// verification (`expect`), screenshot and wait where the step has them. The vocabulary:
// scientific, visualization, camera, data, annotation, text, wait, verification, screenshot, marker.
const std::vector<std::string>& stepKinds();
std::string primaryKind(const DemoStep& step);
std::vector<std::string> stepOperations(const DemoStep& step);

// Whether a failed step may let the run go on (RES-DEMO-023): a scientifically significant
// operation - a calculation (primary kind scientific) or a check (verification, or a step with
// `expect` checks) - never does. `onFailure: continue` is refused on such a step; a view, camera,
// screenshot, data or marker step may continue, and the run then says which steps failed.
bool mayContinueAfterFailure(const DemoStep& step);
resonant::Status checkFailureBehaviour(const DemoSequence& sequence);

}  // namespace resonant::demo
