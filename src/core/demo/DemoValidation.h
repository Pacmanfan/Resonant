// Demonstration validation (RES-DEMO-028, REQ-CHAT-20261128-044, ADR-000311): a demonstration
// checked before it runs, against what this installation and this machine provide. Eight parts:
// the physics engines its calculations need, the datasets it reads, the geometry it names (the
// projects it opens and the scene objects its steps select, frame or annotate), the visualization
// it shows (domains, quantities, layers and saved states), the order of its steps (a result read
// before it is calculated, a presentation used before it is prepared), its camera shots and
// bookmarks, the recording asked for, and where the run writes. Every problem names the part, the
// step and what is missing; an error means the run would fail or could not start, a warning that
// it may not show what was meant. Data and pure functions: the application describes itself in a
// ValidationEnvironment (which engines it has, which files exist, which objects a project holds).
#pragma once

#include "demo/CameraChoreography.h"
#include "demo/Demo.h"
#include "demo/DemoComponents.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace resonant::demo {

// physics, datasets, geometry, visualization, dependencies, camera, recording, output, components.
const std::vector<std::string>& validationCategories();

// The calculations a `run` step can make (its `what`), and the physics engine of each.
struct RunKind {
    std::string what, engine;
};
const std::vector<RunKind>& runKinds();
// The physics engines (the calculating parts of the application) a demonstration can need: the
// engines of the run kinds, then workflow, python, experiment-data, wave-experiment, electric-bell,
// resonant-pendulum.
const std::vector<std::string>& physicsEngines();
// The engine a step calculates with (empty: the step calculates nothing). A run of an unknown kind
// gives "unknown:<what>".
std::string engineOf(const DemoStep& step);

struct ValidationIssue {
    std::string category;          // validationCategories()
    std::string severity;          // error | warning
    std::string step;              // the step's id; empty: the demonstration as a whole
    std::string message;
    std::string text() const;      // "<category>: <step>: <message>"
};

struct ValidationReport {
    std::string demonstration;     // the profile's id, else the sequence's
    std::vector<ValidationIssue> issues;
    std::vector<std::pair<std::string, int>> checked;  // per category: how many references were checked
    bool ok() const;               // no error
    int errors() const;
    int warnings() const;
    std::vector<const ValidationIssue*> in(const std::string& category) const;
    // "Ready: 42 checks, no problems." or "Not ready: 2 errors, 1 warning. physics: ...".
    std::string summary() const;
    nlohmann::json toJson() const;
};

// What the installation and the machine provide, as the application sees them.
struct ValidationEnvironment {
    std::filesystem::path resources;  // the resource root: relative files of a demonstration are read here
    // The engines this installation provides (physicsEngines() names them). An engine missing here is
    // an error for every step that needs it.
    std::vector<std::string> engines;
    std::string pythonProblem;        // why Python cannot run (empty: it can)
    std::vector<std::string> workflows;  // the workflow ids the library knows
    // The scene objects (names and ids) of a project file under the resource root, or why it cannot
    // be read (nullopt with `why` set). Unset: projects are not opened.
    std::function<std::optional<std::vector<std::string>>(const std::string& path, std::string& why)> projectObjects;
    // The project open now (a sequence that opens none acts on it): its objects' names and ids.
    std::vector<std::string> openObjects;
    bool openProjectKnown = false;
    std::vector<CameraBookmark> bookmarks;  // the bundled and the user's (the sequence's own are added)
    // The reusable components (RES-DEMO-029): a sequence's uses are expanded with them before the other parts
    // are checked. Null: a sequence that uses components cannot be checked further.
    const ComponentLibrary* components = nullptr;
    // The recording asked for.
    bool frames = false;              // frames are captured
    bool video = false;               // a video is assembled
    bool voice = false;               // the narration is spoken
    bool package = false;             // a presentation package is written
    double frameRate = 0.0;
    std::string recordingProfile;     // the recording profile chosen (empty: none)
    bool encoderAvailable = false;    // ffmpeg (or the configured encoder) was found
    bool synthesizerAvailable = false;  // a voice engine for narration without a recording
    // Where the run writes (its folder is created inside), and the free space there (bytes; < 0: unknown).
    std::filesystem::path output;
    double freeBytes = -1.0;
};

// The demonstration checked against the environment. `profile` may be null (a sequence on its own).
ValidationReport validateDemonstration(const DemoSequence& sequence, const DemoProfile* profile, const ValidationEnvironment& environment);

}  // namespace resonant::demo
