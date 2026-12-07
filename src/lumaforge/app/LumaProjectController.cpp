#include "LumaProjectController.h"

#include "foundation/Log.h"
#include "DesignFeasibility.h"
#include "LaboratoryOperations.h"
#include "LumaDesign.h"
#include "LumaStudies.h"
#include "OpticsEngine.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QThread>

#include <functional>

namespace lumaforge {

using nlohmann::json;

// Derives the physical geometry from a copy of the project, so the window may go on changing it.
class GeometryJob : public resonant::Job {
public:
    GeometryJob(LumaProject project, json overrides) : project_(std::move(project)), overrides_(std::move(overrides)) {}
    std::string name() const override { return "LumaForge physical geometry"; }
    resonant::JobEnd run(resonant::JobContext& context) override
    {
        context.reportProgress(0.05, "deriving the solids");
        auto g = generateGeometry(project_, overrides_);
        if (context.cancelRequested())
            return resonant::JobEnd::cancelled();
        if (!g)
            return resonant::JobEnd::failed(g.message());
        result_ = std::make_unique<GeneratedGeometry>(g.take());
        context.reportProgress(1.0);
        return resonant::JobEnd::completed();
    }
    std::unique_ptr<GeneratedGeometry> take() { return std::move(result_); }

private:
    LumaProject project_;
    json overrides_;
    std::unique_ptr<GeneratedGeometry> result_;
};

// Calculates a design of a copy of the project (LumaDesign), so the window may go on showing it.
class DesignJob : public resonant::Job {
public:
    DesignJob(LumaProject project, DesignOptions options, DesignRoundCallback onRound)
        : project_(std::move(project)), options_(std::move(options)), onRound_(std::move(onRound))
    {
    }
    std::string name() const override { return "LumaForge optical design"; }
    resonant::JobEnd run(resonant::JobContext& context) override
    {
        DesignControl control;
        control.cancelled = [&context] { return context.cancelRequested(); };
        control.progress = [&context](double f, const std::string& stage) { context.reportProgress(f, stage); };
        control.round = onRound_;
        auto outcome = calculateDesign(project_, options_, control);
        if (context.cancelRequested())
            return resonant::JobEnd::cancelled();
        if (!outcome)
            return outcome.message() == "cancelled" ? resonant::JobEnd::cancelled() : resonant::JobEnd::failed(outcome.message());
        result_ = std::make_unique<DesignOutcome>(outcome.take());
        return resonant::JobEnd::completed();
    }
    std::unique_ptr<DesignOutcome> take() { return std::move(result_); }

private:
    LumaProject project_;
    DesignOptions options_;
    DesignRoundCallback onRound_;
    std::unique_ptr<DesignOutcome> result_;
};

// Runs a study of the designed optic (LumaStudies) on a copy of the project.
class StudyJob : public resonant::Job {
public:
    StudyJob(LumaProject project, std::string kind, json arguments)
        : project_(std::move(project)), kind_(std::move(kind)), arguments_(std::move(arguments))
    {
    }
    std::string name() const override { return "LumaForge study: " + kind_; }
    resonant::JobEnd run(resonant::JobContext& context) override
    {
        StudyControl control;
        control.cancelled = [&context] { return context.cancelRequested(); };
        control.progress = [&context](double f, const std::string& stage) { context.reportProgress(f, stage); };
        const std::string quality = arguments_.value("quality", std::string("preview"));
        std::string error;
        if (kind_ == "sweep") {
            std::vector<double> values;
            std::vector<std::string> materials;
            for (const json& v : arguments_.value("values", json::array()))
                if (v.is_number())
                    values.push_back(v.get<double>());
            for (const json& v : arguments_.value("materials", json::array()))
                if (v.is_string())
                    materials.push_back(v.get<std::string>());
            auto r = runSweep(project_, arguments_.value("parameter", std::string()), values, materials, quality, control);
            if (r)
                sweep_ = std::make_unique<SweepResult>(r.take());
            else
                error = r.message();
        } else if (kind_ == "robustness") {
            auto r = robustnessAnalysis(project_, quality, control);
            if (r)
                robustness_ = std::make_unique<RobustnessResult>(r.take());
            else
                error = r.message();
        } else if (kind_ == "colour") {
            auto r = colourAnalysis(project_, quality, control);
            if (r)
                colour_ = std::make_unique<ColourStudy>(r.take());
            else
                error = r.message();
        } else {
            error = "unknown study '" + kind_ + "'";
        }
        if (context.cancelRequested() || error == "cancelled")
            return resonant::JobEnd::cancelled();
        if (!error.empty())
            return resonant::JobEnd::failed(error);
        return resonant::JobEnd::completed();
    }
    std::unique_ptr<SweepResult> sweep_;
    std::unique_ptr<RobustnessResult> robustness_;
    std::unique_ptr<ColourStudy> colour_;

private:
    LumaProject project_;
    std::string kind_;
    json arguments_;
};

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

bool LumaProjectController::startGeometry(const json& overrides)
{
    if (geometryRunning_) {
        lastError_ = QStringLiteral("the geometry is already being generated");
        emit failed(lastError_);
        return false;
    }
    if (!hasProject()) {
        lastError_ = QStringLiteral("no project is open");
        emit failed(lastError_);
        return false;
    }
    geometryJob_ = std::make_shared<GeometryJob>(project(), overrides);
    geometryProject_ = project().info.id;
    geometryRunning_ = true;
    geometryJobId_ = jobs_->submit(geometryJob_);
    resonant::logInfo("lumaforge", "geometry generation started");
    emit geometryStarted();
    return true;
}

bool LumaProjectController::startDesign(bool refine)
{
    if (designRunning_) {
        lastError_ = QStringLiteral("a design is already being calculated");
        emit failed(lastError_);
        return false;
    }
    if (!hasProject()) {
        lastError_ = QStringLiteral("no project is open");
        emit failed(lastError_);
        return false;
    }
    const DesignFeasibility f = assessFeasibility(project());
    if (!f.canCalculate()) {
        lastError_ = QString::fromStdString(f.summary);
        emit failed(lastError_);
        return false;
    }
    DesignOptions options;
    options.refine = refine;
    // Each round's preview is handed to the window thread (the job runs on a worker; the
    // controller outlives it: its destructor cancels and waits for the jobs).
    designPreview_.reset();
    auto onRound = [this](const DesignRoundPreview& preview) {
        auto copy = std::make_shared<DesignRoundPreview>(preview);
        QMetaObject::invokeMethod(
            this,
            [this, copy] {
                if (!designRunning_)
                    return;
                designPreview_ = std::make_unique<DesignRoundPreview>(*copy);
                emit designRoundReady();
            },
            Qt::QueuedConnection);
    };
    designJob_ = std::make_shared<DesignJob>(project(), options, onRound);
    designProject_ = project().info.id;
    designRunning_ = true;
    designProgress_ = 0.0;
    designStage_ = QStringLiteral("Waiting to start");
    designTimer_.start();
    designJobId_ = jobs_->submit(designJob_);
    resonant::logInfo("lumaforge", std::string("design started: quality ") + project().design.quality + (refine ? ", refining" : ""));
    emit designStarted();
    return true;
}

bool LumaProjectController::startStudy(const QString& kind, const json& arguments)
{
    if (studyRunning_) {
        lastError_ = QStringLiteral("a study is already running");
        emit failed(lastError_);
        return false;
    }
    if (!hasProject()) {
        lastError_ = QStringLiteral("no project is open");
        emit failed(lastError_);
        return false;
    }
    studyJob_ = std::make_shared<StudyJob>(project(), kind.toStdString(), arguments);
    studyKind_ = kind;
    studyProject_ = project().info.id;
    studyRunning_ = true;
    studyJobId_ = jobs_->submit(studyJob_);
    resonant::logInfo("lumaforge", "study started: " + kind.toStdString());
    emit studyStarted(kind);
    return true;
}

void LumaProjectController::cancelStudy()
{
    if (studyRunning_)
        jobs_->cancel(studyJobId_);
}

bool LumaProjectController::waitForStudy(int milliseconds)
{
    QElapsedTimer timer;
    timer.start();
    while (studyRunning_ && timer.elapsed() < milliseconds) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        if (studyRunning_)
            QThread::msleep(5);
    }
    QCoreApplication::processEvents();
    return !studyRunning_;
}

