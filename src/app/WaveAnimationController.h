// The animated presentation of a wave experiment (RES-LWE-001..012): runs the
// configurations of the project's experiment through the full-wave solver as
// background jobs, keeps their results, and plays their recorded time steps
// in the viewport - as a volume with the material the wave travels through,
// as slices, one configuration or two side by side - with a playback clock,
// camera moves, an instrument overlay and the measured comparison.
//
// No physics is implemented here and no field is invented: every frame shows
// one snapshot the solver recorded (the latest one not after the playback
// clock's simulated time; snapshots are never blended in time), the material
// is the solver's own material map, and every number comes from the run's
// records (fdtd::transientMetrics, probe traces, the energy trace).
//
// Three times are kept apart: simulated time (seconds of the physical
// experiment), playback time (seconds of presentation; the rate between the
// two is a display choice) and the wall-clock time the solver took. While a
// demonstration is recorded, playback time is the video's time: each captured
// frame advances the presentation by the time since the previous one.
//
// Calculations run ahead of the presentation (the configuration shown first is
// calculated first, a demonstration can start them and wait later), and a
// completed result is kept in a cache of the session keyed by everything it
// depends on. Every result says where it comes from: computed in this run, or
// loaded from a cached computation of the same configuration.
#pragma once

#include "fdtd/WaveExperiment.h"
#include "render/CameraPath.h"
#include "render/VolumeLayer.h"

#include <QElapsedTimer>
#include <QObject>
#include <QSize>
#include <QString>
#include <QTimer>

#include <memory>
#include <optional>
#include <vector>

class DocumentController;
class QPainter;
class ViewportWidget;
class WaveRunJob;

class WaveAnimationController : public QObject {
    Q_OBJECT
public:
    enum class Mode { Cinematic, Engineering, Analytical };
    // What the colours show. Never one quantity labelled as another:
    // the instantaneous pressure is the solver's snapshot, the peak pressure
    // each cell's largest |p| during the run, the exposure its integral of p^2 dt.
    enum class Quantity { InstantaneousPressure, PeakPressure, Exposure };
    enum class Layout { Single, SideBySide };

    struct Event {
        std::string label;      // what the stage is called
        std::string object;     // the probe it was read from ("" for the source)
        std::string key;        // "arrival:<object id>" or "target-peak"
        double time = 0.0;      // s, simulated
    };

    // Where a slot's result comes from (shown with it, in the report and in a demonstration's manifest).
    struct Origin {
        bool cached = false;        // loaded from the session's cache instead of calculated now
        std::string key;            // the cache key (SHA-256 of what the result depends on, hex)
        std::string computedAtUtc;  // when the solver produced it
        double solverSeconds = 0.0;
        std::string backend;
    };

    struct Slot {
        resonant::fdtd::WaveConfiguration configuration;
        std::shared_ptr<const resonant::fdtd::FdtdResult> result;  // the last valid result; null before the first run
        resonant::fdtd::TransientMetrics metrics;
        bool stale = false;        // the project changed since the result was calculated
        size_t fingerprint = 0;    // of what the result was calculated from
        double frequencyScale = 1.0;
        double frequencyHz = 0.0, amplitudePa = 0.0;
        std::vector<resonant::fdtd::CellMaterial> materials;
        std::shared_ptr<const std::vector<std::uint8_t>> levels;  // the material map as display levels
        double levelContrast = 0.0;  // the largest contrast the levels were scaled to
        std::vector<Event> events;
        int targetProbe = -1;
        Origin origin;
    };

    // One piece of a presentation: `seconds` of playback during which the
    // simulated time runs from simFrom to simTo (equal: the field stands
    // still) and the camera eases from where it is to `camera` (when given
    // and choreography is on).
    struct Segment {
        double seconds = 1.0;
        double simFrom = 0.0, simTo = 0.0;  // s
        std::optional<resonant::render::CameraPose> camera;
    };

    WaveAnimationController(DocumentController* document, ViewportWidget* viewport, QObject* parent = nullptr);
    ~WaveAnimationController() override;

    // --- the experiment ---------------------------------------------------------
    bool hasExperiment() const { return experiment_.has_value(); }
    const resonant::fdtd::WaveExperiment* experiment() const { return experiment_ ? &*experiment_ : nullptr; }
    QString experimentProblem() const { return experimentProblem_; }
    const std::vector<Slot>& entries() const { return slots_; }
    int slotOf(const std::string& idOrRole) const;

