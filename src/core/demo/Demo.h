// Demonstrations (RES-DEMO-001..010, ADR-000215): profiles, sequences of
// application-level steps, and the manifest of a run. This is data only: the
// application's DemoController executes the steps with the application's own
// commands and waits for its events. Nothing here depends on a physics module,
// and nothing here produces a result: every result a demonstration shows is
// calculated by Resonant when the step runs.
#pragma once

#include "demo/CameraChoreography.h"
#include "demo/Versioning.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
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
// with a label, at a fraction of the window or of the 3D viewport. The presentation annotations
// (RES-DEMO-025) add kinds, the world as an anchor (a coordinate or a scientific object, followed
// as the camera moves), numbers this run computed, and a time within the step with fades.
struct StepAnnotation {
    double x = 0.5, y = 0.5;        // window, viewport: a fraction of the anchor's width and height
    std::string text;
    std::string subtitle;           // title: the line beneath the title (REQ-CHAT-20261206-009)
    std::string anchor = "window";  // window | viewport | world
    std::string kind = "callout";   // annotationKinds()
    std::optional<Vec3> point;      // world: a coordinate (m) ...
    std::string object;             // ... or a scientific object of the scene (its centre; its bounds for a box)
    // arrow, leader: what it points at - [x, y] (fractions of the anchor), [x, y, z] (world, m) or an object's name.
    nlohmann::json to;
    double width = 0.0, height = 0.0;  // highlight: a rectangle (fractions of its anchor) or, in the world, a sphere of radius `width` (m)
    // value, quantity: a number this run computed - {step, pointer} into an earlier step's recorded result.
    nlohmann::json value;
    std::string unit;               // value, quantity: the number's unit, as stated
    int digits = 3;                 // value, quantity: significant digits shown
    std::vector<std::pair<std::string, std::string>> legend;  // legend: [colour (#rrggbb), label]
    std::string color;              // #rrggbb; empty: the overlay's own
    double at = 0.0, seconds = 0.0;      // when it shows within its step: from `at`, for `seconds` (0: until the step ends)
    double fadeIn = 0.0, fadeOut = 0.0;  // seconds
    // set (RES-DEMO-029): an annotation set, a reusable component, and its parameters; replaced by the set's
    // annotations when the sequence is expanded (DemoComponents), so a run never shows a `set` itself.
    std::string set;
    nlohmann::json with = nlohmann::json::object();
    bool timed() const { return at > 0.0 || seconds > 0.0 || fadeIn > 0.0 || fadeOut > 0.0; }
};
// callout (a numbered marker and its label), label (a text box), arrow, leader (a label with a line
// to what it names), highlight (a region), box (an object's bounding box), marker (a coordinate,
// with its coordinates), value (a number this run computed, with its unit), quantity (a physical
// quantity's name and unit, with its computed value when it has one), equation, legend, title (a title
// card over the picture: the title large, its subtitle beneath, on a band across the anchor); set (an
// annotation set of the reusable components, RES-DEMO-029).
const std::vector<std::string>& annotationKinds();
nlohmann::json toJson(const StepAnnotation& a);
Result<StepAnnotation> annotationFromJson(const nlohmann::json& j);

// When the presentation goes on after a step (RES-DEMO-025). auto (or empty): when its action is
// done (and its narration, when the narration sets the pace); fixed: the step is shown for at least
// `seconds`; presenter: the presenter advances it (an unattended run goes on); condition: when
// `until` holds (the vocabulary of `expect`), checked as the application changes; calculation:
// when every calculation running has finished. The step's time limit bounds every wait.
struct StepPace {
    std::string mode;
    double seconds = 0.0;
    nlohmann::json until = nlohmann::json::object();
    bool empty() const { return mode.empty() || mode == "auto"; }
};
const std::vector<std::string>& paceModes();  // auto, fixed, presenter, condition, calculation