json LumaProjectController::recordStudy(const QString& kind)
{
    json summary;
    if (kind == QStringLiteral("sweep") && sweep_)
        summary = sweep_->toJson();
    else if (kind == QStringLiteral("robustness") && robustness_)
        summary = robustness_->toJson();
    else if (kind == QStringLiteral("colour") && colour_)
        summary = colour_->toJson();
    else
        return nullptr;
    auto entry = service_.recordStudy(kind.toStdString(), summary);
    if (!entry) {
        lastError_ = QString::fromStdString(entry.message());
        emit failed(lastError_);
        return nullptr;
    }
    emit changed();
    return entry.value();
}

json LumaProjectController::recordLaboratory(const LaboratoryUpdate& update, std::uint64_t basedOn)
{
    auto r = service_.recordLaboratory(update, basedOn);
    if (!r) {
        lastError_ = QString::fromStdString(r.message());
        emit failed(lastError_);
        return nullptr;
    }
    emit changed();
    return r.value();
}

void LumaProjectController::cancelDesign()
{
    if (designRunning_)
        jobs_->cancel(designJobId_);
}

double LumaProjectController::designElapsedSeconds() const
{
    return designRunning_ && designTimer_.isValid() ? designTimer_.elapsed() / 1000.0 : 0.0;
}

