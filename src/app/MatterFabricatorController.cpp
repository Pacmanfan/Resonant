#include "MatterFabricatorController.h"

#include "DocumentController.h"
#include "ViewportWidget.h"
#include "VisualizationWorkspace.h"

#include "foundation/Units.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"
#include "services/Services.h"

#include <algorithm>
#include <mutex>

using nlohmann::json;
using resonant::Result;
using resonant::Status;
namespace coupling = resonant::coupling;

// --- the run as a background job ---------------------------------------------------------------------

class MatterRunJob final : public resonant::Job {
public:
    MatterRunJob(coupling::MatterExperiment experiment, coupling::MatterFabricatorWorkspace workspace, std::shared_ptr<const resonant::Project> project)
        : experiment_(std::move(experiment)), workspace_(std::move(workspace)), project_(std::move(project))
    {
    }
    std::string name() const override { return "Matter Fabricator: " + experiment_.name; }
    // The plate's, the bowl's and the assembly's long parts ask the job whether to stop.
    resonant::JobEnd run(resonant::JobContext& context) override
    {
        context.reportProgress(0.0, experiment_.name);
        auto r = coupling::runMatterExperiment(experiment_, workspace_, project_.get(), &context);
        if (context.cancelRequested())
            return resonant::JobEnd::cancelled();
        if (!r)
            return resonant::JobEnd::failed(r.message());
        {
            std::lock_guard lock(mutex_);
            result_ = std::make_shared<const coupling::MatterRun>(r.take());
        }
        context.reportProgress(1.0, "done");
        return resonant::JobEnd::completed("calculated in " + std::to_string(result_->seconds) + " s");
    }
    std::shared_ptr<const coupling::MatterRun> result() const
    {
        std::lock_guard lock(mutex_);
        return result_;
    }
    const coupling::MatterExperiment& experiment() const { return experiment_; }

private:
    coupling::MatterExperiment experiment_;
    coupling::MatterFabricatorWorkspace workspace_;
    std::shared_ptr<const resonant::Project> project_;  // a copy: the materials the experiment names
    mutable std::mutex mutex_;
    std::shared_ptr<const coupling::MatterRun> result_;
};

// --- the controller ---------------------------------------------------------------------------------------

MatterFabricatorController::MatterFabricatorController(DocumentController* document, QObject* parent) : QObject(parent), document_(document)
{
    connect(document_, &DocumentController::projectReplaced, this, &MatterFabricatorController::modelChanged);
    connect(document_, &DocumentController::documentStateChanged, this, &MatterFabricatorController::modelChanged);
    connect(document_, &DocumentController::materialsChanged, this, &MatterFabricatorController::modelChanged);
    connect(document_, &DocumentController::jobChanged, this, &MatterFabricatorController::onJobChanged);
    timer_.setInterval(33);
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, &MatterFabricatorController::tick);
}

MatterFabricatorController::~MatterFabricatorController() = default;

json MatterFabricatorController::catalog() const
{
    auto c = document_->services().matterFabricator.catalog(DocumentController::guiContext());
    return c ? c.value() : json::object();
}

coupling::MatterFabricatorWorkspace MatterFabricatorController::workspace() const
{
    auto w = coupling::matterFabricatorWorkspaceOf(document_->project());
    return w ? w.take() : coupling::MatterFabricatorWorkspace{};
}

Result<std::vector<double>> MatterFabricatorController::plateModes(const coupling::MatterExperiment& experiment, int count) const
{
    auto r = document_->services().matterFabricator.plateModes(DocumentController::guiContext(), {{"inline", experiment.toJson()}, {"count", count}});
    if (!r)
        return Result<std::vector<double>>::failure(r.error().message);
    return r.value()["frequencies"].get<std::vector<double>>();
}

Status MatterFabricatorController::setExperiment(const coupling::MatterExperiment& experiment)
{
    auto m = document_->services().matterFabricator.setExperiment(DocumentController::guiContext(), experiment.toJson());
    return m ? Status::success() : Status::failure(m.error().message);
}

Status MatterFabricatorController::deleteExperiment(const std::string& id)
{
    auto m = document_->services().matterFabricator.deleteExperiment(DocumentController::guiContext(), id);
    return m ? Status::success() : Status::failure(m.error().message);
}

Status MatterFabricatorController::setTarget(const coupling::TargetDesign& target)
{
    auto m = document_->services().matterFabricator.setTarget(DocumentController::guiContext(), target.toJson());
    return m ? Status::success() : Status::failure(m.error().message);
}

