// Demo W's presentation of the Matter Fabricator Studio (REQ-CHAT-20261130-019, RES-VMF-057): the `fabricator`
// action of Demo Studio. It runs the open project's Studio experiments in the background - one job, the experiments
// side by side, each available as soon as it has finished - shows a run through the Studio's controller (its datasets
// and layers in the one layer stack the viewport draws, a style, the colour map's field, a time) with a panel in the
// viewport of the run's own quantities, the time with its program phase and what the model does not calculate, and
// plays a part of the run's span with an optional camera move, following the recording's frames when a video is
// recorded. It calculates nothing itself: every number it draws is a run's (coupling::runMatterExperiment).
#pragma once

#include "coupling/MatterFabricator.h"
#include "foundation/Result.h"
#include "render/CameraPath.h"
#include "simulation/Job.h"

#include <QElapsedTimer>
#include <QObject>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTimer>

#include <nlohmann/json.hpp>

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class DocumentController;
class FabricatorPrepareJob;
class MatterFabricatorController;
class QPainter;
class ViewportWidget;

class FabricatorPresentationController : public QObject {
    Q_OBJECT
public:
    FabricatorPresentationController(DocumentController* document, MatterFabricatorController* studio, ViewportWidget* viewport,
                                     QObject* parent = nullptr);
    ~FabricatorPresentationController() override;

    // A demonstration step (docs/demos/DEMO_SEQUENCE_FORMAT.md, `fabricator`): op
    //   prepare {experiments: [ids] (default: every experiment of the project)} - starts the runs, returns at once;
    //   await {experiment (default: all)} - waits until the run (or every run) has finished;
    //   show {experiment, style, field, time, camera, title, subtitle, quantities, notCalculated, panel} - waits for the run
    //        if needed and shows it; time: simulated seconds, "start", "end" or a program phase (its start);
    //   play {from, to, seconds, camera, title, subtitle} - plays the shown run from one time to another (seconds, "start", "end" or a
    //        phase: from its start, to its end) over `seconds` of playback;
    //   camera {yaw, pitch (degrees), distance (m), target [x, y, z] (m), zoom (the run's framing distance / zoom),
    //          at [x, y] (where the target appears, as fractions of the viewport from its top left)};
    //   hide [names] (show and play): the run's layers not drawn, by the last part of their id; the others are drawn.
    //   close - removes the Studio's layers and the panel.
    // `waits`: the step ends when finished() is emitted; lastResult() then holds what it showed.
    resonant::Status demoStep(const nlohmann::json& params, nlohmann::json& result, bool& waits);
    // A step shown again (Back): a show without waiting, the time of its end for a play.
    resonant::Status showAgain(const nlohmann::json& params);
    const nlohmann::json& lastResult() const { return lastResult_; }
    void cancel();
    void close();

    bool preparing() const { return static_cast<bool>(job_); }
    std::shared_ptr<const resonant::coupling::MatterRun> runOf(const std::string& experiment) const;
    std::string failureOf(const std::string& experiment) const;
    const std::string& shown() const { return shown_; }
    bool active() const { return active_; }
    // The panel's rows ("label  value"), its heading and the time row, as drawn (tests read them).
    QStringList panelRows() const;
    QString panelHeading() const;
    QString timeRow() const;
    double time() const;

    // Playback: the timer, or the recording's frames (setFrameLocked) through advance().
    bool segmentActive() const { return segment_.has_value(); }
    void advance(double playbackSeconds);
    void setFrameLocked(bool locked) { frameLocked_ = locked; }
    // The documented playback hook of the demonstrations (RESONANT_WAVE_PLAYBACK_SCALE): segments played faster.
    double segmentTimeScale() const { return segmentTimeScale_; }

signals:
    void finished(bool ok, const QString& message);  // the step that waited has ended
    void runReady(const QString& experiment, bool ok);

private:
    struct Segment {
        double from = 0.0, to = 0.0, seconds = 0.0;
        std::optional<resonant::render::CameraPose> camera;
    };
    enum class Waiting { None, Run, All, Segment };

    resonant::Status prepare(std::vector<std::string> ids);
    resonant::Status show(const nlohmann::json& params, nlohmann::json& result);
    resonant::Status play(const nlohmann::json& params, nlohmann::json& result, bool& waits);
    resonant::Result<double> timeOf(const nlohmann::json& value, bool end) const;
    resonant::Status hideLayers(const nlohmann::json& params);
    double aspect() const;
    std::shared_ptr<const resonant::coupling::MatterRun> shownRun() const;
    nlohmann::json quantitiesOf(const resonant::coupling::MatterRun& run) const;
    void onJobChanged(const resonant::JobInfo& info);
    void collect();
    void settle();
    void finishWait(bool ok, const QString& message);
    void tick();
    void setActive(bool active);
    void paintOverlay(QPainter& painter, const QSize& size) const;

    DocumentController* document_;
    MatterFabricatorController* studio_;
    ViewportWidget* viewport_;
    std::shared_ptr<FabricatorPrepareJob> job_;
    resonant::Id jobId_;
    std::map<std::string, std::shared_ptr<const resonant::coupling::MatterRun>> runs_;
    std::map<std::string, std::string> failures_;
    std::vector<std::string> requested_;
    // A step that waits.
    Waiting waiting_ = Waiting::None;
    std::string waitFor_;
    nlohmann::json pendingShow_;
    nlohmann::json lastResult_ = nlohmann::json::object();
    // The scene.
    bool active_ = false;
    std::string shown_;
    QString title_, subtitle_;
    nlohmann::json panel_ = nlohmann::json::array();  // the quantities the panel shows: names, or {name, label, percent}
    bool notCalculated_ = true;
    bool showPanel_ = true;  // false: the heading alone (the closing message)
    std::optional<Segment> segment_;
    double segmentElapsed_ = 0.0;
    resonant::render::CameraPose segmentStart_;
    resonant::render::CameraPose framed_;  // the shown run's framing (zooms are relative to it)
    QTimer timer_;
    QElapsedTimer clock_;
    bool frameLocked_ = false;
    double segmentTimeScale_ = 1.0;
};