// How the picture becomes the step's (RES-DEMO-025): a scene transition over `seconds`. dissolve:
// the picture as it was fades into the new one; fade: through a colour. Only the picture is
// blended: no data, layer or setting is interpolated, so what is shown at the end is exactly the
// step's own state.
struct StepTransition {
    std::string kind;              // "" (none), dissolve, fade
    double seconds = 0.0;
    std::string easing = "smooth";
    std::string color = "#000000";  // fade
    bool empty() const { return kind.empty() || seconds <= 0.0; }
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
    StepPace pace;                            // when the presentation goes on (RES-DEMO-025)
    StepTransition transition;                // how the picture becomes the step's (RES-DEMO-025)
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
    // The sequence's own camera bookmarks (RES-DEMO-024): added to the bundled and the user's, and
    // replacing one of theirs with the same id.
    std::vector<CameraBookmark> bookmarks;
    Status validate() const;
};

// The seven questions every demonstration answers (request section 31).
struct DemoStory {
    std::string problem, configure, calculate, meaning, inspect, value, assumptions;
};

// A numerical verification criterion (RES-DEMO-022): a number the run computed, read from the
// result a step recorded (`step`) or from a JSON file an export step wrote into the run folder
// (`file`), at a JSON pointer, and checked against a range. A demonstration whose criterion fails
// has failed: the presentation never covers a wrong number.
struct VerificationCriterion {
    std::string id, description;
    std::string step;     // the id of the step whose recorded result holds the number ...
    std::string file;     // ... or a plain file name in the run folder (written by an `export` step)
    std::string pointer;  // a JSON pointer to a number in it, e.g. "/modes/0/frequency"
    std::string unit;     // the number's unit, as stated (for the record; the range is in it)
    std::optional<double> min, max;
    Status validate(bool needsId = true) const;
};
nlohmann::json toJson(const VerificationCriterion& c);
Result<VerificationCriterion> criterionFromJson(const nlohmann::json& j);

struct VerificationResult {
    std::string id;
    bool passed = false;
    std::optional<double> value;
    std::string message;  // why it failed, or what was checked
};
// The criterion checked against the JSON it names (the step's result or the file's content).
VerificationResult evaluateCriterion(const VerificationCriterion& c, const nlohmann::json& source);
nlohmann::json toJson(const VerificationResult& r);

// What a recording of the demonstration is made with by default (RES-DEMO-022): a recording
// profile id (RES-DEMO-020), whether a presentation package is written. Command-line options and
// Demo Studio choices override it.
struct DemoExportConfig {
    std::string recordingProfile;
    bool package = false;
    bool empty() const { return recordingProfile.empty() && !package; }
};

// The physics capabilities a profile may declare it needs (the `run` kinds and the calculations of
// the other step actions); see docs/demos/DEMO_PROFILE_FORMAT.md.
const std::vector<std::string>& physicsCapabilities();
// The quantities each visualization domain shows (the `visualization` step and a profile's initial
// visualization): domain -> quantities.
const std::vector<std::pair<std::string, std::vector<std::string>>>& visualizationQuantities();
// A camera description (the `camera` step's parameters and a profile's initial camera) checked: a
// pose applied at once, or a shot of the camera choreography (RES-DEMO-024, validateCameraShot).
Status validateCameraParams(const nlohmann::json& p);
// A visualization step's parameters (domain, quantity, animate, grid, axes) checked.
Status validateVisualizationParams(const nlohmann::json& p);

// A dataset a demonstration uses (RES-DEMO-030; profile format version 2): the file (relative to the
// resource root) or, for data that is not a file, a description; where it comes from; and the terms
// it may be passed on under, which a demonstration package respects.
struct DatasetReference {
    std::string file;
    std::string description;
    std::string origin = "unstated";  // datasetOrigins()
    std::string source;               // how it was made or measured (instrument and date, generator, publication)
    std::string licence;              // its terms; empty: those of the resources it comes with
    bool redistributable = true;      // false: never put in a package without the explicit authorization
};
// measured, synthetic (generated, never a measurement), computed (by Resonant, recorded), supplied
// (given material, such as a recording), unstated (a version 1 profile did not say).
const std::vector<std::string>& datasetOrigins();
nlohmann::json toJson(const DatasetReference& d);