Status MatterFabricatorController::deleteTarget(const std::string& id)
{
    auto m = document_->services().matterFabricator.deleteTarget(DocumentController::guiContext(), id);
    return m ? Status::success() : Status::failure(m.error().message);
}

bool MatterFabricatorController::run(const coupling::MatterExperiment& experiment)
{
    if (job_) {
        emit failed(QStringLiteral("a run is in progress"));
        return false;
    }
    // The worker reads a copy of the project (the materials an experiment names), never the document itself.
    auto copy = resonant::deserializeProject(resonant::serializeProject(document_->project()));
    if (!copy) {
        emit failed(QString::fromStdString("the project could not be copied for the run: " + copy.message()));
        return false;
    }
    auto loaded = copy.take();
    std::shared_ptr<const resonant::Project> project(std::move(loaded.project));
    job_ = std::make_shared<MatterRunJob>(experiment, workspace(), std::move(project));
    jobId_ = document_->submitJob(job_);
    emit runStarted(QString::fromStdString(experiment.name));
    return true;
}

void MatterFabricatorController::cancel()
{
    if (job_)
        document_->cancelJob(jobId_);
}

void MatterFabricatorController::onJobChanged(const resonant::JobInfo& info)
{
    if (!job_ || info.id != jobId_)
        return;
    if (!resonant::isFinished(info.state)) {
        emit progress(info.progress, QString::fromStdString(info.message));
        return;
    }
    const std::shared_ptr<MatterRunJob> job = std::move(job_);
    job_.reset();
    if (info.state != resonant::JobState::Completed || !job->result()) {
        const QString message = info.state == resonant::JobState::Cancelled ? QStringLiteral("cancelled") : QString::fromStdString(info.message);
        emit runFinished(false, message);
        return;
    }
    run_ = job->result();
    Status shown = show(run_);
    emit runFinished(shown.ok(), shown.ok() ? QString::fromStdString(info.message) : QString::fromStdString(shown.message()));
}

void MatterFabricatorController::clearLayers()
{
    if (!visualization_)
        return;
    for (const std::string& id : layers_)
        visualization_->removeLayer(id);
    layers_.clear();
}

Status MatterFabricatorController::show(std::shared_ptr<const coupling::MatterRun> run)
{
    if (!visualization_)
        return Status::failure("the Studio has no viewport");
    if (!run)
        return Status::failure("no run to show");
    pause();
    clearLayers();
    for (const auto& [id, d] : run->fields)
        visualization_->registerField(id, d);
    for (const auto& [id, d] : run->particles)
        visualization_->registerParticles(id, d);
    run_ = std::move(run);
    style_ = "studio";
    styleNotes_.clear();
    if (Status s = addRunLayers(); !s)
        return s;
    if (ViewportWidget* viewport = visualization_->viewport(); viewport && run_->bounds.isValid()) {
        if (run_->camera == "top")
            viewport->viewTop();
        else if (run_->camera == "front")
            viewport->viewFront();
        else if (run_->camera == "right")
            viewport->viewRight();
        else if (run_->camera == "oblique") {
            // From the front, to the left and above (35 degrees), so a bowl's wall and its water are both in sight.
            viewport->camera().yaw = -0.5 * resonant::units::pi - 0.6;
            viewport->camera().pitch = resonant::units::degreesToRadians(35.0);
        }
        viewport->frameBox(run_->bounds);
    }
    seek(run_->startTime);
    return Status::success();
}

Status MatterFabricatorController::addRunLayers()
{
    for (const auto& layer : run_->layers) {
        auto added = visualization_->addLayer(layer);
        if (!added)
            return Status::failure("the layer '" + layer.name + "': " + added.message());
        layers_.push_back(added.value());
    }
    return Status::success();
}

