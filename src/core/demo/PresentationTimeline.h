// The presentation timeline (RES-DEMO-025, REQ-CHAT-20261128-037): a demonstration sequence laid
// out in time, lane by lane - its steps, camera moves, simulation events, visualization changes,
// annotations, graphs, numerical callouts, narration and recording markers - with the time each
// takes as planned, and the edits the presentation editor makes to it. A wait whose length only
// the run decides (a calculation, the presenter, a condition) is marked open and drawn at a
// minimum width: the timeline plans, the run's events decide. Data only: no Qt, no clock.
#pragma once

#include "demo/Demo.h"
#include "demo/Narration.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::demo {

enum class TimelineLane { Steps, Camera, Simulation, Visualization, Annotations, Graphs, Callouts, Narration, Markers };
const std::vector<std::string>& timelineLanes();  // steps, camera, simulation, visualization, annotations, graphs, callouts, narration, markers
std::string_view toString(TimelineLane lane);

struct TimelineItem {
    TimelineLane lane = TimelineLane::Steps;
    int step = -1;                // the index of its step
    std::string label;
    double start = 0.0;           // s from the start of the presentation, as planned
    double seconds = 0.0;         // as planned (0: an instant)
    bool open = false;            // lasts until something happens: `seconds` is its least length
    std::string waitsFor;         // calculation, presenter, condition (open items)
    int annotation = -1;          // its index among the step's annotations (annotations and callouts)
    std::string transition;       // a scene transition into the step (steps lane)
};

struct TimelineStep {
    int index = 0;
    std::string id, action, pace;  // pace: auto, fixed, presenter, condition, calculation
    double start = 0.0, seconds = 0.0;
    bool open = false;
    std::string waitsFor;
};

struct PresentationTimeline {
    std::vector<TimelineStep> steps;
    std::vector<TimelineItem> items;
    double seconds = 0.0;  // the planned length, an open wait at its least
    // The step shown at time t (the last one begun at or before it); -1 before the first.
    int stepAt(double t) const;
    double startOf(int step) const;
    // What is on at time t, in lane order.
    std::vector<const TimelineItem*> at(double t) const;
    std::vector<const TimelineItem*> inLane(TimelineLane lane) const;
    nlohmann::json toJson() const;
};

struct TimelineOptions {
    std::vector<double> narrationSeconds;  // per step, when the clips are known; else the reading time (Narration's readingSeconds)
    bool followNarration = true;           // a narrated step holds for its narration (the Follow Narration pace)
    double cameraTimeScale = 1.0;          // the camera shots' tempo (RESONANT_WAVE_PLAYBACK_SCALE)
    double playbackTimeScale = 1.0;        // the animations' tempo
    double openSeconds = 2.0;              // the least length shown for an open wait
};

PresentationTimeline buildTimeline(const DemoSequence& sequence, const TimelineOptions& options = {});

// The presentation editor's changes (each returns the changed sequence, checked, or why not).
// A step's duration: a fixed pace of `seconds` (0: back to auto).
Result<DemoSequence> setStepDuration(const DemoSequence& sequence, const std::string& step, double seconds);
// A step's pace (auto, fixed, presenter, condition with `until`, calculation).
Result<DemoSequence> setStepPace(const DemoSequence& sequence, const std::string& step, const StepPace& pace);
// When an annotation shows within its step, and for how long (0: until the step ends).
Result<DemoSequence> positionAnnotation(const DemoSequence& sequence, const std::string& step, int annotation, double at, double seconds);
// When a step's narration begins within it.
Result<DemoSequence> positionNarration(const DemoSequence& sequence, const std::string& step, double delay);
// A step moved to another place; refused when a step or a check would read a result before it is calculated.
Result<DemoSequence> moveStep(const DemoSequence& sequence, const std::string& step, int index);
// A step's scene transition (an empty kind removes it).
Result<DemoSequence> setStepTransition(const DemoSequence& sequence, const std::string& step, const StepTransition& transition);

}  // namespace resonant::demo