double LumaProjectController::designRemainingSeconds() const
{
    const double elapsed = designElapsedSeconds();
    if (!designRunning_ || designProgress_ < 0.05 || elapsed < 1.0)
        return -1.0;
    return elapsed * (1.0 - designProgress_) / designProgress_;
}

bool LumaProjectController::waitForDesign(int milliseconds)
{
    QElapsedTimer timer;
    timer.start();
    while (designRunning_ && timer.elapsed() < milliseconds) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        if (designRunning_)
            QThread::msleep(5);
    }
    QCoreApplication::processEvents();
    return !designRunning_;
}

bool LumaProjectController::waitForGeometry(int milliseconds)
{
    QElapsedTimer timer;
    timer.start();
    while (geometryRunning_ && timer.elapsed() < milliseconds) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        if (geometryRunning_)
            QThread::msleep(5);
    }
    QCoreApplication::processEvents();
    return !geometryRunning_;
}

const ProcessedTarget* LumaProjectController::processedTarget()
{
    if (!service_.hasProject()) {
        target_.reset();
        targetKey_.clear();
        targetProblem_.clear();
        return nullptr;
    }
    const LumaProject& p = service_.project();
    std::string key = toJson(p.target).dump() + "|" + std::to_string(p.projection.size);
    if (p.target.kind == "image")
        if (auto it = p.blobs.find(p.target.image); it != p.blobs.end())
            key += "|" + std::to_string(it->second.size()) + ":" + std::to_string(std::hash<std::string>{}(it->second));
    if (key == targetKey_)
        return target_.get();
    targetKey_ = key;
    target_.reset();
    targetProblem_.clear();
    if (!p.target.hasContent())
        return nullptr;
    auto t = processTarget(p, 256, 1024);
    if (t)
        target_ = std::make_unique<ProcessedTarget>(t.take());
    else
        targetProblem_ = QString::fromStdString(t.message());
    return target_.get();
}

bool LumaProjectController::geometryCurrent() const
{
    return geometry_ && hasProject() && project().info.id == geometryProject_ && lumaforge::geometryCurrent(project(), *geometry_);
}

json LumaProjectController::exportGeometry(const QString& directory, const QStringList& formats, const QString& baseName)
{
    auto fail = [this](const QString& message) {
        lastError_ = message;
        resonant::logWarning("lumaforge", "export: " + message.toStdString());
        emit failed(lastError_);
        return json(nullptr);
    };
    if (!geometry_ || !hasProject() || project().info.id != geometryProject_)
        return fail(QStringLiteral("Generate the geometry first."));
    ExportRequest request;
    request.directory = directory.toStdString();
    request.baseName = baseName.toStdString();
    request.formats.clear();
    for (const QString& f : formats)
        request.formats.push_back(f.toStdString());
    auto entry = service_.recordExport(*geometry_, request);
    if (!entry)
        return fail(QString::fromStdString(entry.message()));
    resonant::logInfo("lumaforge", "geometry exported: " + std::to_string(entry.value()["files"].size()) + " file(s) to " + request.directory);
    emit changed();
    return entry.value();
}

