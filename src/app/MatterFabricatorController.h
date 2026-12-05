// The application side of the Matter Fabricator Studio (REQ-CHAT-20261130-018, Prompt 40 stage 8; RES-VMF-053):
// the panel's access to MatterFabricatorService through the GUI's session (the experiments and target designs
// the project keeps, the plate's modes), a run of an experiment as a background job of the document
// (coupling::runMatterExperiment, cancellable), and the run shown in the main viewport. No second renderer:
// the run's datasets are registered in the application's visualization workspace and drawn by its layer
// stack (the particle and glyph layers among them), and the playback sets the workspace's time.
#pragma once

#include "coupling/MatterFabricator.h"
#include "foundation/Result.h"
#include "simulation/Job.h"

#include <QObject>
#include <QString>
#include <QTimer>

#include <nlohmann/json.hpp>

#include <chrono>
#include <memory>
#include <string>
#include <vector>

class DocumentController;
class VisualizationWorkspace;
class MatterRunJob;

class MatterFabricatorController : public QObject {
    Q_OBJECT
public:
    explicit MatterFabricatorController(DocumentController* document, QObject* parent = nullptr);
    ~MatterFabricatorController() override;

    void setVisualization(VisualizationWorkspace* workspace) { visualization_ = workspace; }
    VisualizationWorkspace* visualization() const { return visualization_; }

    // From the service (the GUI's session).
    nlohmann::json catalog() const;
    resonant::coupling::MatterFabricatorWorkspace workspace() const;
    resonant::Result<std::vector<double>> plateModes(const resonant::coupling::MatterExperiment& experiment, int count = 8) const;
    // Undoable changes of the project.
    resonant::Status setExperiment(const resonant::coupling::MatterExperiment& experiment);
    resonant::Status deleteExperiment(const std::string& id);
    resonant::Status setTarget(const resonant::coupling::TargetDesign& target);
    resonant::Status deleteTarget(const std::string& id);

    // A run in the background; false (and failed) when one is running or the job could not start.
    bool run(const resonant::coupling::MatterExperiment& experiment);
    void cancel();
    bool running() const { return static_cast<bool>(job_); }
    std::shared_ptr<const resonant::coupling::MatterRun> lastRun() const { return run_; }

    // The run shown in the viewport: its datasets registered, the Studio's earlier layers replaced by its
    // layers, the view framed on it, the time at its start.
    resonant::Status show(std::shared_ptr<const resonant::coupling::MatterRun> run);
    // A target design previewed in the viewport (its positions and tolerances), framed.
    resonant::Status preview(const resonant::coupling::TargetDesign& target);
    // The colour map of the run shows this scalar field of the run (its id).
    resonant::Status showField(const std::string& datasetId);
    // The presentation style (RES-VMF-053): "studio" (the run's own layers) or a visualization preset of the layer
    // stack - "engineering", "cinematic", "analytical" - built for the run's datasets; a preset replaces the stack and
    // states what it could not show (styleNotes). The data are the same in every style.
    resonant::Status setStyle(const std::string& style);
    const std::string& style() const { return style_; }
    const std::vector<std::string>& styleNotes() const { return styleNotes_; }
    // The layers the Studio added (ids), in drawing order.
    std::vector<std::string> layerIds() const { return layers_; }
    // Removes the Studio's layers from the viewport (the run stays the last one).
    void clearLayers();

    // Playback of the run's span: `seconds` of wall time from its start to its end (the simulated time is scaled).
    void play();
    void pause();
    bool playing() const { return timer_.isActive(); }
    void setPlaybackLength(double seconds);
    double playbackLength() const { return playbackSeconds_; }
    void setLoop(bool loop) { loop_ = loop; }
    // The simulated time shown (clamped to the span), as the frames' times count it.
    void seek(double time);
    double time() const { return time_; }
    // Advances the playback by `wallSeconds` of wall time (the timer's step; tests drive it deterministically).
    void advance(double wallSeconds);

signals:
    void modelChanged();
    void runStarted(const QString& experiment);
    void progress(double fraction, const QString& message);
    void runFinished(bool ok, const QString& message);
    void timeChanged(double time);
    void playingChanged(bool playing);
    void failed(const QString& message);

private:
    void onJobChanged(const resonant::JobInfo& info);
    resonant::Status addRunLayers();
    void tick();

    DocumentController* document_;
    VisualizationWorkspace* visualization_ = nullptr;
    std::shared_ptr<MatterRunJob> job_;
    resonant::Id jobId_;
    std::shared_ptr<const resonant::coupling::MatterRun> run_;
    std::vector<std::string> layers_, datasets_;
    std::string style_ = "studio";
    std::vector<std::string> styleNotes_;
    QTimer timer_;
    std::chrono::steady_clock::time_point lastTick_;
    double time_ = 0.0;
    double playbackSeconds_ = 10.0;
    bool loop_ = true;
};