Status MatterFabricatorController::setStyle(const std::string& style)
{
    if (!visualization_ || !run_)
        return Status::failure("no run is shown");
    if (style == "studio") {
        clearLayers();
        style_ = style;
        styleNotes_.clear();
        return addRunLayers();
    }
    // The preset styles the run's fields on grids and its particles; the outlines (lines of the plate, the bowl's
    // wall, the arrays, the targets) stay as the run draws them, on top.
    namespace vis = resonant::visualization;
    std::vector<std::string> datasets;
    for (const auto& [id, d] : run_->fields)
        if (d->geometry && d->geometry->kind == vis::GeometryKind::Grid)
            datasets.push_back(id);
    for (const auto& [id, d] : run_->particles)
        datasets.push_back(id);
    auto applied = visualization_->applyPreset(style, datasets);
    if (!applied)
        return Status::failure(applied.message());
    layers_.clear();
    for (const auto& l : visualization_->stack().layers())
        layers_.push_back(l.id);
    for (const auto& layer : run_->layers)
        if (layer.technique == vis::Technique::Geometry) {
            auto added = visualization_->addLayer(layer);
            if (!added)
                return Status::failure("the layer '" + layer.name + "': " + added.message());
            layers_.push_back(added.value());
        }
    style_ = style;
    styleNotes_ = applied.value();
    visualization_->setTime(time_);
    return Status::success();
}

Status MatterFabricatorController::preview(const coupling::TargetDesign& target)
{
    if (!visualization_)
        return Status::failure("the Studio has no viewport");
    auto built = target.target();
    if (!built)
        return Status::failure(built.message());
    const std::string id = "fabricator/preview/targets";
    visualization_->registerField(id, coupling::targetMarksDataset(id, built.value()));
    if (std::find(layers_.begin(), layers_.end(), id) == layers_.end()) {
        resonant::visualization::Layer l;
        l.id = id;
        l.name = "Target design";
        l.technique = resonant::visualization::Technique::Geometry;
        l.dataset = id;
        auto added = visualization_->addLayer(l);
        if (!added)
            return Status::failure(added.message());
        layers_.push_back(added.value());
    }
    resonant::Aabb box;
    for (const auto& x : built.value().positions) {
        box.extend(x - resonant::Vec3::Constant(4 * built.value().tolerance));
        box.extend(x + resonant::Vec3::Constant(4 * built.value().tolerance));
    }
    if (ViewportWidget* viewport = visualization_->viewport(); viewport && box.isValid())
        viewport->frameBox(box);
    return Status::success();
}

Status MatterFabricatorController::showField(const std::string& datasetId)
{
    if (!visualization_ || !run_ || run_->layers.empty())
        return Status::failure("no run is shown");
    bool known = false;
    for (const auto& [id, d] : run_->fields)
        known = known || (id == datasetId && d->layout.rank == 0);
    if (!known)
        return Status::failure("the run has no scalar field '" + datasetId + "'");
    // The first colour map the Studio shows (its own, or a style's).
    for (const auto& l : visualization_->stack().layers())
        if (l.technique == resonant::visualization::Technique::ColorMap && std::find(layers_.begin(), layers_.end(), l.id) != layers_.end()) {
            resonant::visualization::Layer changed = l;
            changed.dataset = datasetId;
            changed.scale.automaticRange = true;
            return visualization_->updateLayer(changed);
        }
    return Status::failure("the run shows no colour map in this style");
}

void MatterFabricatorController::play()
{
    if (!run_ || run_->endTime <= run_->startTime)
        return;
    if (time_ >= run_->endTime)
        seek(run_->startTime);
    lastTick_ = std::chrono::steady_clock::now();
    timer_.start();
    emit playingChanged(true);
}

void MatterFabricatorController::pause()
{
    if (!timer_.isActive())
        return;
    timer_.stop();
    emit playingChanged(false);
}

void MatterFabricatorController::setPlaybackLength(double seconds)
{
    playbackSeconds_ = std::max(seconds, 0.1);
}

void MatterFabricatorController::seek(double time)
{
    if (run_)
        time = std::clamp(time, run_->startTime, run_->endTime);
    time_ = time;
    if (visualization_)
        visualization_->setTime(time_);
    emit timeChanged(time_);
}

void MatterFabricatorController::advance(double wallSeconds)
{
    if (!run_)
        return;
    const double span = run_->endTime - run_->startTime;
    if (!(span > 0.0))
        return;
    double t = time_ + wallSeconds * span / playbackSeconds_;
    if (t > run_->endTime) {
        if (loop_)
            t = run_->startTime + std::fmod(t - run_->startTime, span);
        else {
            seek(run_->endTime);
            pause();
            return;
        }
    }
    seek(t);
}

void MatterFabricatorController::tick()
{
    const auto now = std::chrono::steady_clock::now();
    const double dt = std::chrono::duration<double>(now - lastTick_).count();
    lastTick_ = now;
    advance(dt);
}