void LumaProjectController::onJob(const resonant::JobInfo& info)
{
    if (designRunning_ && info.id == designJobId_) {
        if (info.state == resonant::JobState::Running) {
            designProgress_ = info.progress;
            if (!info.message.empty())
                designStage_ = QString::fromStdString(info.message);
            emit designProgress(designProgress_, designStage_);
            return;
        }
        if (!resonant::isFinished(info.state))
            return;
        designRunning_ = false;
        designPreview_.reset();
        std::shared_ptr<DesignJob> job = std::move(designJob_);
        if (info.state == resonant::JobState::Cancelled) {
            resonant::logInfo("lumaforge", "design cancelled");
            emit designFinished(false, QStringLiteral("Cancelled: the optic was not changed."));
            return;
        }
        std::unique_ptr<DesignOutcome> outcome = job ? job->take() : nullptr;
        if (info.state == resonant::JobState::Failed || !outcome) {
            lastError_ = QStringLiteral("The design could not be calculated: %1").arg(QString::fromStdString(info.message));
            resonant::logWarning("lumaforge", lastError_.toStdString());
            emit designFinished(false, lastError_);
            return;
        }
        if (!hasProject() || project().info.id != designProject_) {
            emit designFinished(false, QStringLiteral("The project was closed while its design was calculated: nothing was recorded."));
            return;
        }
        auto entry = service_.recordDesign(*outcome);
        if (!entry) {
            lastError_ = QString::fromStdString(entry.message());
            emit designFinished(false, lastError_);
            return;
        }
        resonant::logInfo("lumaforge", "design recorded: " + entry.value().value("id", std::string()) + ", " +
                                           entry.value().value("analysis", json::object()).value("verdict", std::string()) + ", " +
                                           std::to_string(outcome->seconds) + " s");
        emit changed();
        emit designFinished(true, QString());
        return;
    }
    if (studyRunning_ && info.id == studyJobId_) {
        if (info.state == resonant::JobState::Running) {
            emit studyProgress(info.progress, QString::fromStdString(info.message));
            return;
        }
        if (!resonant::isFinished(info.state))
            return;
        studyRunning_ = false;
        std::shared_ptr<StudyJob> job = std::move(studyJob_);
        if (info.state == resonant::JobState::Cancelled) {
            emit studyFinished(studyKind_, false, QStringLiteral("Cancelled."));
            return;
        }
        if (info.state == resonant::JobState::Failed || !job) {
            lastError_ = QString::fromStdString(info.message.empty() ? std::string("the study failed") : info.message);
            resonant::logWarning("lumaforge", "study: " + lastError_.toStdString());
            emit studyFinished(studyKind_, false, lastError_);
            return;
        }
        if (!hasProject() || project().info.id != studyProject_) {
            emit studyFinished(studyKind_, false, QStringLiteral("The design was closed while it was being studied."));
            return;
        }
        if (job->sweep_)
            sweep_ = std::move(job->sweep_);
        if (job->robustness_)
            robustness_ = std::move(job->robustness_);
        if (job->colour_)
            colour_ = std::move(job->colour_);
        resonant::logInfo("lumaforge", "study finished: " + studyKind_.toStdString());
        emit studyFinished(studyKind_, true, QString());
        return;
    }
    if (geometryRunning_ && info.id == geometryJobId_) {
        if (!resonant::isFinished(info.state))
            return;
        geometryRunning_ = false;
        std::shared_ptr<GeometryJob> job = std::move(geometryJob_);
        if (info.state == resonant::JobState::Cancelled) {
            emit geometryFinished(false, QStringLiteral("Cancelled."));
            return;
        }
        std::unique_ptr<GeneratedGeometry> g = job ? job->take() : nullptr;
        if (info.state == resonant::JobState::Failed || !g) {
            lastError_ = QString::fromStdString(info.message.empty() ? std::string("the geometry could not be generated") : info.message);
            resonant::logWarning("lumaforge", "geometry: " + lastError_.toStdString());
            emit geometryFinished(false, lastError_);
            return;
        }
        if (!hasProject() || project().info.id != geometryProject_) {
            emit geometryFinished(false, QStringLiteral("The design was closed while its geometry was being generated."));
            return;
        }
        resonant::logInfo("lumaforge", "geometry generated: " + g->result.workflow + ", " + std::to_string(g->result.solids.size()) + " solid(s)");
        geometry_ = std::move(g);
        emit geometryFinished(true, QString());
        return;
    }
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
    const json r = reply(operation, arguments);
    return r.value("ok", false) ? r["result"] : json(nullptr);
}

json LumaProjectController::reply(const std::string& operation, const json& arguments)
{
    const std::uint64_t before = service_.changeCount();
    const bool hadProject = service_.hasProject();
    const std::string idBefore = hadProject ? service_.project().info.id : std::string();
    json r = service_.call(operation, arguments);
    if (!r.value("ok", false)) {
        lastError_ = QString::fromStdString(r["error"].value("message", std::string("the operation failed")));
        resonant::logWarning("lumaforge", operation + ": " + lastError_.toStdString());
        emit failed(lastError_);
        return r;
    }
    lastError_.clear();
    if (service_.changeCount() != before) {
        const std::string idAfter = service_.hasProject() ? service_.project().info.id : std::string();
        if (hadProject != service_.hasProject() || idBefore != idAfter || operation == "project.open" || operation == "project.new" ||
            operation == "examples.open") {
            geometry_.reset();
            sweep_.reset();
            robustness_.reset();
            colour_.reset();
            emit projectReplaced();
        }
        emit changed();
    }
    return r;
}

bool LumaProjectController::newProject(const QString& name, const QString& kind)
{
    json args = {{"name", name.toStdString()}};
    if (!kind.isEmpty())
        args["kind"] = kind.toStdString();
    return !call("project.new", args).is_null();
}

QString LumaProjectController::projectKind() const
{
    return hasProject() ? QString::fromStdString(project().kind) : QStringLiteral("freeform");
}

bool LumaProjectController::diffractiveKind() const
{
    const QString kind = projectKind();
    return kind == QStringLiteral("diffractive") || kind == QStringLiteral("hologram");
}

bool LumaProjectController::hybridKind() const
{
    return projectKind() == QStringLiteral("hybrid");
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