struct DemoProfile {
    std::string id, name, description, audience, domain;
    std::string profileVersion = "1";  // the demonstration's own revision (RES-DEMO-030)
    std::string status = "available";  // available | partial | planned
    std::string project;               // example project, relative to the resource root
    std::string workspace;             // initial workspace (panel)
    std::vector<std::string> requires_;  // capabilities ("python", workflow ids, actions)
    std::vector<DatasetReference> datasets;  // datasets used, with their origin and terms (version 1: `data`, texts)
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
    // The definition of the demonstration (RES-DEMO-022). `expected` above holds the expected
    // observations; `camera` and `visualization` are the initial view, applied after the first
    // `open-project` step (or before the first step when the sequence opens no project).
    std::string objective;                     // the scientific objective
    std::vector<std::string> learningObjectives;
    std::vector<std::string> capabilities;     // physics capabilities it needs (physicsCapabilities())
    nlohmann::json simulation = nlohmann::json::object();  // the initial simulation configuration, as described
    std::vector<std::string> geometry;         // the scene objects it shows
    std::vector<std::string> materials;        // the materials it uses
    double budgetSeconds = 0.0;                // an unattended run's time limit; 0: none
    std::vector<VerificationCriterion> verification;
    DemoExportConfig exportConfig;
    // The version of the profile format the file was written in, and what reading it through the
    // migrations changed (RES-DEMO-030); `migration.from == migration.to` when it was current.
    MigrationRecord migration;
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
    // Where its files are (the resource root, or an imported package's folder) and where it comes
    // from: "bundled" (the application's resources) or "imported" (a demonstration package, RES-DEMO-030).
    std::filesystem::path root;
    std::string origin = "bundled";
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
    std::vector<CameraBookmark> bookmarks;  // <root>/demos/cameras/bookmarks.json (RES-DEMO-024)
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
// A profile against its sequence (RES-DEMO-022): every capability a `run` (or another calculating
// action) of the sequence uses is declared when the profile declares capabilities; a criterion's
// step exists; a criterion's file is written by an `export` step.
Status checkDefinition(const DemoProfile& profile, const DemoSequence& sequence);
// The calculation a step runs, as a capability: a `run` step's kind, `workflow`, `python`,
// `experiment-data`, and `wave-experiment`, `electric-bell`, `resonant-pendulum`, `matter-fabricator` for the
// `prepare` of `animate`, `bell`, `pendulum` and `fabricator`. Empty: the step calculates nothing
// (REQ-CHAT-20261128-055).
std::string stepCalculation(const DemoStep& step);
// The actions of a presentation controller that calculates in the background and then plays: `animate`, `bell`,
// `pendulum` and `fabricator` (REQ-CHAT-20261130-019).
bool presentationAction(const std::string& action);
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
    nlohmann::json sounds = nlohmann::json::array();    // The operations the step performed (RES-DEMO-023): its primary kind, then annotation, text,
    // verification, screenshot and wait where it had them.
    std::vector<std::string> operations;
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
    // The demonstration's definition as it ran: objective, learning objectives, capabilities,
    // simulation, geometry, materials, budget, expected observations (RES-DEMO-022).
    nlohmann::json definition = nlohmann::json::object();
    nlohmann::json verification = nlohmann::json::array();  // each criterion's result (RES-DEMO-022)
    // How the run was executed and the states it went through, with their times (RES-DEMO-023).
    std::string mode;
    nlohmann::json states = nlohmann::json::array();
    nlohmann::json markers = nlohmann::json::array();   // recording markers: {name, step, seconds, frame}
    nlohmann::json failure = nlohmann::json::object();  // what failed, where, and the preserved context
    // The demonstration checked before it ran (RES-DEMO-028, DemoValidation): what was checked, the errors and warnings.
    nlohmann::json validation = nlohmann::json::object();
};
nlohmann::json toJson(const DemoRun& run);

std::string sha256OfFile(const std::filesystem::path& file);  // hex; empty when unreadable
std::string sha256OfText(const std::string& text);            // hex

}  // namespace resonant::demo
