// The Resonant Pendulum's presentation (Demonstration N; REQ-CHAT-20261128-053, RES-ADS-035,
// RES-ADS-036, ADR-000300): two pendulums on one steel torsion rod, calculated as one background
// job (coupling::computeResonantPendulum) and then shown in the viewport - the apparatus, its
// initial state, the release, the motion with the bobs' trajectories, the two modes and the beat,
// the energy moving through the rod, resonance under a drive, phase-space trajectories, damping
// and the dissipation ledger - with camera moves, a playback clock and a painted overlay of plots
// (angles against time, phase portraits, energies, the resonance curve) and tables.
//
// No physics is implemented here and no number is invented: the pendulums are drawn at the
// angles of the calculated runs (between stored samples by the cubic through their angles and
// rates), and every curve and value is read from the result. Nothing is drawn larger than it is.
#pragma once

#include "coupling/ResonantPendulum.h"
#include "render/CameraPath.h"
#include "render/Layers.h"
#include "simulation/Job.h"

#include <QElapsedTimer>
#include <QObject>
#include <QSize>
#include <QString>
#include <QTimer>

#include <memory>
#include <optional>
#include <string>
#include <vector>

class DocumentController;
class QPainter;
class ViewportWidget;
class ResonantPendulumJob;

class PendulumPresentationController : public QObject {
    Q_OBJECT
public:
    // The scenes, in the demonstration's order.
    enum class Scene { Geometry, Initial, Excitation, Motion, Coupled, Transfer, Resonance, Phase, Damping, Dissipation, Conclusion };

    struct Segment {
        double seconds = 1.0;                  // of playback
        std::string run;                       // the run whose time is played ("" : the current one)
        double from = 0.0, to = 0.0;           // simulated s of that run, or Hz along the resonance sweep
        bool sweep = false;                    // the resonance curve's cursor moves instead of the run's time
        std::optional<resonant::render::CameraPose> camera;  // eased to over the segment
    };

    PendulumPresentationController(DocumentController* document, ViewportWidget* viewport, QObject* parent = nullptr);
    ~PendulumPresentationController() override;

    // --- the apparatus and its calculation -------------------------------------------------
    bool hasApparatus() const { return apparatus_.has_value(); }
    const resonant::coupling::PendulumApparatus* apparatus() const { return apparatus_ ? &*apparatus_ : nullptr; }
    QString problem() const { return problem_; }
    // Starts the calculation in the background; true when it runs or the result is current.
    bool prepare();
    void cancel();
    bool isPreparing() const { return job_ != nullptr; }
    bool hasResult() const { return result_ != nullptr; }
    const resonant::coupling::ResonantPendulumResult* result() const { return result_.get(); }
    QString statusText() const { return status_; }

    // --- presentation ------------------------------------------------------------------------
    bool isActive() const { return active_; }
    void setActive(bool active);
    Scene scene() const { return scene_; }
    void setScene(Scene scene);
    static const char* sceneName(Scene scene);
    static std::optional<Scene> sceneOf(const std::string& name);
    const std::string& run() const { return run_; }
    // False for a run the result does not have.
    bool setRun(const std::string& id);
    double time() const { return time_; }
    void setTime(double seconds);
    double sweepHz() const { return sweepHz_; }
    // The bobs' drawn trajectories cover this many seconds before the time shown (0: none).
    double trailSeconds() const { return trailSeconds_; }
    void setTrailSeconds(double seconds) { trailSeconds_ = std::max(0.0, seconds); }

    // --- playback ----------------------------------------------------------------------------
    void playSegment(const Segment& segment);
    bool segmentActive() const { return segment_.has_value(); }
    void advance(double playbackSeconds);
    // While frame-locked (a recording on the frame clock, RES-DEMO-019) the playback does not follow its
    // timer: the recording's frame scheduler moves it with advance().
    void setFrameLocked(bool locked) { frameLocked_ = locked; }
    bool frameLocked() const { return frameLocked_; }
    // Plays segments this many times faster (tests, rehearsals); changes no result and no time shown.
    double segmentTimeScale() const { return segmentTimeScale_; }
    void setSegmentTimeScale(double scale) { segmentTimeScale_ = scale > 0.0 ? scale : 1.0; }

    // --- what is shown -----------------------------------------------------------------------
    // The pendulums' angles and rates drawn now (the shown run at the shown time; at rest before a result).
    resonant::coupling::PendulumState shownState() const;
    resonant::Vec3 pivot(int pendulum) const;
    resonant::Vec3 bobCentre(int pendulum) const;  // drawn now, world
    // A number of the result by key (coupling::pendulumQuantityKeys), SI units.
    std::optional<double> quantity(const std::string& key) const;
    nlohmann::json report() const;
    void paintOverlay(QPainter& painter, const QSize& size) const;

    // A Demo Studio `pendulum` step: {"op": "prepare" | "show" | "play" | "export" | "close", ...}.
    // `waits` is set when the step ends later (preparationFinished or segmentFinished).
    resonant::Status demoStep(const nlohmann::json& params, const QString& runDirectory, nlohmann::json& result, bool& waits);

signals:
    void changed();
    void frameChanged();
    // The calculation a step awaits is ready (or failed); emitted once per await.
    void preparationFinished(bool ok);
    void segmentFinished();

private:
    void reload();
    void onJobChanged(const resonant::JobInfo& info);
    void tick();
    void buildParts();
    void applyFrame();
    void setStatus(const QString& text);
    const resonant::coupling::PendulumRun* shownRun() const;
    size_t fingerprint() const;

    void paintHeader(QPainter& p, const QSize& size) const;
    void paintLabels(QPainter& p, const QSize& size) const;
    void paintPanels(QPainter& p, const QSize& size) const;

    DocumentController* document_;
    ViewportWidget* viewport_;
    std::optional<resonant::coupling::PendulumApparatus> apparatus_;
    resonant::MaterialLibrary materials_;
    QString problem_, status_;
    std::shared_ptr<const resonant::coupling::ResonantPendulumResult> result_;
    size_t resultFingerprint_ = 0;
    std::shared_ptr<ResonantPendulumJob> job_;
    resonant::Id jobId_;
    bool awaiting_ = false;

    bool active_ = false;
    Scene scene_ = Scene::Geometry;
    std::string run_ = "free";
    double time_ = 0.0, sweepHz_ = 0.0, trailSeconds_ = 2.5;
    std::optional<Segment> segment_;
    double segmentElapsed_ = 0.0;
    resonant::render::CameraPose segmentStart_;
    QTimer timer_;
    QElapsedTimer clockTimer_;
    bool frameLocked_ = false;
    double segmentTimeScale_ = 1.0;

    // The solids of the apparatus (sized from it once per result) and the viewport's saved look.
    struct Parts {
        std::shared_ptr<resonant::TriangleMesh> base, post, rod, clamp, arm, bob, damper, marker;
    } parts_;
    Eigen::Vector3f savedBackground_ = Eigen::Vector3f::Zero();
    bool savedGrid_ = true, savedAxes_ = true;
};
