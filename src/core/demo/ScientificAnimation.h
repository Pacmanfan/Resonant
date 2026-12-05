// Scientific animation (RES-DEMO-027, REQ-CHAT-20261128-039, ADR-000309): animation explicitly
// connected to simulation data, on one simulation clock.
//
// - Three kinds, never confused. A transient animation plays simulated time through data computed
//   (or recorded) in time. A frequency-domain animation advances the phase of a time-harmonic
//   (steady-state) solution and shows Re{X e^{j(omega t - reference)}}: a reconstruction, stated as
//   such. A modal animation moves a mode shape through its phase at its natural frequency: its
//   amplitude is arbitrary and it is not a response in time.
// - What a dataset is decides what it can be played as (temporalNature): a series computed in time
//   is a transient; a series made from phasors is a reconstruction and is refused by a transient
//   animation; harmonic phasors and mode shapes are animated by their phase.
// - One clock: a reading at a moment of playback gives the simulated time (or the time within the
//   period that the phase stands for), the phase and the mode. Every participant - the visualization
//   workspace's layers (fields, volumes, vectors, particles), the structure's deformation, the
//   acoustic field view, a graph with a cursor - is set from the same reading and read back; a
//   participant that shows another time or phase is a problem, never silently tolerated.
//
// Data and pure functions; the application plays a plan on the wall clock or frame by frame on the
// frame clock (SimulationAnimator, DemoController's `playback` step).
#pragma once

#include "foundation/Result.h"
#include "foundation/Types.h"
#include "visualization/DataMetadata.h"
#include "visualization/VisualizationScene.h"

#include <nlohmann/json.hpp>

#include <complex>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace resonant::demo {

enum class AnimationKind { Transient, Harmonic, Modal };
std::string_view toString(AnimationKind kind);
std::optional<AnimationKind> animationKindFromString(std::string_view text);

// What a dataset's time dependence is, which decides how it may be animated and what is said with it.
enum class TemporalNature {
    Static,         // one state, no time dependence
    Transient,      // frames at instants computed (or recorded) in time: an actual transient
    Reconstructed,  // frames made from a harmonic solution, Re{X e^{j omega t}} at instants: not a transient
    Harmonic,       // complex phasors at one frequency: a steady-state solution
    Modal           // a mode shape at its natural frequency: arbitrary amplitude, not a response
};
std::string_view toString(TemporalNature nature);
// From the dataset's own statements: its time kind, how its times are counted and its derivation
// (a series made from phasors), its quantity and meaning (a mode).
TemporalNature temporalNature(const visualization::Metadata& metadata);
// The sentence an animation of such data carries.
std::string natureStatement(TemporalNature nature);

struct AnimatedMode {
    int number = 0;            // 1-based, as the modal result numbers its modes
    double frequencyHz = 0.0;  // its natural frequency (from the data)
};

// An animation's plan: what the clock reads at every moment of playback.
struct AnimationPlan {
    AnimationKind kind = AnimationKind::Transient;
    // Transient: simulated time from `from` to `to` at `rate` simulated seconds per second of playback
    // (or over `seconds` of playback). `from`/`to` not given: the range every driven series covers.
    std::optional<double> from, to;
    double rate = 0.0;
    double seconds = 0.0;
    // Harmonic and modal: the phase (omega t) starts at `phase` and advances `cyclesPerSecond` periods
    // per second of playback for `cycles` periods (per mode); what is drawn is the data at
    // omega t - phaseReference.
    double frequencyHz = 0.0;      // harmonic: the frequency selected (0: the data's)
    double phase = 0.0;            // rad, the phase selection
    double phaseReference = 0.0;   // rad
    std::string referenceLabel = "omega t = 0 of the solution's own phase convention";
    // A reference taken from the data: the phase of `referenceDataset` (default: `dataset`) at this
    // point becomes the reference, so the point's value peaks at omega t = 0 (resolved by the application).
    std::optional<Vec3> referencePoint;
    std::string referenceDataset;
    double cyclesPerSecond = 0.5;  // the animation speed
    double cycles = 1.0;           // the cycle count
    double amplitudeScale = 1.0;   // the drawn amplitude relative to the computed one (colour range, deformation)
    std::vector<AnimatedMode> modes;  // modal: shown one after the other, `cycles` periods each
    int result = -1;                  // the structural result the mechanics view shows and the clock drives (-1: the one shown)
    std::string dataset;              // harmonic and modal: the workspace dataset that names the frequency or the mode

    double playbackSeconds() const;
    // Complete (the transient range and rate, the frequency, the modes' frequencies known) and consistent.
    Status validate() const;
    nlohmann::json toJson() const;
};

struct ClockReading {
    double playback = 0.0;     // s of playback since the animation began
    // Transient: the simulated time. Harmonic and modal: the time within one period that the drawn
    // phase stands for, (omega t - reference) / omega - a reconstruction, not a simulated instant.
    double time = 0.0;
    double phase = 0.0;        // omega t, wrapped to [0, 2 pi)
    double applied = 0.0;      // the phase applied to the data: omega t - reference, wrapped to [0, 2 pi)
    double cycle = 0.0;        // periods played (of the current mode)
    int mode = -1;             // modal: the index in plan.modes
    double frequencyHz = 0.0;  // harmonic and modal: the frequency shown
    std::string headline;      // "Transient simulation", "Time-harmonic solution at 1 kHz", "Mode 2 of 3"
    std::string statement;     // the clock in words: "t = 1.250 ms (simulated)", "omega t = 90 deg (reconstructed)"
    nlohmann::json toJson() const;
};
// The clock at `playback` seconds (clamped to the animation's length).
ClockReading readClock(const AnimationPlan& plan, double playback);

