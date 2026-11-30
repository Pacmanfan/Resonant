// Demonstrations (RES-DEMO-001..010, ADR-000215): profiles, sequences of
// application-level steps, and the manifest of a run. This is data only: the
// application's DemoController executes the steps with the application's own
// commands and waits for its events. Nothing here depends on a physics module,
// and nothing here produces a result: every result a demonstration shows is
// calculated by Resonant when the step runs.
#pragma once

#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace resonant::demo {

inline constexpr const char* kProfileFormat = "resonant.demo-profile";
inline constexpr const char* kSequenceFormat = "resonant.demo-sequence";
inline constexpr const char* kRunFormat = "resonant.demo-run";
inline constexpr const char* kTourFormat = "resonant.demo-tour";
inline constexpr const char* kTourRunFormat = "resonant.demo-tour-run";
inline constexpr int kFormatVersion = 1;

// The step actions (stable names; see docs/demos/DEMO_SEQUENCE_FORMAT.md).
const std::vector<std::string>& stepActions();

enum class FailureBehaviour { Stop, Continue };

// What a step says (RES-DEMO-013, ADR-000246): one text, shown on screen and spoken. `audio` is a
// recorded voice-over of exactly this text (a WAV file, relative to the resource root); without
// it the voice is synthesized when a synthesizer is installed, else the text is shown only.
// Its place and level in the sound (RES-DEMO-017): `delay` after the step begins, `pauseAfter`
// before the run goes on, `volume` as a factor, and fades at its ends.
struct StepNarration {
    std::string text;
    std::string audio;
    double delay = 0.0;       // seconds after the step begins
    double pauseAfter = 0.0;  // seconds of silence after it
    double volume = 1.0;      // 1: as recorded or synthesized
    double fadeIn = 0.0, fadeOut = 0.0;  // seconds
    bool empty() const { return text.empty(); }
};

// A sound that belongs to a step and is not narration (RES-DEMO-017), placed `offset` seconds
// after the step begins, and what it is said in `label`. Either a supplied WAV file (`file`:
// supplied material, never application output) or a computed one (`output`: a WAV the
// demonstration's own calculation wrote into the run folder in an earlier step of this run, such
// as a struck bell's ringing at a listener; named computed, never supplied; REQ-CHAT-20261128-048).
struct StepSound {
    std::string file;   // supplied: a .wav inside the resources
    std::string label;  // what it is ("a recording of ...", "music: ...", "the bell's ringing, computed in this run")
    double offset = 0.0, volume = 1.0, fadeIn = 0.0, fadeOut = 0.0;
    std::string output; // computed: a .wav in the run folder, written by an earlier step of the run
};

// Presenter notes of a step, in parts (RES-DEMO-017). They are for the presenter, not the
// audience: they are never shown in the narration overlay or spoken.
struct StepNotes {
    std::vector<std::string> talkingPoints, keyResults, warnings;
    std::string explanation;        // the scientific explanation
    double narrationSeconds = 0.0;  // the suggested duration of the narration; 0: none
    bool empty() const { return talkingPoints.empty() && keyResults.empty() && warnings.empty() && explanation.empty() && narrationSeconds <= 0.0; }
};

// A callout a step draws over the window while it is shown (RES-DEMO-018): a numbered marker
// with a label, at a fraction of the window or of the 3D viewport.
struct StepAnnotation {
    double x = 0.5, y = 0.5;
    std::string text;
    std::string anchor = "window";  // window | viewport
};

