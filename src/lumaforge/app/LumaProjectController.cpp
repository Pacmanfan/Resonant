#include "LumaProjectController.h"

#include "foundation/Log.h"
#include "OpticsEngine.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QThread>

namespace lumaforge {

using nlohmann::json;

LumaProjectController::LumaProjectController(QObject* parent) : QObject(parent), jobs_(std::make_unique<resonant::JobManager>(1))
{
    listener_ = jobs_->addListener([this](const resonant::JobInfo& info) {
        // Called on the job's thread: forward to the window thread. Queued calls to a destroyed
        // controller are dropped.
        QMetaObject::invokeMethod(this, [this, info] { onJob(info); }, Qt::QueuedConnection);
    });
}

LumaProjectController::~LumaProjectController()
{
    jobs_->removeListener(listener_);
    jobs_.reset();  // cancels a running simulation and waits for it
}

bool LumaProjectController::startSimulation(const QString& quality)
{
    if (simulationRunning()) {
        lastError_ = QStringLiteral("a simulation is already running");
        emit failed(lastError_);
        return false;
    }
    if (!hasProject()) {
        lastError_ = QStringLiteral("no project is open");
        emit failed(lastError_);
        return false;
    }
    SceneOptions options;
    options.quality = quality.toStdString();
    auto prepared = service_.prepareSimulation(options);
    if (!prepared) {
        lastError_ = QString::fromStdString(prepared.message());
        resonant::logWarning("lumaforge", "simulation: " + prepared.message());
        emit failed(lastError_);
        return false;
    }
    prepared_ = std::make_unique<PreparedSimulation>(prepared.take());
    job_ = std::make_shared<resonant::optics::OpticsTraceJob>(prepared_->compiled, "LumaForge forward simulation");
    simulationProject_ = project().info.id;
    running_ = true;
    progress_ = 0.0;
    jobId_ = jobs_->submit(job_);
    resonant::logInfo("lumaforge", "simulation started: " + std::to_string(prepared_->compiled.settings.effectiveRays()) + " rays, quality " +
                                       prepared_->built.quality);
    emit simulationStarted();
    return true;
}

void LumaProjectController::cancelSimulation()
{
    if (running_)
        jobs_->cancel(jobId_);
}

bool LumaProjectController::waitForSimulation(int milliseconds)
{
    QElapsedTimer timer;
    timer.start();
    while (running_ && timer.elapsed() < milliseconds) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        if (running_)
            QThread::msleep(5);
    }
    QCoreApplication::processEvents();
    return !running_;
}

void LumaProjectController::onJob(const resonant::JobInfo& info)
{
    if (!running_ || info.id != jobId_)
        return;
    if (info.state == resonant::JobState::Running) {
        progress_ = info.progress;
        emit simulationProgress(info.progress);
        return;
    }
    if (!resonant::isFinished(info.state))
        return;
    running_ = false;
    std::shared_ptr<resonant::optics::OpticsTraceJob> job = std::move(job_);
    std::unique_ptr<PreparedSimulation> prepared = std::move(prepared_);
    if (info.state == resonant::JobState::Cancelled) {
        resonant::logInfo("lumaforge", "simulation cancelled");
        emit simulationFinished(false, QStringLiteral("Cancelled: nothing was recorded."));
        return;
    }
    if (info.state == resonant::JobState::Failed || !job || !job->result()) {
        lastError_ = QStringLiteral("The simulation failed: %1").arg(QString::fromStdString(info.message));
        resonant::logWarning("lumaforge", lastError_.toStdString());
        emit simulationFinished(false, lastError_);
        return;
    }
    if (!hasProject() || project().info.id != simulationProject_) {
        emit simulationFinished(false, QStringLiteral("The design was closed while it was being simulated: nothing was recorded."));
        return;
    }
    auto entry = service_.recordSimulation(*prepared, *job->result());
    if (!entry) {
        lastError_ = QString::fromStdString(entry.message());
        emit simulationFinished(false, lastError_);
        return;
    }
    resonant::logInfo("lumaforge", "simulation recorded: " + entry.value().value("id", std::string()) + ", " +
                                       std::to_string(job->result()->seconds) + " s");
    emit changed();
    emit simulationFinished(true, QString());
}

QString LumaProjectController::displayName() const
{
    if (!hasProject())
        return {};
    return QString::fromStdString(project().info.name) + (modified() ? QStringLiteral(" *") : QString());
}

json LumaProjectController::call(const std::string& operation, const json& arguments)
{
    const std::uint64_t before = service_.changeCount();
    const bool hadProject = service_.hasProject();
    const std::string idBefore = hadProject ? service_.project().info.id : std::string();
    json reply = service_.call(operation, arguments);
    if (!reply.value("ok", false)) {
        lastError_ = QString::fromStdString(reply["error"].value("message", std::string("the operation failed")));
        resonant::logWarning("lumaforge", operation + ": " + lastError_.toStdString());
        emit failed(lastError_);
        return nullptr;
    }
    lastError_.clear();
    if (service_.changeCount() != before) {
        const std::string idAfter = service_.hasProject() ? service_.project().info.id : std::string();
        if (hadProject != service_.hasProject() || idBefore != idAfter || operation == "project.open" || operation == "project.new" ||
            operation == "examples.open")
            emit projectReplaced();
        emit changed();
    }
    return reply["result"];
}

bool LumaProjectController::newProject(const QString& name)
{
    return !call("project.new", {{"name", name.toStdString()}}).is_null();
}

bool LumaProjectController::openProject(const QString& path)
{
    return !call("project.open", {{"path", path.toStdString()}}).is_null();
}

bool LumaProjectController::openExample(const QString& id)
{
    return !call("examples.open", {{"id", id.toStdString()}}).is_null();
}

bool LumaProjectController::save(const QString& path, bool folder)
{
    json args = {{"folder", folder}};
    if (!path.isEmpty())
        args["path"] = path.toStdString();
    return !call("project.save", args).is_null();
}

bool LumaProjectController::duplicate()
{
    return !call("project.duplicate").is_null();
}

void LumaProjectController::close()
{
    call("project.close");
}

}  // namespace lumaforge