    // --- calculation --------------------------------------------------------------
    // The frequency scale of the next calculation (1 = the experiment as defined).
    double frequencyScale() const { return frequencyScale_; }
    void setFrequencyScale(double scale);
    // Where the next calculation runs: "project", "cpu", "cuda" or "fastest" (fdtd::WaveRunOptions::backend).
    QString backend() const { return backend_; }
    void setBackend(const QString& backend);
    // Starts the calculation of every configuration without a current result,
    // one after the other, as background jobs, the configuration shown first
    // ahead of the others. A configuration whose exact key is in the session's
    // cache is adopted from it at once (unless the cache is off). False (with
    // statusText) when nothing could be started; true also when everything is
    // current already.
    bool prepare();
    void cancel();
    bool isPreparing() const { return pending_ != nullptr || !queue_.empty(); }
    // Every configuration has a result calculated from the project as it is now.
    bool isCurrent() const;
    bool hasResults() const;
    double progress() const { return progress_; }
    QString statusText() const { return status_; }
    // The plan of the first configuration that would run (cells, steps, memory, time), for the preparation screen.
    QString planText() const;
    // Whether a slot has a result calculated from the project as it is now.
    bool isReady(int slot) const;
    // "computed in this run, <when>, in <s> s on <backend>" or "loaded from a cached computation of the same configuration
    // (key ...), computed <when> ..."; brief: without when, how long and where. Empty without a result.
    QString originText(int slot, bool brief = false) const;
    // Every configuration's origin, by configuration id (for a demonstration step's record).
    nlohmann::json origins() const;

    // --- the session's result cache -------------------------------------------------
    // What a result of a configuration depends on, as a key: the project with the configuration applied (without its
    // name and modification time), the frequency scale, the requested backend, the application's version and build.
    std::string cacheKey(const resonant::fdtd::WaveConfiguration& configuration) const;
    bool cacheEnabled() const { return cacheEnabled_; }
    void setCacheEnabled(bool on) { cacheEnabled_ = on; }
    int cachedResultCount() const { return static_cast<int>(cache_.size()); }
    void clearResultCache() { cache_.clear(); }
    static constexpr int kCacheCapacity = 4;

    // Undoable changes of the experiment's physical parameters; results become stale.
    resonant::Status setSourceFrequency(double hertz);
    resonant::Status setSourceAmplitude(double pascalAtOneMetre);
    resonant::Status setTargetPosition(const resonant::Vec3& position);
    double sourceFrequency() const;
    double sourceAmplitude() const;
    resonant::Vec3 targetPosition() const;

    // --- presentation ---------------------------------------------------------------
    bool isActive() const { return active_; }
    void setActive(bool active);
    Mode mode() const { return mode_; }
    void setMode(Mode mode);
    Quantity quantity() const { return quantity_; }
    void setQuantity(Quantity quantity);
    Layout layout() const { return layout_; }
    void setLayout(Layout layout);
    int shownSlot() const { return shown_; }       // the configuration shown in the single layout
    void setShownSlot(int slot);
    double materialOpacity() const { return materialOpacity_; }
    void setMaterialOpacity(double opacity);       // 0 hides the material
    bool fieldVisible() const { return fieldVisible_; }
    void setFieldVisible(bool visible);            // false: the material alone
    bool cutAway() const { return cutAway_; }
    void setCutAway(bool cut);                     // removes the near half, to look inside
    bool crossSection() const { return crossSection_; }
    void setCrossSection(bool on);                 // the slice through the axis
    bool choreography() const { return choreography_; }
    void setChoreography(bool on) { choreography_ = on; emit changed(); }
    double colourScale() const { return scale_; }  // Pa (or Pa^2 s), the end of the colour scale
    resonant::Vec3 inspectionPoint() const { return inspection_; }
    void setInspectionPoint(const resonant::Vec3& point);
    bool inspectionVisible() const { return inspectionVisible_; }
    void setInspectionVisible(bool on);
    // The instantaneous pressure at the inspection point in the shown snapshot
    // of a slot (display resolution, nearest sample), and its peak pressure (simulation resolution).
    std::optional<double> inspectedPressure(int slot) const;
    std::optional<double> inspectedPeak(int slot) const;

    // --- playback ---------------------------------------------------------------------
    double duration() const;                       // s, simulated
    double simulationTime() const { return simTime_; }
    void setSimulationTime(double seconds);
    int snapshotIndex(int slot) const;             // of the snapshot shown for a slot, -1 without
    int snapshotCount() const;
    bool isPlaying() const { return playing_; }
    void play();
    void pause();
    void restart();
    void step(int snapshots);                      // +1 / -1: to the next / previous recorded instant
    // Simulated seconds per second of playback at speed 1 (the whole run in about twenty seconds).
    double nominalRate() const;
    // The simulated seconds one second of playback shows at this moment: a segment's span over its playback
    // duration (the tempo included), in free play the nominal rate times the speed; 0 while the simulated time
    // stands still (paused, or only the camera moves). Negative when a segment plays backwards.
    double playbackRate() const;
    // The overlay's playback line: the true rate, with the slow-motion factor against real time.
    QString playbackText() const;
    double speed() const { return speed_; }
    void setSpeed(double factor);
    void playSegment(const Segment& segment);
    bool segmentActive() const { return segment_.has_value(); }
    // While frame-locked (a recording) the clock does not run by itself: it moves
    // only when told, with advance() by the playback time given, or with
    // advanceToFrame() by the wall-clock time since the previous frame (or since
    // the segment began), which is how long the video holds that frame.
    void setFrameLocked(bool locked);
    bool frameLocked() const { return frameLocked_; }
    void advance(double playbackSeconds);
    void advanceToFrame();
    // Plays the segments of a demonstration this many times faster (1 = as written): the demonstration's
    // tempo. It changes no result and no simulated time shown; the playback line states the rate it gives.
    double segmentTimeScale() const { return segmentTimeScale_; }
    void setSegmentTimeScale(double scale) { segmentTimeScale_ = scale > 0.0 ? scale : 1.0; }
    // Samples along the volume's longest ray: visual quality only (a recording's rendering quality,
    // RES-DEMO-020). 260 on screen.
    int raySamples() const { return raySamples_; }
    void setRaySamples(int samples);