struct DemoStep {
    std::string id;
    std::string action;
    std::string description;
    nlohmann::json params = nlohmann::json::object();
    nlohmann::json expect = nlohmann::json::object();  // expected state after the step (checked)
    double timeoutSeconds = 60.0;                      // a bound for failure, never a reason for success
    FailureBehaviour onFailure = FailureBehaviour::Stop;
    std::string notes;       // presenter notes (free text)
    StepNotes notesParts;    // ... and in parts: talking points, explanation, key results, warnings, suggested duration
    std::vector<StepSound> sounds;
    std::vector<StepAnnotation> annotations;  // shown during the step (a `capture` step's own are in its params)
    std::string screenshot;  // the screenshot this step illustrates (or captures)
    // What the viewer is told during the step and where it comes from (REQ-CHAT-20261128-011):
    // computed (by this run), idealized (a computed model with stated idealizations), synthetic
    // (generated data, never a measurement), measured (a measured file or acquisition) or
    // explanatory (words only, no number). Recorded in the manifest with the step.
    std::string caption, provenance;
    StepNarration narration;
};

// The provenance vocabulary of a caption.
const std::vector<std::string>& captionProvenances();

// The narration a step shows and speaks: its `narration`, else the text of a `pause` step
// (sequences written before narration existed). Empty: the step says nothing.
std::string narrationText(const DemoStep& step);
// Where the narration's statement comes from: the step's caption provenance; a narrated step
// without a caption is explanatory (words only).
std::string narrationProvenance(const DemoStep& step);
// The honesty rule a narration can be checked against mechanically: explanatory narration holds
// no number (a number belongs to a step whose caption says where it comes from). Empty: fine.
std::string narrationProblem(const DemoStep& step);
// The presenter notes as one text: the free text, then each part under its heading.
std::string notesText(const DemoStep& step);

struct DemoSequence {
    std::string id;
    std::string version = "1";
    std::string name;
    std::vector<DemoStep> steps;
    Status validate() const;
};

// The seven questions every demonstration answers (request section 31).
struct DemoStory {
    std::string problem, configure, calculate, meaning, inspect, value, assumptions;
};

struct DemoProfile {
    std::string id, name, description, audience, domain;
    std::string status = "available";  // available | partial | planned
    std::string project;               // example project, relative to the resource root
    std::string workspace;             // initial workspace (panel)
    std::vector<std::string> requires_;  // capabilities ("python", workflow ids, actions)
    std::vector<std::string> data;       // datasets used (labelled synthetic or measured)
    std::string sequence;                // sequence file, relative to the resource root
    std::vector<std::string> expected;   // expected results, in words
    nlohmann::json camera = nlohmann::json::object();
    nlohmann::json visualization = nlohmann::json::object();
    std::vector<std::string> screenshots;
    std::string notes;                   // presenter notes file
    double durationMinutes = 0.0;
    std::vector<std::string> completion; // completion criteria, in words
    std::vector<std::string> limitations;
    std::vector<std::string> remaining;  // what a partial demonstration still lacks
    DemoStory story;
    Status validate() const;
};

Result<DemoSequence> sequenceFromJson(const nlohmann::json& j);
nlohmann::json toJson(const DemoSequence& sequence);
Result<DemoProfile> profileFromJson(const nlohmann::json& j);
nlohmann::json toJson(const DemoProfile& profile);

// The demonstrations under a resource root (<root>/demos/profiles/*.json);
// each profile with its sequence. A broken file is reported, not skipped.
struct LoadedDemo {
    DemoProfile profile;
    DemoSequence sequence;
};

// A tour (RES-DEMO-016): several demonstrations walked in sequence, live or recorded. An
// optional entry whose demonstration does not exist yet (or is planned) is skipped, with the
// reason; a missing entry that is not optional is an error.
struct TourEntry {
    std::string demo;
    bool optional = false;
    std::string narration;  // what introduces it (shown and spoken); default: the demonstration's name
};
struct DemoTour {
    std::string id, name, description;
    std::vector<TourEntry> entries;
    Status validate() const;
};
Result<DemoTour> tourFromJson(const nlohmann::json& j);
nlohmann::json toJson(const DemoTour& tour);

struct DemoLibrary {
    std::vector<LoadedDemo> demos;
    std::vector<DemoTour> tours;  // <root>/demos/tours/*.json
    std::vector<std::string> errors;
    const LoadedDemo* find(const std::string& id) const;
    const DemoTour* findTour(const std::string& id) const;
};