// The `playback` step's parameters (RES-DEMO-027), checked before a run.
Status validatePlayback(const nlohmann::json& params);
// The plan a step asks for. What only the data know (the transient range, the frequency, the modes'
// frequencies) is completed by the application before the plan is validated and played.
Result<AnimationPlan> playbackPlanFromJson(const nlohmann::json& params);

// --- the visualization workspace's layers on the clock -----------------------------------------

enum class LayerDriveMode { SceneTime, Phase, Held };
std::string_view toString(LayerDriveMode mode);

struct LayerDrive {
    std::string layer, dataset;
    TemporalNature nature = TemporalNature::Static;
    LayerDriveMode mode = LayerDriveMode::Held;
    bool particles = false;
    double frequencyHz = 0.0;        // harmonic and modal data
    double period = 0.0;             // a reconstructed series: the period its frames cover (s)
    double first = 0.0, last = 0.0;  // a series: its first and last frame times
    double amplitude = 0.0;          // harmonic and modal data shown as instantaneous values: the largest |X|
    std::string note;                // why it is held
};

struct LayerDrives {
    std::vector<LayerDrive> layers;     // every visible layer, in stack order
    std::vector<std::string> problems;  // what would show something else than the clock
    bool setsSceneTime = false;
    bool hasRange = false;              // transient: the range every driven series covers
    double first = 0.0, last = 0.0;
    std::vector<double> frequencies;    // harmonic and modal data shown as instantaneous values
};

// How the clock drives each visible layer:
// - transient: a layer following the scene's time on a series computed in time follows the clock; a
//   reconstructed series is refused (it would present a harmonic solution as a transient); harmonic,
//   modal and static data are held;
// - harmonic: a layer showing the instantaneous value of harmonic data takes the phase (data at another
//   frequency are refused); a reconstructed series at that frequency follows the scene's time set to
//   the time the phase stands for, and then a series computed in time on the scene's time is refused;
// - modal: a layer showing the instantaneous value of a mode at the current mode's frequency takes the
//   phase; other data are held.
LayerDrives planLayerDrives(const AnimationPlan& plan, const visualization::LayerStack& stack, const visualization::DatasetRegistry& registry);
// The scene's time at a reading, when the clock sets it.
std::optional<double> sceneTimeAt(const LayerDrives& drives, const ClockReading& reading);
// The layers the reading changes (their phase; a fixed colour range of +-amplitude / amplitudeScale so
// the colours mean the same at every phase), in stack order.
std::vector<visualization::Layer> drivenLayers(const LayerDrives& drives, const ClockReading& reading, const AnimationPlan& plan,
                                               const visualization::LayerStack& stack);

// What a participant shows at one reading, and whether it agrees with the clock.
struct ParticipantReading {
    std::string id;        // "layer:<id>", "structure", "acoustic-field", "graph"
    std::string kind;      // field, particles, deformation, graph
    std::string nature;    // toString(TemporalNature)
    std::string drive;     // time, phase, held
    double time = 0.0;     // the time it shows (a series: its frame's time; a graph: its cursor)
    double phase = 0.0;    // the phase it shows (rad)
    long long frame = -1;  // a series' frame, a structure's item
    double value = std::numeric_limits<double>::quiet_NaN();  // a graph's value at its cursor
    bool agrees = true;
    std::string problem;
    nlohmann::json toJson() const;
};

struct ClockSample {
    ClockReading clock;
    std::vector<ParticipantReading> participants;
    bool ok() const;
    nlohmann::json toJson() const;
};

// The driven layers read back from the stack and the registry at the scene's time: a series' frame at
// or before the time (and the time within its frames), a phase equal to the applied phase.
std::vector<ParticipantReading> readLayers(const LayerDrives& drives, const ClockReading& reading, double sceneTime,
                                           const visualization::LayerStack& stack, const visualization::DatasetRegistry& registry);

// --- a graph on the clock ----------------------------------------------------------------------

struct ClockGraph {
    std::string dataset, quantity, unit;
    Vec3 point = Vec3::Zero();
    int component = 0;
    bool phaseAxis = false;          // x is the applied phase (deg) of harmonic or modal data; else the time (s)
    std::vector<double> x, y;        // the curve
    std::complex<double> phasor;     // harmonic or modal data: the value X at the point
    std::string note;                // what the curve is
};
// A series: the value (a component, or the magnitude of a vector) at the point at every frame. Harmonic
// or mode data: Re{X e^{j theta}} at the point over one period of the applied phase theta.
Result<ClockGraph> clockGraph(const visualization::FieldDataset& dataset, const Vec3& point, int component);
// The graph's cursor (s, or deg of applied phase) and the value under it at a reading.
std::pair<double, double> graphCursor(const ClockGraph& graph, const ClockReading& reading);

}  // namespace resonant::demo