    // --- records ------------------------------------------------------------------------
    // The simulated time of an event of the engineered configuration (else of the first one calculated):
    // "start", "end", "target-peak" or "arrival:<probe object id>"; empty when it is not known.
    std::optional<double> eventTime(const std::string& key) const;
    // The stage the simulated time has reached, from the shown slot's events.
    QString stageText() const;
    // The experiment, its numerical conditions, each configuration's metrics, events and cost, the comparison and the display.
    nlohmann::json report() const;
    void paintOverlay(QPainter& painter, const QSize& size) const;

    // A Demo Studio `animate` step. `waits` is set when the step ends later, with segmentFinished() or preparationFinished().
    resonant::Status demoStep(const nlohmann::json& params, const QString& runDirectory, nlohmann::json& result, bool& waits);

signals:
    void changed();                 // options, results or staleness
    void frameChanged();            // the simulated time or what is drawn
    void statusChanged();
    void preparationFinished(bool ok);
    void segmentFinished();
    void awaitFinished(bool ok);    // the configurations a demonstration's `await` named have results (or the calculation ended without them)

private:
    void reload();
    void refreshStaleness();
    size_t fingerprintOf(const resonant::fdtd::WaveConfiguration& configuration) const;
    void startNext();
    void onJobChanged(const resonant::JobInfo& info);
    void adopt(int slot, const WaveRunJob& job);
    bool adoptCached(int slot);
    void remember(int slot);
    void relevel();
    void checkAwait(bool calculationEnded, bool ok);
    std::vector<int> awaitedSlots(const nlohmann::json& configurations, std::string& unknown) const;
    nlohmann::json originJson(int slot) const;
    void tick();
    void restartClock();  // the playback clock from now, the previous recorded frame now too
    void applyFrame();
    void applyPresentation();
    void updateScale();
    std::vector<int> displayedSlots() const;
    resonant::Vec3 offsetOf(int slot) const;
    void setStatus(const QString& text);

    DocumentController* document_;
    ViewportWidget* viewport_;
    std::optional<resonant::fdtd::WaveExperiment> experiment_;
    QString experimentProblem_;
    std::vector<Slot> slots_;

    double frequencyScale_ = 1.0;
    QString backend_ = QStringLiteral("project");
    resonant::fdtd::WaveRunOptions runOptions() const { return {frequencyScale_, backend_.toStdString()}; }
    std::vector<int> queue_;
    std::shared_ptr<WaveRunJob> pending_;
    resonant::Id pendingId_;
    int pendingSlot_ = -1;
    Slot pendingInfo_;
    double progress_ = 0.0;
    QString status_;
    bool cancelling_ = false;
    bool cacheEnabled_ = true;
    // The session's results: newest last, at most kCacheCapacity.
    struct CacheEntry {
        std::string key;
        Slot slot;  // the result with everything derived from it, and its origin
    };
    std::vector<CacheEntry> cache_;
    std::vector<int> awaited_;  // the slots a demonstration's `await` waits for (empty: none)
    bool awaiting_ = false;

    bool active_ = false;
    Mode mode_ = Mode::Cinematic;
    Quantity quantity_ = Quantity::InstantaneousPressure;
    Layout layout_ = Layout::Single;
    int shown_ = 0;
    double materialOpacity_ = 0.35;
    bool fieldVisible_ = true;
    bool cutAway_ = false;
    bool crossSection_ = false;
    bool choreography_ = true;
    double scale_ = 1.0;
    resonant::Vec3 inspection_ = resonant::Vec3::Zero();
    bool inspectionVisible_ = false;
    Eigen::Vector3f savedBackground_ = Eigen::Vector3f(0.13f, 0.14f, 0.16f);
    bool savedGrid_ = true, savedAxes_ = true;

    double simTime_ = 0.0;
    double speed_ = 1.0;
    bool playing_ = false;
    bool frameLocked_ = false;
    int raySamples_ = 260;
    std::optional<Segment> segment_;
    double segmentElapsed_ = 0.0;
    double segmentTimeScale_ = 1.0;
    resonant::render::CameraPose segmentStart_;
    QTimer timer_;
    QElapsedTimer clock_;
    // When the previous recorded frame read clock_ (nanoseconds since its restart). Each frame is measured from
    // it, so the frames' times add up to the recording's wall-clock time with nothing lost between frames.
    qint64 frameMark_ = 0;
    QTimer staleTimer_;
    // Playback statistics (frames drawn while playing, for the report).
    quint64 playFrames_ = 0;
    double playSeconds_ = 0.0;
    quint64 lastFrameCount_ = 0;
};