// The stops of a tour against a library: what plays, what is skipped and why.
struct TourStop {
    TourEntry entry;
    bool plays = false;
    std::string reason;  // why it is skipped
};
Result<std::vector<TourStop>> resolveTour(const DemoTour& tour, const DemoLibrary& library);
// The demonstration's sequence with the tour's introduction as its first step (a narrated pause).
DemoSequence withTourIntroduction(const LoadedDemo& demo, const TourEntry& entry);
inline constexpr const char* kTourIntroductionStep = "tour-introduction";
DemoLibrary loadDemoLibrary(const std::filesystem::path& resourceRoot);
Result<DemoSequence> loadSequence(const std::filesystem::path& file);

// The manifest of one run (request section 33).
enum class StepOutcome { Done, Failed, Skipped, Cancelled };
std::string_view toString(StepOutcome outcome);

struct StepRun {
    std::string id, action;
    StepOutcome outcome = StepOutcome::Done;
    std::string message;
    std::string startedUtc;
    double seconds = 0.0;
    nlohmann::json result = nlohmann::json::object();  // what the step calculated or checked
    std::string caption, provenance;
    // The narration as it was given: {text, provenance, source (recorded|synthesized|none), file,
    // seconds, startSeconds, reason}. Empty: the step said nothing.
    nlohmann::json narration = nlohmann::json::object();
    // The step's other sounds as they were placed: [{file, label, source: "supplied" or "computed", startSeconds, seconds, ...}].
    nlohmann::json sounds = nlohmann::json::array();
};

// A file a step wrote into the run folder (an `export`).
struct RunExport {
    std::string step, file, method, sha256;
    std::uint64_t bytes = 0;
};

struct DemoRun {
    std::string profileId, sequenceId, sequenceVersion;
    std::string applicationVersion;
    std::string projectFile, projectId, projectSha256;
    nlohmann::json simulation = nlohmann::json::object();  // the project's solver settings when the run started
    std::vector<std::string> screenshots;
    std::vector<std::string> notes;
    std::string status = "running";  // running | completed | failed | cancelled
    std::string message;
    std::string startedUtc, finishedUtc;
    std::vector<StepRun> steps;
    std::vector<RunExport> exports;
    nlohmann::json frames = nlohmann::json::object();  // {fps, count, folder, index}: the frames captured at a fixed rate
    nlohmann::json narration = nlohmann::json::object();   // which voice was used, stated plainly (RES-DEMO-014)
    nlohmann::json video = nlohmann::json::object();       // the assembled video, or why there is none (RES-DEMO-015)
    nlohmann::json captions = nlohmann::json::object();    // the subtitle file of the narration (RES-DEMO-017)
    nlohmann::json navigation = nlohmann::json::array();   // Back / Next of a live walk-through
    nlohmann::json tour = nlohmann::json::object();        // {id, stop, stops} when the run is a stop of a tour
    // What the run depends on, so it can be made again and checked (RES-DEMO-019): the clock, the
    // configuration with its SHA-256s, the application and solver versions, the datasets, the seeds,
    // the camera keyframes and visualization settings, and where runs can still differ.
    nlohmann::json reproduction = nlohmann::json::object();
    // What the recording was made with and how it went (RES-DEMO-020): the profile, the picture's size
    // asked for and rendered, the rate, the encoder, antialiasing, rendering quality, clock and
    // composition, and the diagnostics (frames, drawing time, encoding, size, errors).
    nlohmann::json recording = nlohmann::json::object();
    nlohmann::json package = nlohmann::json::object();  // the presentation package, or why there is none
};
nlohmann::json toJson(const DemoRun& run);

std::string sha256OfFile(const std::filesystem::path& file);  // hex; empty when unreadable
std::string sha256OfText(const std::string& text);            // hex

}  // namespace resonant::demo
