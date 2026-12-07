#include "DemoController.h"
#ifdef RESONANT_HAVE_AUTOMATION_API
#include "Dispatcher.h"
#include "JsonCall.h"
#endif

#include "AcousticController.h"
#include "AcousticsPanel.h"
#include "AdaptivePanel.h"
#include "ProgrammablePanel.h"
#include "FpcmPanel.h"
#include "OpticsPanel.h"
#include "DistributedPanel.h"
#include "PhysicalComputingController.h"
#include "PhysicalComputingPanel.h"
#include "DocumentController.h"
#include "EmController.h"
#include "EmPanel.h"
#include "EnergyHarvesterController.h"
#include "EnergyHarvesterPanel.h"
#include "ExperimentsController.h"
#include "ExperimentsPanel.h"
#include "FdtdController.h"
#include "FdtdPanel.h"
#include "FieldAnalysisPanel.h"
#include "FunctionalController.h"
#include "FunctionalPanel.h"
#include "HelpWindow.h"
#include "AccountingController.h"
#include "AccountingPanel.h"
#include "EnergyFlowPresenter.h"
#include "LaboratoryController.h"
#include "LaboratoryPanel.h"
#include "PluginsDialog.h"
#include "ScriptEditor.h"
#include "WorkflowsDialog.h"
#include "MainWindow.h"
#include "MatterController.h"
#include "MatterPanel.h"
#include "VisualizationWorkspace.h"
#include "visualization/Exploration.h"
#include "MechanicsController.h"
#include "MechanicsPanel.h"
#include "AnnotationOverlay.h"
#include "CameraDirector.h"
#include "LayerAnimator.h"
#include "SimulationAnimator.h"
#include "TransitionOverlay.h"
#include "NarrationOverlay.h"
#include "NarrationVoice.h"
#include "OptimizationController.h"
#include "OptimizationPanel.h"
#include "PythonConsole.h"
#include "PythonSession.h"
#include "PythonEnvironment.h"
#include "ResourcePaths.h"
#include "ViewportWidget.h"
#include "WaveAnimationController.h"
#include "render/Renderer.h"
#include "BellPresentationController.h"
#include "FabricatorPresentationController.h"
#include "PendulumPresentationController.h"
#include "automation/WorkflowEngine.h"
#include "demo/Recording.h"
#include "demo/DemoValidation.h"
#include "coupling/EngineeredStructureAnalyses.h"
#include "coupling/EngineeredStructureVisualization.h"
#include "coupling/EnergyLedgerScene.h"
#include "coupling/WorkflowActions.h"
#include "fdtd/FocusExperiment.h"
#include "functional/FunctionalStudy.h"
#include "foundation/Log.h"
#include "foundation/Transform.h"
#include "scene/Scene.h"
#include "foundation/Time.h"
#include "foundation/Version.h"
#include "optimization/Engine.h"
#include "project/ProjectSerializer.h"

#include <QApplication>
#include <QCryptographicHash>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <cmath>
#include <limits>
#include <map>
#include <QDir>
#include <QTabWidget>
#include <QDockWidget>
#include <QFile>
#include <QPushButton>
#include <QFileInfo>
#include <QImage>
#include <QPainter>
#include <QProcess>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStorageInfo>

using namespace resonant;
using namespace resonant::demo;
using json = nlohmann::json;

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kNarrationGap = 0.6;  // a breath between two narrations, in seconds
// The subtitles of a recording: a name no player loads by itself beside the video (RES-DEMO-017).
constexpr const char* kSubtitleFile = "narration.srt";

QString qs(const std::string& s)
{
    return QString::fromStdString(s);
}

std::string str(const json& p, const char* key, const std::string& fallback = {})
{
    return p.contains(key) && p[key].is_string() ? p[key].get<std::string>() : fallback;
}

// The docks a demonstration may show, by workspace name.
const QHash<QString, QString>& dockNames()
{
    static const QHash<QString, QString> names = {
        {QStringLiteral("scene"), QStringLiteral("sceneDock")},           {QStringLiteral("properties"), QStringLiteral("propertiesDock")},
        {QStringLiteral("analysis"), QStringLiteral("analysisDock")},     {QStringLiteral("acoustics"), QStringLiteral("acousticsDock")},
        {QStringLiteral("mechanics"), QStringLiteral("mechanicsDock")},   {QStringLiteral("em"), QStringLiteral("emDock")},
        {QStringLiteral("experiments"), QStringLiteral("experimentsDock")}, {QStringLiteral("optimization"), QStringLiteral("optimizationDock")},
        {QStringLiteral("full-wave"), QStringLiteral("solverDock")},      {QStringLiteral("python"), QStringLiteral("pythonConsoleDock")},
        {QStringLiteral("programmable"), QStringLiteral("programmableDock")},
        {QStringLiteral("laboratory"), QStringLiteral("laboratoryDock")}, {QStringLiteral("accounting"), QStringLiteral("accountingDock")},
        {QStringLiteral("adaptive"), QStringLiteral("adaptiveDock")},     {QStringLiteral("computing"), QStringLiteral("physicalComputingDock")},
        {QStringLiteral("energy-harvester"), QStringLiteral("energyHarvesterDock")},
        {QStringLiteral("functional"), QStringLiteral("functionalDock")}, {QStringLiteral("visualization"), QStringLiteral("visualizationDock")},
        {QStringLiteral("fpcm"), QStringLiteral("fpcmDock")},           {QStringLiteral("distributed"), QStringLiteral("distributedDock")},
        {QStringLiteral("matter"), QStringLiteral("matterDock")},         {QStringLiteral("optics"), QStringLiteral("opticsDock")},
        {QStringLiteral("demo"), QStringLiteral("demoStudioDock")},       {QStringLiteral("presenter"), QStringLiteral("presenterDock")},
    };
    return names;
}

QDockWidget* dockFor(MainWindow& w, const QString& name)
{
    const QString objectName = dockNames().value(name, name);
    return w.findChild<QDockWidget*>(objectName);
}

// A laboratory step's dataset (REQ-CHAT-20261128-051): an id, or {"role": "<role>"} for the current study's newest
// dataset of that role.
QString laboratoryDataset(LaboratoryPanel& panel, const json& p, const char* key)
{
    if (!p.contains(key))
        return {};
    const json& d = p[key];
    if (d.is_string())
        return QString::fromStdString(d.get<std::string>());
    if (d.is_object() && d.contains("role") && d["role"].is_string())
        return panel.datasetWithRole(QString::fromStdString(d["role"].get<std::string>()));
    return {};
}

// What every laboratory step of Demo L computes from: the example's data files, which are synthetic.
constexpr const char* kLaboratoryProvenance =
    "the laboratory's operations on the example's data files, which are synthetic (generated with stated parameters and noise, not measured)";

// What an accounting step expects of a number (REQ-CHAT-20261128-052): {"pointer", "min", "max"} into the step's result.
QString expectationProblem(const json& expectations, const json& result)
{
    for (const json& e : expectations.is_array() ? expectations : json::array()) {
        const std::string pointer = e.value("pointer", std::string());
        json::json_pointer at;
        try {
            at = json::json_pointer(pointer);
        } catch (const std::exception&) {
            return qs("'" + pointer + "' is not a JSON pointer");
        }
        if (!result.contains(at) || !result.at(at).is_number())
            return qs("the result has no number at " + pointer);
        const double v = result.at(at).get<double>();
        if ((e.contains("min") && v < e["min"].get<double>()) || (e.contains("max") && v > e["max"].get<double>()))
            return qs(pointer + " is " + std::to_string(v) + ", outside the range the step states");
    }
    return {};
}

std::optional<Id> objectId(const Project& project, const std::string& reference)
{
    if (const SceneObject* o = coupling::findSceneObject(project, reference))
        return o->id();
    return std::nullopt;
}

// Every result the domain controllers hold, with the solver and version that calculated it
// (RES-DEMO-019): the run records those of the results it made.
struct SolverUse {
    QString result;  // its identity
    std::string domain, solver, version, backend;
};
std::vector<SolverUse> solverUses(MainWindow& w)
{
    std::vector<SolverUse> out;
    const auto add = [&out](const SimulationResult& r, const char* domain, std::string backend = {}) {
        const QString identity = r.id.str().empty() ? QStringLiteral("@%1").arg(reinterpret_cast<quintptr>(&r)) : QString::fromStdString(r.id.str());
        out.push_back({identity, domain, r.metadata.solverId, r.metadata.solverVersion, std::move(backend)});
    };
    for (const auto& r : w.acoustics().results())
        if (r)
            add(*r, "acoustics");
    for (const auto& r : w.fullWave().results())
        if (r)
            add(*r, "full-wave", r->output.backend);
    for (const auto& r : w.mechanics().results())
        if (r)
            add(*r, "mechanics");
    for (const auto& r : w.electromagnetics().results())
        if (r)
            add(*r, "electromagnetics");
    for (const auto& slot : w.waveAnimation().entries())
        if (slot.result)
            add(*slot.result, "wave experiment", slot.result->output.backend);
    return out;
}

// Brings the Functional Structures panel's plot (its "Curves and sweep" tab) to the front, so a curve or a sweep it draws is seen.
void showFunctionalPlot(FunctionalPanel& panel)
{
    if (auto* tabs = panel.findChild<QTabWidget*>(QStringLiteral("resultTabs")))
        if (auto* plot = panel.findChild<QWidget*>(QStringLiteral("plotTab")))
            tabs->setCurrentWidget(plot);
}

// A focusing experiment of a functional structure (REQ-CHAT-20261128-049), run on the worker thread on a copy of the project;
// the user interface thread takes the finished result over.
class FocusingRunJob final : public Job {
public:
    FocusingRunJob(std::shared_ptr<const Project> project, functional::FunctionalStructure structure, functional::Values overrides)
        : project_(std::move(project)), structure_(std::move(structure)), overrides_(std::move(overrides))
    {
    }
    std::string name() const override { return "Focusing experiment: " + structure_.name; }
    JobEnd run(JobContext& context) override
    {
        auto r = coupling::runStructureFocusing(structure_, *project_, overrides_, &context);
        if (!r)
            return context.cancelRequested() ? JobEnd::cancelled() : JobEnd::failed(r.message());
        result = r.take();
        return JobEnd::completed();
    }
    std::optional<coupling::StructureFocusingRun> result;

private:
    std::shared_ptr<const Project> project_;
    functional::FunctionalStructure structure_;
    functional::Values overrides_;
};

// The step's summary of a focusing experiment: its measures, its power balance and where its numbers come from.
json focusSummary(const coupling::StructureFocusingRun& run, const fdtd::PowerBox& box)
{
    const fdtd::FocusResult& r = *run.result;
    const acoustics::FocusMetrics& m = r.metrics;
    json out = {{"frequencyHz", r.frequencyHz},
                {"values", run.values},
                {"gain", r.gain},
                {"peakGain", r.peakGain},
                {"concentrationRatio", m.concentrationRatio},
                {"peakEnergyDensity", m.peak},          // J/m^3, the largest in the target (REQ-CHAT-20261128-091)
                {"targetMeanEnergyDensity", m.targetMean},
                {"withoutConcentrationRatio", r.hasReference ? r.referenceMetrics.concentrationRatio : 0.0},
                {"peakPositionM", {m.peakPosition.x(), m.peakPosition.y()}},
                {"spotWidthM", {m.spotWidthX, m.spotWidthY}},
                {"steadiness", r.steadiness},
                {"grid", {{"nx", r.nx}, {"ny", r.ny}, {"cellM", r.dx}, {"steps", r.steps}}},
                {"power", box.toJson()}};
    // Where the power goes (RES-META-033): what the structure sends back, what it draws in from beside it, and how well the
    // balance around it closes.
    if (box.hasWithout && box.without.front > 0.0)
        out["reflectedShare"] = 1.0 - box.with.front / box.without.front;
    if (box.with.front > 0.0) {
        out["drawnInFromTheSidesShare"] = -(box.with.lowerSide + box.with.upperSide) / box.with.front;
        out["rearShare"] = box.with.rear / box.with.front;
    }
    out["balanceResidual"] = std::max(std::abs(box.with.relativeResidual()), box.hasWithout ? std::abs(box.without.relativeResidual()) : 0.0);
    if (run.design.is_object()) {
        const double a = run.design.value("latticeConstant", 0.0);
        out["design"] = {{"kind", run.design.value("kind", std::string())},
                         {"centreIndex", run.design.value("centreIndex", 0.0)},
                         {"edgeIndex", run.design.value("edgeIndex", 0.0)},
                         {"longWaveLimitHz", run.design.value("longWaveLimitHz", 0.0)},
                         {"rayFocalDistanceM", run.design.value("designFocalDistance", 0.0)},
                         {"latticeConstantM", a}};
        // The cell against the wavelength in the surrounding fluid (a corner cell of the run without the structure).
        const acoustics::CellFluids& fluid = r.hasReference ? r.referenceFluids : r.fluids;
        if (r.frequencyHz > 0.0 && a > 0.0 && !fluid.density.empty() && fluid.density[0] > 0.0 && fluid.bulkModulus[0] > 0.0)
            out["design"]["latticeOverWavelength"] = a * r.frequencyHz / std::sqrt(fluid.bulkModulus[0] / fluid.density[0]);
    }
    return out;
}
}  // namespace

DemoController::DemoController(MainWindow& window, QObject* parent) : QObject(parent), window_(window)
{
    userComponentFolder_ = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/components");
    timeout_.setSingleShot(true);
    // An unattended run's time budget (RES-DEMO-022): its expiry stops the run, which is then recorded as failed.
    budget_.setSingleShot(true);
    connect(&budget_, &QTimer::timeout, this, [this] {
        if (!running_ || attended_)
            return;
        budgetExpired_ = true;
        logError("demo", "the run exceeded its time budget");
        stop();
    });
    connect(&timeout_, &QTimer::timeout, this, [this] {
        if (!running_ || wait_ == Wait::None || wait_ == Wait::Presenter || wait_ == Wait::Narration || wait_ == Wait::Video)
            return;
        for (const Id& id : jobs_)
            window_.controller().cancelJob(id);
        if (pythonRequest_ != 0)
            window_.pythonSession().interrupt();
        if (wait_ == Wait::Animation) {
            window_.waveAnimation().cancel();
            window_.bellPresentation().cancel();
            window_.pendulumPresentation().cancel();
            window_.fabricatorPresentation().cancel();
            camera_->stop();
            if (layers_)
                layers_->stop();
            if (playback_)
                playback_->stop();
        }
        const DemoStep& s = sequence_.steps[static_cast<size_t>(index_)];
        if (wait_ == Wait::Condition) {
            // The step's action is done; what it waited for did not come within its limit.
            conditionPoll_.stop();
            wait_ = Wait::None;
            pending_.reset();
            clearWait();
            completeStep(false, QStringLiteral("waited %1 s (the step's limit) for %2").arg(s.timeoutSeconds).arg(conditionText_), json::object());
            return;
        }
        finishStep(false, QStringLiteral("timed out after %1 s (the step's limit); what it started was cancelled").arg(s.timeoutSeconds));
    });
    connect(&frameTimer_, &QTimer::timeout, this, [this] { captureFrame(); });
    frameTick_.setSingleShot(true);
    connect(&frameTick_, &QTimer::timeout, this, [this] { frameTick(); });
    voicePlayer_ = new NarrationVoice(this);
    soundPlayer_ = new NarrationVoice(this);  // a step's computed sound, beside the narration (REQ-CHAT-20261128-048)
    holdTimer_.setSingleShot(true);
    connect(&holdTimer_, &QTimer::timeout, this, [this] { endHold(); });
    connect(this, &DemoController::stateChanged, this, [this] { updateOverlay(); });
    outputDirectory_ = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/demo-runs");
    // Imported demonstration packages (RES-DEMO-030) live with the user's data, never in the resources.
    userDemonstrations_ = defaultUserDemonstrationsDirectory();
    // The camera choreography (RES-DEMO-024): shots played in the viewport, and the user's own bookmarks.
    camera_ = new CameraDirector(window_.viewport(), this);
    // Presentation sequences (RES-DEMO-025): scene transitions over the window, conditions re-checked as the
    // application changes, timed annotations on the wall clock.
    transition_ = new TransitionOverlay(&window_);
    conditionPoll_.setInterval(200);
    connect(&conditionPoll_, &QTimer::timeout, this, [this] {
        if (running_ && wait_ == Wait::Condition && condition_ && condition_())
            advancePace();
    });
    annotationClock_.setInterval(33);
    connect(&annotationClock_, &QTimer::timeout, this, [this] {
        if (running_ && index_ >= 0) {
            keepOverlaysOnTop();
            window_.annotationOverlay().setTime(runSeconds() - stepStartSeconds_);
        } else
            annotationClock_.stop();
    });
    userBookmarkFile_ = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/camera-bookmarks.json");
    loadUserBookmarks();
    // Lines a voice engine has spoken are kept with the user's cached data, never with the project.
    const QByteArray cache = qgetenv("RESONANT_NARRATION_CACHE");
    narrationCache_ = cache.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/narration") : QString::fromLocal8Bit(cache);
}

DemoController::~DemoController()
{
    clearWait();
    for (QProcess* process : {encoder_, tourJoin_})
        if (process) {
            process->disconnect(this);
            process->kill();
            process->waitForFinished(2000);
        }
}

void DemoController::setResourceRoot(const QString& root)
{
    root_ = root;
    reloadLibrary();
}

void DemoController::reloadLibrary()
{
    library_ = root_.isEmpty() ? DemoLibrary{{}, {}, {"no resource root: the demonstrations were not found"}, {}} : loadDemoLibrary(root_.toStdString());
    // The demonstrations the user imported as packages, after the application's own (RES-DEMO-030).
    if (!userDemonstrations_.isEmpty())
        addImportedDemonstrations(library_, userDemonstrations_.toStdString());
    for (const std::string& e : library_.errors)
        logWarning("demo", e);
    loadComponentLibrary();
    emit libraryReloaded();
    publishState();
}

// --- Demonstration packages (RES-DEMO-030, REQ-CHAT-20261128-046) ------------------------------

QString DemoController::defaultUserDemonstrationsDirectory()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/demonstrations");
}

void DemoController::setUserDemonstrationsDirectory(const QString& folder)
{
    userDemonstrations_ = folder;
    reloadLibrary();
}

Result<PackagePlan> DemoController::planPackage(const QString& id, bool includePrivate, const QString& authorization) const
{
    const LoadedDemo* d = library_.find(id.toStdString());
    if (!d)
        return Result<PackagePlan>::failure("no demonstration '" + id.toStdString() + "'");
    PackageOptions options;
    options.includePrivate = includePrivate;
    options.authorization = authorization.toStdString();
    options.applicationVersion = kApplicationVersion;
    options.componentFolders = {userComponentFolder_.toStdString()};
    return resonant::demo::planPackage(*d, root_.toStdString(), library_.bookmarks, options);
}

Result<json> DemoController::exportPackage(const QString& id, const QString& folder, bool includePrivate, const QString& authorization)
{
    auto plan = planPackage(id, includePrivate, authorization);
    if (!plan)
        return Result<json>::failure(plan.message());
    auto manifest = resonant::demo::writePackage(plan.value(), folder.toStdString());
    if (manifest)
        logInfo("demo", "demonstration package of " + id.toStdString() + " written: " + std::to_string(manifest.value()["assets"].size()) +
                            " files, " + std::to_string(manifest.value()["excluded"].size()) + " left out");
    return manifest;
}

Result<QString> DemoController::importPackage(const QString& folder, bool replace)
{
    // The application's own demonstrations keep their ids; an imported one never replaces one of them.
    const DemoLibrary own = root_.isEmpty() ? DemoLibrary{} : loadDemoLibrary(root_.toStdString());
    std::vector<std::string> taken;
    for (const LoadedDemo& d : own.demos)
        taken.push_back(d.profile.id);
    QDir().mkpath(userDemonstrations_);
    auto imported = resonant::demo::importPackage(folder.toStdString(), userDemonstrations_.toStdString(), taken, replace);
    if (!imported)
        return Result<QString>::failure(imported.message());
    reloadLibrary();
    const QString id = QFileInfo(QString::fromStdString(imported.value().string())).fileName();
    logInfo("demo", "demonstration package imported: " + id.toStdString());
    return id;
}

QString DemoController::resolve(const QString& path) const
{
    if (QFileInfo(path).isAbsolute())
        return path;
    // An imported demonstration's own files first, then the application's resources (RES-DEMO-030).
    if (!demoRoot_.isEmpty())
        if (const QString own = QDir(demoRoot_).absoluteFilePath(path); QFileInfo::exists(own))
            return own;
    return QDir(root_).absoluteFilePath(path);
}

bool DemoController::startProfile(const QString& id, bool attended)
{
    const LoadedDemo* d = library_.find(id.toStdString());
    if (!d) {
        logError("demo", "no demonstration profile '" + id.toStdString() + "'");
        return false;
    }
    if (d->profile.status == "planned") {
        logError("demo", "the demonstration '" + id.toStdString() + "' is planned, not implemented");
        return false;
    }
    if (running_)
        return false;
    // Checked before it runs (RES-DEMO-028): a demonstration that would fail, or could not record or write,
    // is not started, and each problem is named.
    validation_ = validate(d->sequence, &d->profile);
    if (!validation_.ok()) {
        logError("demo", "the demonstration '" + id.toStdString() + "' is not ready to run: " + validation_.summary());
        for (const ValidationIssue& i : validation_.issues)
            if (i.severity == "error")
                logError("demo", "before the run: " + i.text());
        return false;
    }
    validated_ = true;
    nextDemoRoot_ = d->origin == "imported" ? QString::fromStdString(d->root.string()) : QString();
    return start(d->sequence, &d->profile, attended);
}

bool DemoController::start(const DemoSequence& written, const DemoProfile* profile, bool attended)
{
    // Where the demonstration's files are, when it is an imported one (set by startProfile and tours).
    const QString demoRoot = std::exchange(nextDemoRoot_, QString());
    if (running_)
        return false;
    // A sequence that uses reusable components runs as the steps they become (RES-DEMO-029).
    std::vector<ComponentUse> uses;
    DemoSequence expansion;
    const bool composed = usesComponents(written);
    if (composed) {
        auto expanded = expandComponents(written, componentsOf(profile ? profile->id : std::string()), &uses);
        if (!expanded) {
            logError("demo", expanded.message());
            validated_ = false;
            return false;
        }
        expansion = expanded.take();
    }
    const DemoSequence& sequence = composed ? expansion : written;
    if (Status s = sequence.validate(); !s) {
        logError("demo", s.message());
        return false;
    }
    // A run never goes on after a calculation or a check failed (RES-DEMO-023).
    if (Status s = checkFailureBehaviour(sequence); !s) {
        logError("demo", s.message());
        return false;
    }
    // The demonstration checked before it runs (RES-DEMO-028): recorded with the run; refusing is the caller's choice.
    if (!validated_)
        validation_ = validate(sequence, profile);
    validated_ = false;
    for (const ValidationIssue& i : validation_.issues)
        logWarning("demo", "before the run: " + i.severity + " - " + i.text());
    sequence_ = sequence;
    profile_ = profile ? std::optional<DemoProfile>(*profile) : std::nullopt;
    demoRoot_ = demoRoot;
    attended_ = attended;
    stopRequested_ = false;
    paused_ = false;
    initializing_ = true;
    started_ = true;
    running_ = true;
    index_ = -1;
    run_ = DemoRun{};
    run_.validation = validation_.toJson();
    componentUses_ = json::array();
    for (const ComponentUse& u : uses)
        componentUses_.push_back(u.toJson());
    runStartedWall_ = std::chrono::system_clock::now();
    initialViewApplied_ = false;
    continuedAfter_.clear();
    focusRuns_.clear();
    budgetExpired_ = false;
    presenterByRun_ = false;
    budget_.stop();
    publishState();  // initializing (RES-DEMO-023)
    run_.profileId = profile ? profile->id : std::string();
    run_.sequenceId = sequence.id;
    run_.sequenceVersion = sequence.version;
    run_.applicationVersion = kApplicationVersion;
    run_.startedUtc = utcNowIso8601();
    run_.tour = tourInfo_;
    tourInfo_ = json::object();
    if (profile) {
        // The definition as it ran (RES-DEMO-022).
        json& d = run_.definition;
        if (!profile->objective.empty())
            d["objective"] = profile->objective;
        if (!profile->learningObjectives.empty())
            d["learningObjectives"] = profile->learningObjectives;
        if (!profile->capabilities.empty())
            d["capabilities"] = profile->capabilities;
        if (!profile->simulation.empty())
            d["simulation"] = profile->simulation;
        if (!profile->geometry.empty())
            d["geometry"] = profile->geometry;
        if (!profile->materials.empty())
            d["materials"] = profile->materials;
        if (!profile->expected.empty())
            d["expectedObservations"] = profile->expected;
        if (profile->budgetSeconds > 0.0)
            d["budgetSeconds"] = profile->budgetSeconds;
        if (!profile->verification.empty())
            d["verificationCriteria"] = static_cast<int>(profile->verification.size());
        // Which revision of the demonstration ran, the format its profile was written in, what reading it
        // through the migrations changed, and where it comes from (RES-DEMO-030).
        d["profileVersion"] = profile->profileVersion;
        d["profileFormat"] = {{"current", currentSchemaVersion(kProfileFormat)}, {"written", profile->migration.from}};
        if (profile->migration.migrated())
            d["migration"] = toJson(profile->migration);
        d["origin"] = demoRoot_.isEmpty() ? "bundled" : "imported";
    }
    pending_.reset();
    replayWait_ = false;
    replayUntil_ = -1;
    videoPath_.clear();
    const QString stamp = QString::fromStdString(run_.startedUtc).remove(QLatin1Char(':')).remove(QLatin1Char('-'));
    runDirectory_ = QDir(outputDirectory_).absoluteFilePath(qs(profile ? profile->id : sequence.id) + QLatin1Char('-') + stamp);
    QDir().mkpath(runDirectory_);
    manifestPath_.clear();
    // The narration clips are ready before the run's clock starts: preparing them is not part of the picture.
    prepareNarration();
    status_ = RecordingStatus{};
    renderMsTotal_ = renderMsMax_ = 0.0;
    progress_ = EncoderProgress{};
    progressPending_.clear();
    packagePath_.clear();
    // A presentation composition: the clean layout without the presenter's own bar, for this run.
    compositionApplied_ = false;
    if (composition_ == Composition::Presentation && !window_.presenterMode()) {
        window_.setPresenterMode(true);
        window_.setPresenterBarVisible(false);
        compositionApplied_ = true;
        for (int k = 0; k < 3; ++k)
            QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);  // laid out before the first frame
    }
    // A recording is made at its picture's size: the window is made that size for the run (RES-DEMO-020),
    // after the composition (the panels of the whole workspace keep a window taller than 1080 pixels).
    restoreSize_ = QSize();
    const bool recording = video_ || frameRate_ > 0.0;
    if (recording && recordingSize_.isValid() && window_.size() != recordingSize_ && !tourActive_) {
        restoreSize_ = window_.size();
        window_.resize(recordingSize_);
        QElapsedTimer settling;  // the window system confirms a new size when it is ready
        settling.start();
        while (window_.size() != recordingSize_ && settling.elapsed() < 1000)
            QApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 20);
        for (int k = 0; k < 3; ++k)
            QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);  // laid out at that size
    }
    if (recording && recordingSize_.isValid() && window_.size() != recordingSize_)
        noteRecordingError(QStringLiteral("the window could not be made %1 x %2 (it is %3 x %4): the frames have the window's size")
                               .arg(recordingSize_.width()).arg(recordingSize_.height()).arg(window_.width()).arg(window_.height()));
    if (video_ && frameRate_ <= 0.0) {
        frameRate_ = 30.0;  // a video needs frames
        frameRateFromVideo_ = true;
    }
    runStart_ = std::chrono::steady_clock::now();
    frameIndex_ = json::array();
    frameClock_ = FrameClock(frameRate_ > 0.0 ? frameRate_ : 30.0);
    stepStartSeconds_ = 0.0;
    stepFirstFrame_ = 0;
    owesFrame_ = false;
    holdUntil_ = -1.0;
    keyframes_ = json::array();
    visualization_ = json::array();
    datasets_ = json::array();
    shotEnds_.clear();
    spotlightSaved_.clear();
    resultsBefore_.clear();
    for (const SolverUse& use : solverUses(window_))
        resultsBefore_.insert(use.result);
    if (frameRate_ > 0.0) {
        // One frame size for a run, and for every stop of a tour (its videos are joined).
        frameSize_ = tourActive_ && tourFrameSize_.isValid() ? tourFrameSize_ : window_.size();
        tourFrameSize_ = frameSize_;
        QDir().mkpath(QDir(runDirectory_).absoluteFilePath(QStringLiteral("frames")));
        if (frameClocked()) {
            // The frame scheduler (RES-DEMO-019): the animations move with the frames, from their start.
            window_.acoustics().setFrameLocked(true);
            window_.mechanics().setFrameLocked(true);
            window_.waveAnimation().setFrameLocked(true);
            window_.bellPresentation().setFrameLocked(true);
            window_.pendulumPresentation().setFrameLocked(true);
            window_.fabricatorPresentation().setFrameLocked(true);
            window_.physicalComputing().setFrameLocked(true);
            camera_->setFrameLocked(true);
            transition_->setFrameLocked(true);
            layerAnimator().setFrameLocked(true);
            simulationAnimator().setFrameLocked(true);
            status_.recording = true;
            status_.targetFrames = estimateFrames();
            captureFrame();  // frame 0, at 0 s
            frameTick_.start(0);
        } else {
            frameTimer_.setTimerType(Qt::PreciseTimer);
            frameTimer_.start(static_cast<int>(std::lround(1000.0 / frameRate_)));
            status_.recording = true;
            status_.targetFrames = estimateFrames();
            captureFrame();
        }
    }
    logInfo("demo", "started " + (profile ? profile->id : sequence.id) + (attended ? " (presenter)" : " (unattended)"));
    recordingRun_ = video_ || frameRate_ > 0.0;
    run_.mode = std::string(toString(runModeOf(attended_, window_.presenterMode(), recordingRun_, frameClocked())));
    if (!attended_ && profile && profile->budgetSeconds > 0.0)
        budget_.start(static_cast<int>(std::lround(profile->budgetSeconds * 1000.0)));
    initializing_ = false;
    emit runStarted();
    publishState();  // ready
    scheduleStep();
    return true;
}

// --- run state, initial view, verification and failure (RES-DEMO-022, RES-DEMO-023) -------------

DemoState DemoController::derivedState() const
{
    using S = DemoState;
    if (!running_) {
        if (!started_)
            return S::NotStarted;
        if (run_.status == "completed")
            return S::Completed;
        if (run_.status == "cancelled")
            return S::Cancelled;
        return S::Failed;
    }
    if (initializing_)
        return S::Initializing;
    if (paused_)
        return S::Paused;
    if (wait_ == Wait::Presenter)
        return S::WaitingForPresenter;
    if (index_ < 0 && run_.steps.empty())
        return S::Ready;  // prepared, no step run yet (Back to the first step is still running)
    return recordingRun_ ? S::Recording : S::Running;
}

void DemoController::publishState()
{
    const DemoState s = derivedState();
    if (s != state_) {
        const auto now = std::chrono::steady_clock::now();
        if (s == DemoState::Initializing)
            stateClock_ = now;
        json change = {{"state", std::string(toString(s))},
                       {"from", std::string(toString(state_))},
                       {"seconds", std::chrono::duration<double>(now - stateClock_).count()},
                       {"utc", utcNowIso8601()}};
        if (!canTransition(state_, s)) {
            // An engine error, never accepted silently: logged and visible in the manifest.
            change["allowed"] = false;
            logError("demo", "state transition " + std::string(toString(state_)) + " -> " + std::string(toString(s)) + " is not allowed");
        }
        run_.states.push_back(std::move(change));
        state_ = s;
    }
    emit stateChanged();
}

Status DemoController::applyInitialView()
{
    initialViewApplied_ = true;
    if (!profile_)
        return Status::success();
    json applied = json::object();
    if (!profile_->camera.empty()) {
        if (isCameraShot(profile_->camera)) {
            // A bookmark or another shot as the initial view: where it ends, at once (RES-DEMO-024).
            auto shot = planShot(profile_->camera);
            if (!shot)
                return Status::failure(shot.message());
            if (!CameraDirector::apply(shot.value().end(), window_.viewport().camera()))
                return Status::failure("the initial view's camera is not a number");
            if (profile_->camera.contains("grid"))
                window_.viewport().setGridVisible(profile_->camera["grid"].get<bool>());
            if (profile_->camera.contains("axes"))
                window_.viewport().setAxesVisible(profile_->camera["axes"].get<bool>());
            window_.viewport().refresh();
        } else if (Status s = doCamera(profile_->camera); !s)
            return s;
        applied["camera"] = profile_->camera;
    }
    for (const auto& [domain, quantity] : profile_->visualization.items()) {
        if (Status s = doVisualization(json{{"domain", domain}, {"quantity", quantity}}); !s)
            return s;
        applied["visualization"][domain] = quantity;
    }
    if (!applied.empty())
        run_.definition["initialView"] = applied;
    return Status::success();
}

Result<json> DemoController::verificationSource(const VerificationCriterion& c) const
{
    if (!c.step.empty()) {
        for (auto it = run_.steps.rbegin(); it != run_.steps.rend(); ++it)
            if (it->id == c.step) {
                if (it->outcome != StepOutcome::Done)
                    return Result<json>::failure("the step '" + c.step + "' did not complete, so it has no result to check");
                return it->result;
            }
        return Result<json>::failure("the step '" + c.step + "' has not run");
    }
    QFile f(QDir(runDirectory_).absoluteFilePath(qs(c.file)));
    if (!f.open(QIODevice::ReadOnly))
        return Result<json>::failure("the run folder holds no file '" + c.file + "'");
    try {
        return json::parse(f.readAll().toStdString());
    } catch (const std::exception& e) {
        return Result<json>::failure("'" + c.file + "' is not JSON: " + e.what());
    }
}

Status DemoController::doVerify(const json& p, json& result)
{
    auto parsed = criterionFromJson(p);
    if (!parsed)
        return Status::failure(parsed.message());
    VerificationCriterion c = parsed.take();
    c.id = sequence_.steps[static_cast<size_t>(index_)].id;
    auto source = verificationSource(c);
    if (!source) {
        result = {{"id", c.id}, {"passed", false}, {"message", source.message()}};
        run_.verification.push_back(result);
        return Status::failure(source.message());
    }
    const VerificationResult r = evaluateCriterion(c, source.value());
    result = toJson(r);
    result["criterion"] = toJson(c);
    run_.verification.push_back(result);
    return r.passed ? Status::success() : Status::failure("verification failed: " + r.message);
}

Status DemoController::doMarker(const json& p, const DemoStep& step, json& result)
{
    json m = {{"name", str(p, "name")}, {"step", step.id}, {"seconds", runSeconds()}};
    if (p.contains("description"))
        m["description"] = str(p, "description");
    if (recordingRun_)
        m["frame"] = frameClock_.frames();
    run_.markers.push_back(m);
    result = m;
    return Status::success();
}

bool DemoController::beginWaitIdle(const json&, QString&)
{
    // Every calculation running now (whoever started it) must finish; event-based, bounded by the step's time limit.
    for (const JobInfo& job : window_.controller().jobs().jobs())
        if (!isFinished(job.state))
            jobs_.insert(job.id);
    if (jobs_.empty()) {
        finishStep(true, QString(), json{{"waitedFor", 0}});
        return true;
    }
    const int count = jobs_.size();
    collect_ = [count] { return json{{"waitedFor", count}}; };
    failureText_ = nullptr;
    wait_ = Wait::Jobs;
    timeout_.start(static_cast<int>(sequence_.steps[static_cast<size_t>(index_)].timeoutSeconds * 1000.0));
    connections_.append(connect(&window_.controller(), &DocumentController::jobChanged, this, [this](const JobInfo&) { checkJobs(); }));
    QTimer::singleShot(0, this, &DemoController::checkJobs);
    return true;
}

void DemoController::evaluateVerification(QString& status, QString& message)
{
    if (!profile_ || profile_->verification.empty())
        return;
    QString failed;
    for (const VerificationCriterion& c : profile_->verification) {
        json entry;
        auto source = verificationSource(c);
        if (!source)
            entry = {{"id", c.id}, {"passed", false}, {"message", source.message()}};
        else
            entry = toJson(evaluateCriterion(c, source.value()));
        entry["criterion"] = toJson(c);
        entry["profile"] = true;
        if (!entry.value("passed", false) && failed.isEmpty())
            failed = QStringLiteral("verification '%1' failed: %2").arg(qs(c.id), qs(entry.value("message", std::string())));
        run_.verification.push_back(entry);
    }
    if (!failed.isEmpty()) {
        status = QStringLiteral("failed");
        message = failed;
    }
}

void DemoController::preserveFailure(const QString& message)
{
    // The failure context (RES-DEMO-023): what failed, where, in which state, with the run's log, kept in the run folder.
    json f = {{"message", message.toStdString()}, {"utc", utcNowIso8601()}, {"state", std::string(toString(state_))}};
    for (auto it = run_.steps.rbegin(); it != run_.steps.rend(); ++it)
        if (it->outcome == StepOutcome::Failed) {
            f["step"] = it->id;
            f["action"] = it->action;
            f["stepMessage"] = it->message;
            f["operations"] = it->operations;
            for (size_t k = 0; k < sequence_.steps.size(); ++k)
                if (sequence_.steps[k].id == it->id) {
                    f["index"] = k;
                    f["params"] = sequence_.steps[k].params;
                    f["timeoutSeconds"] = sequence_.steps[k].timeoutSeconds;
                }
            break;
        }
    if (!run_.verification.empty())
        f["verification"] = run_.verification;
    json log = json::array();
    for (const LogEntry& e : Logger::global().history())
        if (e.time >= runStartedWall_)
            log.push_back(formatLogEntry(e));
    constexpr size_t kKept = 200;
    if (log.size() > kKept)
        log.erase(log.begin(), log.begin() + static_cast<std::ptrdiff_t>(log.size() - kKept));
    f["log"] = log;
    f["project"] = {{"file", run_.projectFile}, {"sha256", run_.projectSha256}};
    QFile out(QDir(runDirectory_).absoluteFilePath(QStringLiteral("failure.json")));
    if (out.open(QIODevice::WriteOnly | QIODevice::Truncate))
        out.write(QByteArray::fromStdString(f.dump(2)));
    run_.failure = {{"message", message.toStdString()}, {"file", "failure.json"}, {"logEntries", log.size()}};
    if (f.contains("step"))
        run_.failure["step"] = f["step"];
}

void DemoController::restoreSafeState()
{
    // A failed or stopped run leaves the application usable (RES-DEMO-023): what the run started is ended,
    // what it switched on is switched off; the project and its results stay as they are.
    json restored = json::array();
    window_.waveAnimation().cancel();
    window_.bellPresentation().cancel();
    window_.pendulumPresentation().cancel();
    window_.fabricatorPresentation().cancel();
    camera_->stop();
    transition_->stop();
    if (layers_)
        layers_->stop();
    if (playback_)
        playback_->stop();
    if (window_.acoustics().isAnimating()) {
        window_.acoustics().setAnimating(false);
        restored.push_back("acoustic field animation stopped");
    }
    if (window_.mechanics().isAnimating()) {
        window_.mechanics().setAnimating(false);
        restored.push_back("mechanical animation stopped");
    }
    if (presenterByRun_ && window_.presenterMode()) {
        window_.setPresenterMode(false);
        restored.push_back("presenter mode left");
    }
    presenterByRun_ = false;
    if (!restored.empty() && run_.status == "failed")
        run_.failure["restored"] = restored;
}

void DemoController::nextAfterFrame()
{
    // A frame-clocked recording shows every step in at least one frame: the scheduler takes the
    // finished step's frame first, then asks for the next step (RES-DEMO-019).
    if (running_ && frameClocked() && frameClock_.frames() == stepFirstFrame_) {
        owesFrame_ = true;
        frameTick_.start(0);
        return;
    }
    scheduleStep();
}

void DemoController::scheduleStep()
{
    // The next step runs from the event loop, so the interface stays live and
    // every event of the previous step has been delivered.
    // Only the newest request counts: Back or Next may ask again before an earlier one ran.
    const int token = ++scheduleToken_;
    QTimer::singleShot(0, this, [this, token] {
        if (!running_ || token != scheduleToken_)
            return;
        if (stopRequested_) {
            finishRun(QStringLiteral("cancelled"), QStringLiteral("stopped by the user"));
            return;
        }
        if (paused_)
            return;
        ++index_;
        if (index_ >= stepCount()) {
            finishRun(QStringLiteral("completed"), QString());
            return;
        }
        runStep();
    });
}

void DemoController::runStep()
{
    if (index_ <= replayUntil_) {
        replayStep();  // Back was used: the step has run and is shown again
        return;
    }
    const DemoStep& step = sequence_.steps[static_cast<size_t>(index_)];
    // The picture as it was, for the step's scene transition (RES-DEMO-025): taken before anything changes.
    transition_->stop();
    transitionBefore_ = step.transition.empty() ? QImage() : window_.grab().toImage();
    paceStage_ = 0;
    stepStart_ = std::chrono::steady_clock::now();
    stepStartSeconds_ = clockAt(stepStart_);
    stepFirstFrame_ = frameClock_.frames();
    StepRun record;
    record.id = step.id;
    record.action = step.action;
    record.startedUtc = utcNowIso8601();
    record.caption = step.caption;
    record.provenance = step.provenance;
    if (hasNarration(index_)) {
        // The narration as it is given: what is said, where the statement comes from, and which voice says it.
        const StepVoice& v = voices_[static_cast<size_t>(index_)];
        record.narration = {{"text", v.text.toStdString()},
                            {"provenance", narrationProvenance(step)},
                            {"source", std::string(toString(v.source))},
                            {"seconds", v.seconds},
                            {"timing", v.source == VoiceSource::None ? "reading time of the text" : "duration of the clip"},
                            {"startSeconds", stepStartSeconds_ + step.narration.delay}};
        // Its place and level in the sound, where they are not the defaults.
        const StepNarration& placed = step.narration;
        if (placed.delay != 0.0)
            record.narration["delay"] = placed.delay;
        if (placed.pauseAfter != 0.0)
            record.narration["pauseAfter"] = placed.pauseAfter;
        if (placed.volume != 1.0)
            record.narration["volume"] = placed.volume;
        if (placed.fadeIn != 0.0)
            record.narration["fadeIn"] = placed.fadeIn;
        if (placed.fadeOut != 0.0)
            record.narration["fadeOut"] = placed.fadeOut;
        if (step.notesParts.narrationSeconds > 0.0) {
            // The author's suggestion beside what the narration really takes.
            record.narration["suggestedSeconds"] = step.notesParts.narrationSeconds;
            if (v.seconds > 1.25 * step.notesParts.narrationSeconds)
                record.narration["longerThanSuggested"] = true;
        }
        if (!v.file.isEmpty())
            record.narration["file"] = v.file.toStdString();
        if (!v.engine.isEmpty()) {
            record.narration["engine"] = v.engine.toStdString();  // a name, never a path
            if (v.cached)
                record.narration["cached"] = true;  // spoken by the engine in an earlier run: the same text, the same clip
        }
        if (!v.reason.isEmpty())
            record.narration["reason"] = v.reason.toStdString();
    }
    QString missingSound;
    if (static_cast<size_t>(index_) < sounds_.size() && !sounds_[static_cast<size_t>(index_)].empty()) {
        record.sounds = sounds_[static_cast<size_t>(index_)];
        for (json& sound : record.sounds) {
            if (sound.value("source", std::string()) == "computed") {
                // A computed sound: the demonstration's calculation wrote it into the run folder in an earlier step
                // (RES-DEMO-017, RES-BELLDEMO-009). Not there is an error of the step, never a silent omission.
                const std::string output = sound.value("output", std::string());
                const QString file = QDir(runDirectory_).absoluteFilePath(qs(output));
                auto seconds = QFileInfo::exists(file) ? wavSeconds(file.toStdString()) : Result<double>::failure("no earlier step wrote it into the run folder");
                if (!seconds) {
                    missingSound = QStringLiteral("the computed sound %1 cannot be played: %2").arg(qs(output), qs(seconds.message()));
                    sound["reason"] = missingSound.toStdString();
                    continue;
                }
                sound["file"] = output;
                sound["seconds"] = seconds.value();
                // Application output of this run: which step wrote it and its digest.
                for (auto e = run_.exports.rbegin(); e != run_.exports.rend(); ++e)
                    if (e->file == output) {
                        sound["by"] = e->step;
                        sound["sha256"] = e->sha256;
                        break;
                    }
                if (!sound.contains("sha256"))
                    sound["sha256"] = sha256OfFile(file.toStdString());
                sound["applicationOutput"] = true;
            }
            if (sound.contains("file"))
                sound["startSeconds"] = stepStartSeconds_ + sound.value("offset", 0.0);  // on the run's clock
        }
    }
    record.operations = stepOperations(step);
    run_.steps.push_back(record);
    if (const std::string notes = notesText(step); !notes.empty())
        run_.notes.push_back(step.id + ": " + notes);
    // The caption is application output: shown in the status bar (and so in screenshots and frames).
    caption_ = step.caption.empty() ? QString() : QStringLiteral("[%1] %2").arg(qs(step.provenance), qs(step.caption));
    if (!caption_.isEmpty())
        window_.statusBar()->showMessage(caption_);
    showNarration(index_);
    const QString annotationProblem = showAnnotations(index_);
    if (!step.transition.empty() && !transitionBefore_.isNull())
        transition_->start(transitionBefore_, qs(step.transition.kind), step.transition.seconds, easingFromName(step.transition.easing).value_or(Easing::Smooth),
                           QColor(qs(step.transition.color)));
    transitionBefore_ = QImage();
    playComputedSounds(run_.steps.back().sounds);
    emit stepStarted(index_);
    publishState();
    if (!missingSound.isEmpty()) {
        finishStep(false, missingSound);
        return;
    }
    if (!annotationProblem.isEmpty()) {
        finishStep(false, annotationProblem);
        return;
    }
    const json& p = step.params;
    json result = json::object();
    Status status = Status::success();
    const std::string& a = step.action;
    QString error;
    if (!initialViewApplied_ && std::none_of(sequence_.steps.begin(), sequence_.steps.end(), [](const DemoStep& d) { return d.action == "open-project"; })) {
        // The profile's initial view, before the first step of a sequence that opens no project (RES-DEMO-022).
        if (Status view = applyInitialView(); !view) {
            finishStep(false, QStringLiteral("the profile's initial view: %1").arg(qs(view.message())));
            return;
        }
    }
    if (a == "open-project")
        status = doOpenProject(p, result);
    else if (a == "workspace")
        status = doWorkspace(p);
    else if (a == "select")
        status = doSelect(p);
    else if (a == "camera") {
        if (isCameraShot(p)) {
            // A shot of the camera choreography (RES-DEMO-024): it ends the step when it has played.
            if (!beginCamera(p, step, error))
                finishStep(false, error);
            return;
        }
        status = doCamera(p);
    } else if (a == "visualization")
        status = doVisualization(p);
    else if (a == "show")
        status = doShow(p);
    else if (a == "help") {
        window_.showHelp(qs(str(p, "topic")));
        result["topic"] = str(p, "topic");
    } else if (a == "capture")
        status = doCapture(p, step, result);
    else if (a == "project-action")
        status = doProjectAction(p, result);
    else if (a == "promote")
        status = doPromote(p, result);
    else if (a == "experiment-data")
        status = doExperimentData(p, result);
    else if (a == "export")
        status = doExport(p, step, result);
    else if (a == "presenter") {
        const bool on = p.value("on", true);
        if (on && !window_.presenterMode())
            presenterByRun_ = true;  // left again if the run fails (RES-DEMO-023)
        if (!on)
            presenterByRun_ = false;
        window_.setPresenterMode(on);
    } else if (a == "marker")
        status = doMarker(p, step, result);
    else if (a == "verify")
        status = doVerify(p, result);
    else if (a == "wait") {
        if (!beginWaitIdle(p, error))
            finishStep(false, error);
        return;
    }
    else if (a == "expect")
        status = checkExpect(p, result);
    else if (a == "pause") {
        const QString text = qs(str(p, "text", step.description));
        if (attended_ && pacing_ != Pacing::FollowNarration) {
            wait_ = Wait::Presenter;
            emit waitingForPresenter(index_, text);
            publishState();
            return;  // next() finishes it
        }
        result["unattended"] = true;
    } else if (a == "run") {
        if (!beginRun(p, error)) {
            finishStep(false, error);
            return;
        }
        return;
    } else if (a == "workflow") {
        if (!beginWorkflow(p, error)) {
            finishStep(false, error);
            return;
        }
        return;
    } else if (a == "python") {
        if (!beginPython(p, error)) {
            finishStep(false, error);
            return;
        }
        return;
    } else if (a == "animate") {
        if (!beginAnimate(p, step, error))
            finishStep(false, error);
        return;
    } else if (a == "bell") {
        if (!beginBell(p, step, error))
            finishStep(false, error);
        return;
    } else if (a == "pendulum") {
        if (!beginPendulum(p, step, error))
            finishStep(false, error);
        return;
    } else if (a == "fabricator") {
        if (!beginFabricator(p, step, error))
            finishStep(false, error);
        return;
    } else if (a == "playback") {
        // Scientific animation (RES-DEMO-027): it ends the step when it has played.
        if (!beginPlayback(p, step, error))
            finishStep(false, error);
        return;
    } else if (a == "layers") {
        if (isChoreography(str(p, "op"))) {
            // The visualization choreography (RES-DEMO-026): it ends the step when it has played.
            if (!beginLayers(p, step, error))
                finishStep(false, error);
            return;
        }
        status = window_.visualization().demoAction(p, result, window_);
    }
    finishStep(status.ok(), status.ok() ? QString() : qs(status.message()), result);
}

void DemoController::finishStep(bool ok, const QString& message, json result)
{
    clearWait();
    if (!running_ || index_ < 0 || index_ >= stepCount())
        return;
    const DemoStep& step = sequence_.steps[static_cast<size_t>(index_)];
    QString text = message;
    if (ok && !step.expect.empty()) {
        if (Status s = checkExpect(step.expect, result); !s) {
            ok = false;
            text = qs(s.message());
        }
    }
    if (ok && step.action == "open-project" && !initialViewApplied_) {
        // The profile's initial camera and visualization, once the project is open (RES-DEMO-022).
        if (Status s = applyInitialView(); !s) {
            ok = false;
            text = QStringLiteral("the profile's initial view: %1").arg(qs(s.message()));
        }
    }
    // The caption is on show again once the action is done (a calculation writes its own status meanwhile).
    if (!caption_.isEmpty())
        window_.statusBar()->showMessage(caption_);
    // The step's own pace and the narration's (RES-DEMO-013, RES-DEMO-025) decide when it is complete.
    if (ok && !stopRequested_) {
        pending_ = Pending{text, std::move(result)};
        paceStage_ = 0;
        advancePace();
        return;
    }
    completeStep(ok, text, std::move(result));
}

double DemoController::leastSeconds(int index) const
{
    // How long a step is shown at least, on the run's clock: its fixed pace, its scene transition and its
    // annotations shown for a time.
    const DemoStep& step = sequence_.steps[static_cast<size_t>(index)];
    double least = step.pace.mode == "fixed" ? step.pace.seconds : 0.0;
    if (!step.transition.empty())
        least = std::max(least, step.transition.seconds / transition_->timeScale());
    for (const StepAnnotation& a : step.annotations)
        if (a.seconds > 0.0)
            least = std::max(least, a.at + a.seconds);
    return least;
}

void DemoController::waitFor(std::function<bool()> holds, const QString& what)
{
    // Event-based: checked whenever a calculation or the project changes, and every 200 ms for what has no
    // event of its own (the console); bounded by what is left of the step's time limit.
    condition_ = std::move(holds);
    conditionText_ = what;
    wait_ = Wait::Condition;
    const DemoStep& step = sequence_.steps[static_cast<size_t>(index_)];
    const double used = std::chrono::duration<double>(std::chrono::steady_clock::now() - stepStart_).count();
    timeout_.start(static_cast<int>(std::max(1.0, (step.timeoutSeconds - used) * 1000.0)));
    const auto check = [this] {
        if (running_ && wait_ == Wait::Condition && condition_ && condition_())
            QTimer::singleShot(0, this, [this] {
                if (running_ && wait_ == Wait::Condition)
                    advancePace();
            });
    };
    connections_.append(connect(&window_.controller(), &DocumentController::jobChanged, this, [check](const JobInfo&) { check(); }));
    connections_.append(connect(&window_.controller(), &DocumentController::sceneChanged, this, [check](const resonant::SceneEvent&) { check(); }));
    connections_.append(connect(&window_.controller(), &DocumentController::documentStateChanged, this, check));
    connections_.append(connect(&window_.controller(), &DocumentController::projectReplaced, this, check));
    conditionPoll_.start();
    publishState();
}

void DemoController::advancePace()
{
    if (!running_ || !pending_ || index_ < 0 || index_ >= stepCount())
        return;
    const DemoStep& step = sequence_.steps[static_cast<size_t>(index_)];
    if (wait_ == Wait::Condition) {
        // What it waited for holds: the wait ends (its connections and its limit with it).
        for (const auto& c : connections_)
            disconnect(c);
        connections_.clear();
        timeout_.stop();
        conditionPoll_.stop();
        condition_ = nullptr;
        wait_ = Wait::None;
    }
    if (paceStage_ == 0) {
        paceStage_ = 1;
        if (step.pace.mode == "condition") {
            const json until = step.pace.until;
            const auto holds = [this, until] {
                json ignored;
                return checkExpect(until, ignored).ok();
            };
            if (!holds()) {
                waitFor(holds, QStringLiteral("the condition %1").arg(qs(until.dump())));
                return;
            }
        } else if (step.pace.mode == "calculation") {
            // A demonstration never goes on before a calculation it needs has finished.
            const auto idle = [this] {
                for (const JobInfo& job : window_.controller().jobs().jobs())
                    if (!isFinished(job.state))
                        return false;
                return true;
            };
            if (!idle()) {
                waitFor(idle, QStringLiteral("every running calculation to finish"));
                return;
            }
        }
    }
    if (paceStage_ == 1) {
        paceStage_ = 2;
        double least = leastSeconds(index_);
        if (hasNarration(index_) && pacing_ == Pacing::FollowNarration)
            least = std::max(least, holdSeconds(index_));
        const double remaining = least - (runSeconds() - stepStartSeconds_);  // on the run's clock
        if (remaining > 0.01) {
            wait_ = Wait::Narration;
            startHold(remaining);
            publishState();
            return;  // the end of the hold goes on
        }
    }
    if (paceStage_ == 2) {
        paceStage_ = 3;
        const bool narrated = hasNarration(index_) && pacing_ == Pacing::WaitForNext && attended_ && step.action != "pause";
        if (narrated || (step.pace.mode == "presenter" && attended_)) {
            wait_ = Wait::Presenter;
            emit waitingForPresenter(index_, narrated ? narration_ : qs(step.description.empty() ? step.id : step.description));
            publishState();
            return;  // next() completes it
        }
    }
    Pending p = std::move(*pending_);
    pending_.reset();
    completeStep(true, p.text, std::move(p.result));
}

void DemoController::recordStep(bool ok, const QString& text, json result)
{
    const DemoStep& step = sequence_.steps[static_cast<size_t>(index_)];
    StepRun& record = run_.steps.back();
    record.outcome = ok ? StepOutcome::Done : (stopRequested_ ? StepOutcome::Cancelled : StepOutcome::Failed);
    record.message = text.toStdString();
    record.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - stepStart_).count();
    record.result = std::move(result);
    noteKeyframes(step);
    logInfo("demo", step.id + ": " + std::string(toString(record.outcome)) + (text.isEmpty() ? "" : " - " + text.toStdString()));
    emit stepFinished(index_, ok, text);
    publishState();
}

void DemoController::completeStep(bool ok, const QString& text, json result)
{
    const DemoStep& step = sequence_.steps[static_cast<size_t>(index_)];
    recordStep(ok, text, std::move(result));
    if (!ok && stopRequested_) {
        finishRun(QStringLiteral("cancelled"), QStringLiteral("stopped by the user"));
        return;
    }
    if (!ok && (step.onFailure == FailureBehaviour::Stop || !mayContinueAfterFailure(step))) {
        finishRun(QStringLiteral("failed"), QStringLiteral("step '%1' failed: %2").arg(qs(step.id), text));
        return;
    }
    if (!ok)
        continuedAfter_.append(qs(step.id));  // allowed to continue, and said so when the run ends (RES-DEMO-023)
    nextAfterFrame();
}

void DemoController::finishRun(const QString& requestedStatus, const QString& requestedMessage)
{
    clearWait();
    budget_.stop();
    QString status = requestedStatus, message = requestedMessage;
    if (status == QLatin1String("cancelled") && budgetExpired_ && profile_) {
        status = QStringLiteral("failed");
        message = QStringLiteral("the run exceeded its time budget of %1 s").arg(profile_->budgetSeconds);
    }
    if (status == QLatin1String("completed"))
        evaluateVerification(status, message);  // a wrong number fails the demonstration (RES-DEMO-022)
    if (status == QLatin1String("completed") && !continuedAfter_.isEmpty() && message.isEmpty())
        message = QStringLiteral("completed, but these steps failed and the run went on as they allow: %1").arg(continuedAfter_.join(QStringLiteral(", ")));
    if (status != QLatin1String("completed")) {
        window_.waveAnimation().cancel();  // a calculation the run started in the background ends with it
        soundPlayer_->stop();
    }
    stopHold();
    wait_ = Wait::None;
    pending_.reset();
    replayWait_ = false;
    paused_ = false;
    hideNarration();
    annotationClock_.stop();
    transition_->stop();
    window_.annotationOverlay().setCallouts({});
    // Steps never reached are recorded as skipped (a failed run shows where it stopped).
    for (int k = static_cast<int>(run_.steps.size()); k < stepCount(); ++k) {
        StepRun skipped;
        skipped.id = sequence_.steps[static_cast<size_t>(k)].id;
        skipped.action = sequence_.steps[static_cast<size_t>(k)].action;
        skipped.outcome = StepOutcome::Skipped;
        run_.steps.push_back(skipped);
    }
    run_.status = status.toStdString();
    run_.message = message.toStdString();
    run_.finishedUtc = utcNowIso8601();
    if (status == QLatin1String("failed"))
        preserveFailure(message);
    if (status != QLatin1String("completed"))
        restoreSafeState();
    finishFrames();
    writeReproduction();
    recordRecording();
    if (!caption_.isEmpty())
        window_.statusBar()->clearMessage();
    caption_.clear();
    // The video is part of the run: it is assembled before the run is reported finished.
    if (video_ && beginVideo())
        return;
    concludeRun();
}

void DemoController::concludeRun()
{
    running_ = false;
    paused_ = false;
    wait_ = Wait::None;
    publishState();  // completed, failed or cancelled, recorded before the manifest is written
    if (frameRateFromVideo_) {
        frameRate_ = 0.0;
        frameRateFromVideo_ = false;
    }
    if (restoreSize_.isValid()) {
        window_.resize(restoreSize_);  // the size the recording took the window from, before its panels come back
        QElapsedTimer settling;
        settling.start();
        while (window_.size() != restoreSize_ && settling.elapsed() < 1000)
            QApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 20);
        restoreSize_ = QSize();
    }
    status_.recording = status_.encoding = false;
    if (compositionApplied_) {
        window_.setPresenterMode(false);  // the user's layout comes back
        compositionApplied_ = false;
    }
    // The field animations follow their own timers again (RES-DEMO-019).
    window_.acoustics().setFrameLocked(false);
    window_.mechanics().setFrameLocked(false);
    window_.bellPresentation().setFrameLocked(false);
    window_.pendulumPresentation().setFrameLocked(false);
    window_.fabricatorPresentation().setFrameLocked(false);
    window_.physicalComputing().setFrameLocked(false);
    camera_->setFrameLocked(false);
    transition_->setFrameLocked(false);
    if (layers_)
        layers_->setFrameLocked(false);
    if (playback_) {
        // The clock's statement and graph belong to the run: they go with it.
        playback_->setFrameLocked(false);
        playback_->close();
    }
    const QString status = qs(run_.status), message = qs(run_.message);
    writeCaptions();
    manifestPath_ = QDir(runDirectory_).absoluteFilePath(QStringLiteral("run-manifest.json"));
    exportManifest(manifestPath_);
    writePackage();  // after the manifest it copies; it records itself in the manifest
    emit recordingProgress();
    logInfo("demo", "finished " + run_.sequenceId + ": " + run_.status + (message.isEmpty() ? "" : " - " + message.toStdString()));
    emit runFinished(status, message);
    publishState();
    if (looping_ && status == QLatin1String("completed") && !tourActive_) {
        // Looping (RES-DEMO-025): again from the beginning, until Stop or looping is switched off.
        QTimer::singleShot(0, this, [this] {
            if (looping_ && !running_)
                restart();
        });
    }
    if (!tourActive_ || tourAt_ < 0 || tourAt_ >= static_cast<int>(tourStops_.size()))
        return;
    // A stop of a tour: recorded, then the next one (a stop that did not complete ends the tour).
    const QDir tourFolder(tourDirectory_);
    json stop = {{"demo", tourStops_[static_cast<size_t>(tourAt_)].entry.demo},
                 {"status", run_.status},
                 {"message", run_.message},
                 {"manifest", tourFolder.relativeFilePath(manifestPath_).toStdString()},
                 {"voice", run_.narration.value("voice", std::string("none"))}};
    if (run_.video.value("status", std::string()) == "written") {
        const QString video = tourFolder.relativeFilePath(videoPath_);
        stop["video"] = video.toStdString();
        tourVideos_.append(video);
        tourSeconds_ += run_.video.value("seconds", 0.0);
        if (run_.captions.contains("file"))
            stop["captions"] = tourFolder.relativeFilePath(QDir(runDirectory_).absoluteFilePath(qs(run_.captions.value("file", std::string())))).toStdString();
        tourVideosHaveAudio_ = tourVideosHaveAudio_ && run_.video.value("audio", false);
    } else if (!run_.video.empty())
        stop["videoMissing"] = run_.video.value("reason", std::string());
    tourRecord_["stops"].push_back(stop);
    if (run_.status != "completed") {
        finishTour(status, QStringLiteral("stopped at '%1': %2").arg(qs(run_.profileId), message));
        return;
    }
    QTimer::singleShot(0, this, [this] {
        if (tourActive_ && !running_)
            advanceTour();
    });
}

bool DemoController::exportManifest(const QString& path) const
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    f.write(QByteArray::fromStdString(toJson(run_).dump(2)));
    return true;
}

void DemoController::next()
{
    if (wait_ == Wait::Presenter || wait_ == Wait::Narration) {
        // Next also cuts a narration short: the presenter decides.
        const bool presenter = wait_ == Wait::Presenter;
        stopHold();
        wait_ = Wait::None;
        voicePlayer_->stop();
        paused_ = false;  // Next is also the way on from a pause
        if (replayWait_) {
            replayWait_ = false;
            scheduleStep();
        } else if (pending_) {
            Pending p = std::move(*pending_);
            pending_.reset();
            completeStep(true, p.text, std::move(p.result));
        } else if (presenter) {
            json result = {{"presenter", "continued"}};
            finishStep(true, QString(), result);
        }
    } else if (paused_)
        resume();
}

void DemoController::endHold()
{
    if (!running_ || wait_ != Wait::Narration)
        return;
    wait_ = Wait::None;
    if (replayWait_) {
        replayWait_ = false;
        scheduleStep();
    } else if (pending_) {
        advancePace();  // the hold is over: the presenter may still be awaited (RES-DEMO-025)
    }
}

void DemoController::pause()
{
    if (running_ && !paused_) {
        paused_ = true;
        publishState();
    }
}

void DemoController::resume()
{
    if (running_ && paused_) {
        paused_ = false;
        publishState();
        if (wait_ == Wait::None)
            scheduleStep();
    }
}

void DemoController::stop()
{
    if (!running_) {
        if (tourJoin_)
            tourJoin_->kill();  // its end concludes the tour as cancelled
        return;
    }
    stopRequested_ = true;
    soundPlayer_->stop();
    if (wait_ == Wait::Video) {
        if (encoder_)
            encoder_->kill();  // its end concludes the run; the partial file is removed
        return;
    }
    if (replayWait_ || pending_) {
        // The step's own action is done: it stays done, and the run ends as cancelled.
        stopHold();
        wait_ = Wait::None;
        if (pending_) {
            Pending p = std::move(*pending_);
            pending_.reset();
            stopRequested_ = false;  // the step is recorded as it ended
            recordStep(true, p.text, std::move(p.result));
            stopRequested_ = true;
        }
        replayWait_ = false;
        finishRun(QStringLiteral("cancelled"), QStringLiteral("stopped by the user"));
        return;
    }
    if (wait_ == Wait::Jobs) {
        for (const Id& id : jobs_)
            window_.controller().cancelJob(id);
        return;  // the cancelled job ends the step
    }
    if (wait_ == Wait::Python) {
        window_.pythonSession().interrupt();
        return;
    }
    if (wait_ == Wait::Presenter) {
        wait_ = Wait::None;
        finishStep(false, QStringLiteral("stopped by the user"));
        return;
    }
    if (wait_ == Wait::Animation) {
        window_.waveAnimation().cancel();  // a calculation ends the step itself, as cancelled
        window_.bellPresentation().cancel();
        window_.pendulumPresentation().cancel();
        window_.fabricatorPresentation().cancel();
        camera_->stop();
        transition_->stop();
        if (layers_)
            layers_->stop();
        if (playback_)
            playback_->stop();
        const std::string op = str(sequence_.steps[static_cast<size_t>(index_)].params, "op");
        if (!window_.waveAnimation().isPreparing() || (op != "prepare" && op != "await")) {
            wait_ = Wait::None;
            finishStep(false, QStringLiteral("stopped by the user"));
        }
        return;
    }
    if (paused_) {
        paused_ = false;
        finishRun(QStringLiteral("cancelled"), QStringLiteral("stopped by the user"));
    }
    // Otherwise the scheduled next step sees the request.
}

bool DemoController::restart()
{
    if (running_)
        return false;
    if (sequence_.steps.empty())
        return false;
    const DemoSequence s = sequence_;
    const std::optional<DemoProfile> p = profile_;
    nextDemoRoot_ = demoRoot_;  // an imported demonstration runs again from its own folder (RES-DEMO-030)
    return start(s, p ? &*p : nullptr, attended_);
}

void DemoController::clearWait()
{
    for (const auto& c : connections_)
        disconnect(c);
    connections_.clear();
    timeout_.stop();
    jobs_.clear();
    jobFailure_.clear();
    needSignal_ = false;
    signalSeen_ = false;
    collect_ = nullptr;
    failureText_ = nullptr;
    pythonRequest_ = 0;
    conditionPoll_.stop();
    condition_ = nullptr;
    if (wait_ != Wait::Presenter && wait_ != Wait::Narration && wait_ != Wait::Video)
        wait_ = Wait::None;
}

// --- immediate actions -------------------------------------------------------

Status DemoController::doOpenProject(const json& p, json& result)
{
    QString path = resolve(qs(str(p, "path")));
    if (!QFileInfo::exists(path))
        return Status::failure("the project " + str(p, "path") + " does not exist");
    run_.projectSha256 = sha256OfFile(path.toStdString());
    if (p.value("copyToRunDirectory", false)) {
        // Work on a copy in the run's folder: data a step stores next to the
        // project (measurements) never lands among the bundled examples.
        const QString copy = QDir(runDirectory_).absoluteFilePath(QFileInfo(path).fileName());
        QFile::remove(copy);
        if (!QFile::copy(path, copy))
            return Status::failure("the project could not be copied into the run folder");
        QFile::setPermissions(copy, QFile::permissions(copy) | QFileDevice::WriteOwner);
        path = copy;
    }
    if (Status s = window_.openProjectFile(path); !s)
        return s;
    window_.statusBar()->clearMessage();
    run_.projectFile = str(p, "path");  // as given (relative to the resource root): no private paths
    run_.projectId = window_.controller().project().id.str();
    const json& ext = window_.controller().project().extensions;
    for (const char* key : {"acoustics", "mechanics", "electromagnetics", "fdtd"})
        if (ext.contains(key))
            run_.simulation[key] = ext[key];
    result = {{"project", run_.projectFile}, {"sha256", run_.projectSha256}, {"objects", window_.controller().scene().objectCount()}};
    return Status::success();
}

Status DemoController::doWorkspace(const json& p)
{
    if (p.contains("windowSize") && p["windowSize"].is_array() && p["windowSize"].size() == 2) {
        window_.showNormal();
        window_.resize(p["windowSize"][0].get<int>(), p["windowSize"][1].get<int>());
    }
    const QString panel = qs(str(p, "panel"));
    if (p.value("only", false) || p.contains("docks")) {
        // A consistent arrangement: only the listed docks (and the panel) are shown.
        QSet<QString> keep;
        for (const auto& d : p.value("docks", json::array()))
            keep.insert(dockNames().value(qs(d.get<std::string>()), qs(d.get<std::string>())));
        keep.insert(dockNames().value(panel, panel));
        if (window_.presenterMode() && !compositionApplied_)
            keep.insert(QStringLiteral("presenterDock"));  // not in a recording's presentation composition
        for (QDockWidget* d : window_.findChildren<QDockWidget*>())
            if (d->parentWidget() == &window_ || d->isFloating())
                d->setVisible(keep.contains(d->objectName()));
    }
    // Dock sizes for a consistent arrangement: {"python": 380} (height of a
    // bottom dock, width of a side dock), applied after the docks are shown.
    for (const char* key : {"dockHeights", "dockWidths"})
        if (p.contains(key) && p[key].is_object()) {
            const bool heights = std::string(key) == "dockHeights";
            QTimer::singleShot(0, this, [this, sizes = p[key], heights] {
                for (const auto& [name, size] : sizes.items())
                    if (QDockWidget* d = dockFor(window_, qs(name)))
                        window_.resizeDocks({d}, {size.get<int>()}, heights ? Qt::Vertical : Qt::Horizontal);
            });
        }
    if (panel.isEmpty() || panel == QLatin1String("viewport"))
        return Status::success();
    QDockWidget* dock = dockFor(window_, panel);
    if (!dock)
        return Status::failure("no workspace panel '" + panel.toStdString() + "'");
    dock->show();
    dock->raise();
    return doShow(p);
}

Status DemoController::doShow(const json& p)
{
    const QString panel = qs(str(p, "panel"));
    const QString tab = qs(str(p, "tab"));
    if (!panel.isEmpty())
        if (QDockWidget* dock = dockFor(window_, panel)) {
            dock->show();
            dock->raise();
        }
    if (!tab.isEmpty()) {
        if (panel == QLatin1String("acoustics"))
            window_.acousticsPanel().showTab(tab);
        else if (panel == QLatin1String("mechanics"))
            window_.mechanicsPanel().showTab(tab);
        else if (panel == QLatin1String("em"))
            window_.emPanel().showTab(tab);
        else if (panel == QLatin1String("optimization"))
            window_.optimizationPanel().showTab(tab);
        else if (panel == QLatin1String("accounting")) {
            if (!window_.accountingPanel().showTab(tab))
                return Status::failure("the Accounting panel has no tab '" + tab.toStdString() + "' (flows, checks, breakdown, forces, history, junctions)");
        } else if (panel == QLatin1String("laboratory")) {
            if (!window_.laboratoryPanel().showTab(tab))
                return Status::failure("the Laboratory panel has no tab '" + tab.toStdString() + "' (study, data, compare, calibrate, report)");
        } else if (panel == QLatin1String("matter")) {
            // The architecture and stack first: a tab shows what is selected.
            if (p.contains("architecture"))
                window_.matterPanel().selectArchitecture(qs(str(p, "architecture")));
            if (p.contains("stack") && !window_.matterPanel().selectStack(qs(str(p, "stack"))))
                return Status::failure("the architecture has no stack '" + str(p, "stack") + "'");
            if (!window_.matterPanel().showTab(tab))
                return Status::failure("the Matter panel has no tab '" + tab.toStdString() + "' (Regions, Stack, Analyze, Manufacture, Explore, 3D View, Workspace, History, Compare)");
        } else if (panel == QLatin1String("optics")) {
            // The Optical Engineering workspace (REQ-CHAT-20261206-007).
            if (!window_.opticsPanel().showTab(tab))
                return Status::failure("the Optical Engineering workspace has no tab '" + tab.toStdString() +
                                       "' (Configuration, Scene, Target, Design, Solver, View)");
        } else
            return Status::failure("the panel '" + panel.toStdString() + "' has no tabs to show");
    }
    if (p.contains("result")) {
        const int index = p["result"].get<int>();
        const int item = p.value("item", 0);
        const std::string domain = str(p, "domain", panel.toStdString());
        if (domain == "mechanics") {
            if (index >= static_cast<int>(window_.mechanics().results().size()))
                return Status::failure("there is no mechanical result " + std::to_string(index));
            window_.mechanics().display(index, item);
        } else if (domain == "em") {
            if (index >= static_cast<int>(window_.electromagnetics().results().size()))
                return Status::failure("there is no electromagnetic field result " + std::to_string(index));
            window_.electromagnetics().display(index);
        } else
            return Status::failure("results of '" + domain + "' cannot be chosen by index");
    }
    // The acoustic field's colour scale (REQ-AUTO-20261206-002): "scaleToPoint" makes it absolute, its top the pressure
    // the displayed field has at that probe or target - an array's focus - so the focus is seen; next to the elements the
    // field is stronger and saturates. Normalized to the field's largest value, the top was the pressure next to an
    // element and Demonstration F's focus was dark.
    if (panel == QLatin1String("acoustics") && p.contains("scaleToPoint")) {
        const std::string point = str(p, "scaleToPoint");
        if (!window_.acoustics().displayedResult())
            return Status::failure("no acoustic field is displayed to scale to '" + point + "'");
        double top = -1.0;
        for (const auto& report : window_.acoustics().pointReports(true))
            if (report.objectId.str() == point)
                top = std::abs(report.pressure);
        if (top < 0.0)
            return Status::failure("the displayed acoustic field has no probe or target '" + point + "'");
        if (!(top > 0.0))
            return Status::failure("the pressure at '" + point + "' is zero: it cannot be the top of the colour scale");
        window_.acoustics().setNormalization(AcousticController::Normalization::Absolute, top);
    }
    // The Adaptive Systems panel (REQ-CHAT-20261128-132): a view of its result, and the time shared by its time-based views.
    if (panel == QLatin1String("adaptive") && p.contains("view")) {
        AdaptivePanel& adaptive = window_.adaptivePanel();
        const QString view = qs(str(p, "view"));
        if (!adaptive.viewChoices().contains(view))
            return Status::failure("the adaptive result has no view '" + view.toStdString() + "'");
        adaptive.selectView(view);
        if (p.contains("time") && p["time"].is_number())
            adaptive.setTime(p["time"].get<double>());
    }
    // The Physical Computing Studio (REQ-CHAT-20261128-152): a view of its result, the field's plane, frame or playback.
    if (panel == QLatin1String("computing")) {
        PhysicalComputingPanel& studio = window_.physicalComputingPanel();
        if (p.contains("view")) {
            const QString view = qs(str(p, "view"));
            if (!studio.viewChoices().contains(view))
                return Status::failure("the physical computing result has no view '" + view.toStdString() + "'");
            studio.selectView(view);
        }
        if (p.contains("plane") && !studio.selectFieldPlane(qs(str(p, "plane"))))
            return Status::failure("the full-wave result has no field plane '" + str(p, "plane") + "'");
        if (p.contains("frame") && p["frame"].is_number()) {
            const int count = studio.fieldFrameCount();
            if (count == 0)
                return Status::failure("there is no full-wave field to show");
            const int f = p["frame"].get<int>();
            studio.showFieldFrame(f < 0 ? count + f : std::min(f, count - 1));
        }
        if (p.contains("play"))
            studio.playField(p["play"].get<bool>());
    }
    // The Field-Programmable Materials Studio (REQ-CHAT-20261128-162, Demo S): a section, a computed dataset in the viewport.
    if (panel == QLatin1String("fpcm")) {
        FpcmPanel& studio = window_.fpcmPanel();
        if (p.contains("section") && !studio.showSection(qs(str(p, "section"))))
            return Status::failure("the field-programmable materials studio has no section '" + str(p, "section") + "'");
        if (p.contains("dataset")) {
            QString why;
            if (!studio.showDataset(qs(str(p, "dataset")), &why))
                return Status::failure("the dataset '" + str(p, "dataset") + "' was not shown: " + why.toStdString());
        }
    }
    // The Distributed Physical Systems Studio (REQ-CHAT-20261128-179, Demo U): a section, a node in the inspector.
    if (panel == QLatin1String("distributed")) {
        DistributedPanel& studio = window_.distributedPanel();
        if (p.contains("section") && !studio.showSection(qs(str(p, "section"))))
            return Status::failure("the distributed systems studio has no section '" + str(p, "section") + "'");
        if (p.contains("node"))
            studio.selectNode(qs(str(p, "node")));
        if (p.contains("dataset")) {
            QString why;
            if (!studio.showDataset(qs(str(p, "dataset")), &why))
                return Status::failure("the dataset '" + str(p, "dataset") + "' was not shown: " + why.toStdString());
        }
    }
    // The Programmable Structures panel (REQ-CHAT-20261128-141): a view by name, computed when shown.
    if (panel == QLatin1String("programmable") && p.contains("view")) {
        QString why;
        if (!window_.programmablePanel().showView(qs(str(p, "view")), p, &why))
            return Status::failure("the programmable view '" + str(p, "view") + "' could not be shown: " + why.toStdString());
    }
    // The Energy Harvester workspace (REQ-CHAT-20261128-121): a device, a section, the instant's phase, the style; and the
    // workspace's own buttons that calculate nothing - keep the device as a revision, add its optimization problem.
    if (panel == QLatin1String("energy-harvester")) {
        EnergyHarvesterPanel& h = window_.energyHarvesterPanel();
        if (p.contains("device") && !h.selectDevice(qs(str(p, "device"))))
            return Status::failure("the project has no energy harvester '" + str(p, "device") + "'");
        if (p.contains("section") && !h.showSection(qs(str(p, "section"))))
            return Status::failure("the workspace has no section '" + str(p, "section") + "'");
        if (p.contains("style"))
            h.setStyle(qs(str(p, "style")));
        if (p.contains("phase") && p["phase"].is_number())
            h.setPhase(p["phase"].get<int>());
        if (p.contains("keepRevision")) {
            const int before = h.rows("revision");
            h.setRevisionLabel(qs(str(p, "keepRevision")));
            h.keepRevision();
            if (h.rows("revision") != before + 1)
                return Status::failure("the revision was not kept: " + h.statusText().toStdString());
        }
        if (p.value("optimizationTemplate", false)) {
            const size_t before = window_.optimization().workspace().problems.size();
            h.templateButton()->click();
            if (window_.optimization().workspace().problems.size() != before + 1)
                return Status::failure("the optimization problem was not added: " + window_.optimizationPanel().statusText().toStdString());
        }
        // A dataset of the computed scene drawn in the viewport (RES-REH-038).
        if (p.contains("dataset")) {
            QString why;
            if (!h.showDataset(qs(str(p, "dataset")), &why))
                return Status::failure("the scene's dataset '" + str(p, "dataset") + "' is not shown: " + why.toStdString());
        }
    }
    // The Accounting panel (REQ-CHAT-20261128-052): a study, a series by name, a family.
    if (panel == QLatin1String("accounting")) {
        AccountingPanel& acc = window_.accountingPanel();
        if (p.contains("study"))
            acc.selectStudy(qs(str(p, "study")));
        if (p.contains("family"))
            acc.selectFamily(qs(str(p, "family")));
        if (p.contains("series") && !acc.selectSeries(qs(str(p, "series"))))
            return Status::failure("the accounting result has no series '" + str(p, "series") + "'");
    }
    // The Laboratory panel (REQ-CHAT-20261128-051): a study and a dataset (an id or {"role"}), shown as they are.
    if (panel == QLatin1String("laboratory")) {
        LaboratoryPanel& lab = window_.laboratoryPanel();
        if (p.contains("study"))
            lab.selectStudy(qs(str(p, "study")));
        if (p.contains("dataset")) {
            const QString id = laboratoryDataset(lab, p, "dataset");
            if (id.isEmpty() || !lab.selectDatasetId(id))
                return Status::failure("the study has no dataset " + p["dataset"].dump());
        }
    }
    // The Functional Structures panel (REQ-CHAT-20261128-049): a structure, and one of its last result's curves by id.
    if (panel == QLatin1String("functional")) {
        FunctionalPanel& f = window_.functionalPanel();
        if (p.contains("structure")) {
            f.selectStructure(qs(str(p, "structure")));
            if (f.currentStructure() != qs(str(p, "structure")))
                return Status::failure("the project has no functional structure '" + str(p, "structure") + "'");
        }
        if (p.contains("curve")) {
            const int index = static_cast<int>(f.curveChoices().indexOf(qs(str(p, "curve"))));
            if (index < 0)
                return Status::failure("the structure's result has no curve '" + str(p, "curve") + "' (analyse it first)");
            f.showCurve(index);
            showFunctionalPlot(f);
        }
    }
    if (p.contains("pattern3d") && p["pattern3d"].get<bool>()) {
        if (!window_.emPanel().calculatePattern() || !window_.emPanel().showPattern3D())
            return Status::failure("the 3D pattern could not be shown: " + window_.emPanel().patternText().toStdString());
    }
    return Status::success();
}

Status DemoController::doSelect(const json& p)
{
    const auto id = objectId(window_.controller().project(), str(p, "object"));
    if (!id)
        return Status::failure("the project has no object '" + str(p, "object") + "'");
    window_.controller().select(*id);
    return Status::success();
}

Status DemoController::doCamera(const json& p)
{
    ViewportWidget& v = window_.viewport();
    const std::string preset = str(p, "preset");
    if (preset == "front")
        v.viewFront();
    else if (preset == "top")
        v.viewTop();
    else if (preset == "right")
        v.viewRight();
    else if (preset == "reset" || preset == "iso")
        v.resetCamera();
    else if (preset == "frame-all")
        v.frameAll();
    else if (preset == "frame-selection")
        v.frameSelection();
    else if (!preset.empty())
        return Status::failure("unknown camera preset '" + preset + "'");
    auto& cam = v.camera();
    if (p.contains("yaw"))
        cam.yaw = p["yaw"].get<double>() * kPi / 180.0;
    if (p.contains("pitch"))
        cam.pitch = p["pitch"].get<double>() * kPi / 180.0;
    if (p.contains("distance"))
        cam.distance = p["distance"].get<double>();
    if (p.contains("zoom"))
        cam.distance *= p["zoom"].get<double>();
    if (p.contains("target") && p["target"].is_array() && p["target"].size() == 3)
        cam.target = Vec3(p["target"][0].get<double>(), p["target"][1].get<double>(), p["target"][2].get<double>());
    if (p.contains("grid"))
        v.setGridVisible(p["grid"].get<bool>());
    if (p.contains("axes"))
        v.setAxesVisible(p["axes"].get<bool>());
    v.refresh();
    return Status::success();
}

// --- the camera choreography (RES-DEMO-024, ADR-000305) -------------------------------------------

std::shared_ptr<const CameraScene> DemoController::cameraScene() const
{
    auto scene = std::make_shared<CameraScene>();
    ViewportWidget& v = window_.viewport();
    scene->bounds = v.sceneBounds();  // rebuilds the drawn frame (and its pickables) when it is stale
    scene->aspect = v.height() > 0 ? static_cast<double>(v.width()) / v.height() : 16.0 / 9.0;
    const auto& pickables = v.bridge().pickables();
    const Scene& sc = window_.controller().scene();
    const QList<Id>& selection = window_.controller().selection();
    sc.forEach([&](const SceneObject& o) {
        if (sc.isRoot(o) || !sc.isEffectivelyVisible(o))
            return;
        CameraSceneObject object;
        object.name = o.state.name;
        object.id = o.id().str();
        object.type = o.type();
        // What is drawn for it: its own surface first (the bridge draws it before any decoration).
        for (const SceneRenderBridge::Pickable& pick : pickables) {
            if (!(pick.id == o.id()) || !pick.mesh)
                continue;
            if (!object.mesh) {
                object.mesh = pick.mesh;
                object.model = pick.model;
            }
            const Aabb local = pick.mesh->bounds();
            for (int corner = 0; corner < 8 && local.isValid(); ++corner)
                object.box.extend(transformPoint(pick.model, Vec3((corner & 1) ? local.max.x() : local.min.x(), (corner & 2) ? local.max.y() : local.min.y(),
                                                                 (corner & 4) ? local.max.z() : local.min.z())));
        }
        if (!object.box.isValid() && o.state.geometry) {
            // Not drawn with its own surface just now (a domain shows something in its place, such as a
            // mode shape): its engineering geometry, placed in the world.
            object.mesh = std::make_shared<TriangleMesh>(o.state.geometry->tessellate());
            object.model = sc.worldMatrix(o);
            const Aabb local = object.mesh->bounds();
            for (int corner = 0; corner < 8 && local.isValid(); ++corner)
                object.box.extend(transformPoint(object.model, Vec3((corner & 1) ? local.max.x() : local.min.x(), (corner & 2) ? local.max.y() : local.min.y(),
                                                                   (corner & 4) ? local.max.z() : local.min.z())));
        }
        if (!object.box.isValid())
            return;
        // A solid is a shape of its own; regions (domains of a calculation) and markers are not.
        const std::string& type = o.type();
        object.solid = o.state.geometry.has_value() && !(type.size() >= 7 && type.compare(type.size() - 7, 7, ".region") == 0);
        bool selected = false;
        for (const SceneObject* node = &o; node && !sc.isRoot(*node); node = node->parent())
            selected = selected || selection.contains(node->id());
        if (selected) {
            scene->selection.extend(object.box.min);
            scene->selection.extend(object.box.max);
        }
        scene->objects.push_back(std::move(object));
    });
    // The field shown, by magnitude (at most about 200 000 samples: a coarser stride for larger grids).
    const render::ComplexFieldGrid& grid = v.shownField();
    if (!grid.empty()) {
        const long long total = static_cast<long long>(grid.nu) * grid.nv * std::max(grid.nw, 1);
        const int stride = static_cast<int>(std::max(1.0, std::ceil(std::cbrt(static_cast<double>(total) / 200000.0))));
        const int nw = std::max(grid.nw, 1);
        for (int k = 0; k < nw; k += stride)
            for (int j = 0; j < grid.nv; j += stride)
                for (int i = 0; i < grid.nu; i += stride) {
                    const size_t index = static_cast<size_t>(i) + static_cast<size_t>(grid.nu) * (static_cast<size_t>(j) + static_cast<size_t>(grid.nv) * static_cast<size_t>(k));
                    const Vec3 position = grid.origin + (grid.nu > 1 ? static_cast<double>(i) / (grid.nu - 1) : 0.0) * grid.axisU +
                                          (grid.nv > 1 ? static_cast<double>(j) / (grid.nv - 1) : 0.0) * grid.axisV +
                                          (nw > 1 ? static_cast<double>(k) / (nw - 1) : 0.0) * grid.axisW;
                    scene->field.push_back({position, static_cast<double>(std::abs(grid.samples[index]))});
                }
        scene->fieldName = "the field shown";
    }
    return scene;
}

std::vector<CameraBookmark> DemoController::cameraBookmarks() const
{
    std::vector<CameraBookmark> all = library_.bookmarks;
    all.insert(all.end(), userBookmarks_.begin(), userBookmarks_.end());
    all.insert(all.end(), sequence_.bookmarks.begin(), sequence_.bookmarks.end());
    return all;
}

void DemoController::setUserBookmarkFile(const QString& file)
{
    userBookmarkFile_ = file;
    loadUserBookmarks();
}

void DemoController::loadUserBookmarks()
{
    userBookmarks_.clear();
    QFile file(userBookmarkFile_);
    if (userBookmarkFile_.isEmpty() || !file.exists())
        return;
    if (!file.open(QIODevice::ReadOnly)) {
        logWarning("demo", "the camera bookmarks " + QFileInfo(userBookmarkFile_).fileName().toStdString() + " could not be read");
        return;
    }
    const json doc = json::parse(file.readAll().toStdString(), nullptr, false);
    auto bookmarks = bookmarkLibraryFromJson(doc);
    if (!bookmarks) {
        logWarning("demo", "the user's camera bookmarks: " + bookmarks.message());
        return;
    }
    userBookmarks_ = bookmarks.take();
    for (CameraBookmark& b : userBookmarks_)
        b.origin = "user";
}

bool DemoController::saveCameraBookmark(const QString& id, const QString& name, QString* error)
{
    CameraBookmark b;
    b.id = id.trimmed().toStdString();
    b.name = name.trimmed().toStdString();
    b.state = CameraDirector::stateOf(window_.viewport().camera());
    b.origin = "user";
    if (Status s = b.validate(); !s) {
        if (error)
            *error = qs(s.message());
        return false;
    }
    std::vector<CameraBookmark> saved = userBookmarks_;
    std::erase_if(saved, [&](const CameraBookmark& other) { return other.id == b.id; });
    saved.push_back(b);
    QDir().mkpath(QFileInfo(userBookmarkFile_).absolutePath());
    QFile file(userBookmarkFile_);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write(QByteArray::fromStdString(bookmarkLibraryToJson(saved).dump(1))) < 0) {
        if (error)
            *error = tr("the bookmarks file could not be written");
        return false;
    }
    userBookmarks_ = std::move(saved);
    return true;
}

bool DemoController::goToBookmark(const QString& id, double seconds, QString* error)
{
    const auto fail = [&](const QString& why) {
        if (error)
            *error = why;
        return false;
    };
    if (running_)
        return fail(tr("a demonstration is running: its own steps move the camera"));
    json p = {{"bookmark", id.toStdString()}};
    if (seconds > 0.0)
        p["seconds"] = seconds;
    else
        p["transition"] = "cut";
    auto shot = planShot(p);
    if (!shot)
        return fail(qs(shot.message()));
    const CameraSafetyReport report = checkShot(shot.value());
    if (!report.ok)
        return fail(tr("the move is not safe: %1").arg(qs(report.violations.front())));
    camera_->play(shot.take());
    return true;
}

Result<CameraShot> DemoController::planShot(const json& p) const
{
    CameraPlanContext context;
    context.current = CameraDirector::stateOf(window_.viewport().camera());
    context.scene = cameraScene();
    context.bookmarks = cameraBookmarks();
    return planCameraShot(p, context);
}

bool DemoController::beginCamera(const json& p, const DemoStep& step, QString& error)
{
    auto planned = planShot(p);
    if (!planned) {
        error = QStringLiteral("camera: %1").arg(qs(planned.message()));
        return false;
    }
    CameraShot shot = planned.take();
    const CameraSafetyReport report = checkShot(shot);
    json result = {{"shot", shot.describe()}, {"safety", report.toJson()}};
    if (!report.ok) {
        // A shot that is not safe never plays: the step fails and says why (RES-DEMO-024).
        std::string why;
        for (const std::string& v : report.violations)
            why += (why.empty() ? "" : "; ") + v;
        finishStep(false, QStringLiteral("the camera shot is not safe: %1").arg(qs(why)), result);
        return true;
    }
    ViewportWidget& v = window_.viewport();
    if (p.contains("grid"))
        v.setGridVisible(p["grid"].get<bool>());
    if (p.contains("axes"))
        v.setAxesVisible(p["axes"].get<bool>());
    shotEnds_[index_] = shot.end();
    if (!(shot.seconds > 0.0)) {
        camera_->play(std::move(shot));  // a cut: applied at once
        finishStep(true, QString(), result);
        return true;
    }
    wait_ = Wait::Animation;
    timeout_.start(static_cast<int>(step.timeoutSeconds * 1000.0));
    connections_.append(connect(camera_, &CameraDirector::finished, this, [this, result] {
        // From the event loop, so the shot's last camera is on screen before the next step starts.
        QTimer::singleShot(0, this, [this, result] {
            if (!running_ || wait_ != Wait::Animation)
                return;
            wait_ = Wait::None;
            finishStep(true, QString(), result);
        });
    }));
    camera_->play(std::move(shot));
    publishState();
    return true;
}

// --- the visualization choreography (RES-DEMO-026, ADR-000307) ----------------------------------------

LayerAnimator& DemoController::layerAnimator()
{
    if (!layers_) {
        layers_ = new LayerAnimator(window_.visualization(), this);
        layers_->setFrameLocked(running_ && frameClocked());
    }
    return *layers_;
}

// --- scientific animation (RES-DEMO-027, ADR-000309) ----------------------------------------------------

SimulationAnimator& DemoController::simulationAnimator()
{
    if (!playback_) {
        playback_ = new SimulationAnimator(window_, this);
        playback_->setFrameLocked(running_ && frameClocked());
    }
    return *playback_;
}

bool DemoController::beginPlayback(const json& p, const DemoStep& step, QString& error)
{
    SimulationAnimator& animator = simulationAnimator();
    if (str(p, "op") == "close") {
        animator.close();
        finishStep(true, QString(), json{{"op", "close"}});
        return true;
    }
    if (Status s = animator.play(p); !s) {
        error = qs(s.message());
        return false;
    }
    wait_ = Wait::Animation;
    timeout_.start(static_cast<int>(step.timeoutSeconds * 1000.0));
    connections_.append(connect(&animator, &SimulationAnimator::finished, this, [this] {
        QTimer::singleShot(0, this, [this] {
            if (!running_ || wait_ != Wait::Animation)
                return;
            wait_ = Wait::None;
            const QString problem = playback_ ? playback_->problem() : QString();
            finishStep(problem.isEmpty(), problem.isEmpty() ? QString() : QStringLiteral("a view left the simulation clock: %1").arg(problem),
                       playback_ ? playback_->record() : json::object());
        });
    }));
    publishState();
    return true;
}

bool DemoController::beginLayers(const json& p, const DemoStep& step, QString& error)
{
    namespace vis = resonant::visualization;
    VisualizationWorkspace& workspace = window_.visualization();
    const std::string op = str(p, "op");
    const double seconds = p.value("seconds", 0.0);
    const Easing easing = easingFromName(p.value("easing", std::string("smooth"))).value_or(Easing::Smooth);
    json result = {{"op", op}};
    // Plays transitions and ends the step when they have played (at once when they take no time).
    const auto play = [&](std::vector<LayerTween> tweens) {
        json described = json::array();
        for (const LayerTween& t : tweens)
            described.push_back(t.describe());
        result["transitions"] = described;
        LayerAnimator& animator = layerAnimator();
        if (!(seconds > 0.0)) {
            animator.play(std::move(tweens));
            if (!animator.problem().isEmpty()) {
                error = animator.problem();
                return false;
            }
            finishStep(true, QString(), result);
            return true;
        }
        wait_ = Wait::Animation;
        timeout_.start(static_cast<int>(step.timeoutSeconds * 1000.0));
        connections_.append(connect(&animator, &LayerAnimator::finished, this, [this, result] {
            QTimer::singleShot(0, this, [this, result] {
                if (!running_ || wait_ != Wait::Animation)
                    return;
                wait_ = Wait::None;
                const QString problem = layers_ ? layers_->problem() : QString();
                finishStep(problem.isEmpty(), problem, result);
            });
        }));
        animator.play(std::move(tweens));
        publishState();
        return true;
    };
    if (op == "animate") {
        const vis::Layer* layer = workspace.stack().find(str(p, "layer"));
        if (!layer) {
            error = QStringLiteral("the visualization has no layer '%1'").arg(qs(str(p, "layer")));
            return false;
        }
        json merged = vis::toJson(*layer);
        const json set = p.value("set", json::object());  // named: items() of a temporary would dangle
        for (const auto& [key, value] : set.items()) {
            if (value.is_object() && merged.contains(key) && merged[key].is_object())
                merged[key].update(value);  // a nested setting (the scale) keeps what it does not name
            else
                merged[key] = value;
        }
        auto target = vis::layerFromJson(merged);
        if (!target) {
            error = qs(target.message());
            return false;
        }
        if (Status s = workspace.stack().check(target.value(), workspace.registry()); !s) {
            error = qs(s.message());
            return false;
        }
        auto tween = planLayerTween(*layer, target.value(), seconds, easing);
        if (!tween) {
            error = qs(tween.message());
            return false;
        }
        return play({tween.take()});
    }
    if (op == "spotlight") {
        std::vector<LayerTween> tweens;
        if (p.value("off", false)) {
            // Back to what the spotlight dimmed: each layer that is still there, as it was.
            if (spotlightSaved_.empty()) {
                error = QStringLiteral("no spotlight is on");
                return false;
            }
            for (const vis::Layer& saved : spotlightSaved_)
                if (const vis::Layer* now = workspace.stack().find(saved.id))
                    if (auto t = planLayerTween(*now, saved, seconds, easing))
                        tweens.push_back(t.take());
            result["restored"] = static_cast<int>(tweens.size());
            spotlightSaved_.clear();
            return play(std::move(tweens));
        }
        const std::vector<std::string> keep = p.value("layers", std::vector<std::string>{});
        auto targets = spotlightTargets(workspace.stack().layers(), keep, p.value("dim", 0.15));
        if (!targets) {
            error = qs(targets.message());
            return false;
        }
        if (spotlightSaved_.empty())
            spotlightSaved_ = workspace.stack().layers();  // what the first spotlight found, restored when it is switched off
        const auto& layers = workspace.stack().layers();
        for (size_t k = 0; k < layers.size(); ++k)
            if (vis::toJson(layers[k]) != vis::toJson(targets.value()[k]))
                if (auto t = planLayerTween(layers[k], targets.value()[k], seconds, easing))
                    tweens.push_back(t.take());
        result["kept"] = keep;
        result["dimmed"] = static_cast<int>(tweens.size());
        return play(std::move(tweens));
    }
    if (op == "sync") {
        // One simulation time for every view, checked: each visible layer's frame and data source.
        const double time = p.value("time", 0.0);
        workspace.setTime(time);
        const SyncReport report = synchronize(workspace.stack(), workspace.registry(), time, str(p, "source"), p.value("allShared", false));
        result["sync"] = report.toJson();
        json readouts = json::array();
        const json points = p.value("readouts", json::array());
        for (const json& at : points) {
            const vis::Probe probed = workspace.probe(Vec3(at[0].get<double>(), at[1].get<double>(), at[2].get<double>()));
            json readings = json::array();
            for (const vis::ProbeReading& r : probed.readings)
            {
                json values = json::array();
                for (std::size_t i = 0; i < r.values.size(); ++i)
                    values.push_back({{"label", i < r.labels.size() ? r.labels[i] : std::string()}, {"re", r.values[i].real()}, {"im", r.values[i].imag()}});
                readings.push_back({{"dataset", r.dataset}, {"quantity", r.quantity}, {"unit", r.unit}, {"source", r.source}, {"valid", r.valid},
                                    {"time", r.time}, {"values", values}});
            }
            readouts.push_back({{"at", at}, {"readings", readings}});
        }
        if (!points.empty())
            result["readouts"] = readouts;
        std::string problems;
        for (const std::string& problem : report.problems)
            problems += (problems.empty() ? "" : "; ") + problem;
        finishStep(report.ok(), report.ok() ? QString() : QStringLiteral("the views do not agree: %1").arg(qs(problems)), result);
        return true;
    }
    if (op == "compare") {
        // From one saved state to another: the first state's picture taken, the second shown, and the
        // picture (never the data) carried from one to the other with their names.
        const std::string from = str(p, "from"), to = str(p, "to");
        if (!workspace.state(from) || !workspace.state(to)) {
            error = QStringLiteral("the visualization has no saved state '%1'").arg(qs(workspace.state(from) ? to : from));
            return false;
        }
        if (Status s = workspace.restoreState(from); !s) {
            error = qs(s.message());
            return false;
        }
        QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
        const QImage before = window_.grab().toImage();
        if (Status s = workspace.restoreState(to); !s) {
            error = qs(s.message());
            return false;
        }
        const std::string mode = p.value("mode", std::string("dissolve"));
        QStringList labels;
        const json names = p.value("labels", json::array());
        for (const json& n : names)
            labels.append(qs(n.get<std::string>()));
        result.update({{"from", from}, {"to", to}, {"mode", mode}, {"seconds", seconds}});
        if (mode == "cut" || !(seconds > 0.0)) {
            finishStep(true, QString(), result);
            return true;
        }
        wait_ = Wait::Animation;
        timeout_.start(static_cast<int>(step.timeoutSeconds * 1000.0));
        connections_.append(connect(transition_, &TransitionOverlay::finished, this, [this, result] {
            QTimer::singleShot(0, this, [this, result] {
                if (!running_ || wait_ != Wait::Animation)
                    return;
                wait_ = Wait::None;
                finishStep(true, QString(), result);
            });
        }));
        transition_->start(before, qs(mode), seconds, easing, QColor(Qt::black), labels);
        publishState();
        return true;
    }
    // ensemble: a coordinated combination of layers, added together or not at all
    std::vector<vis::Layer> layers;
    const json specs = p.value("layers", json::array());
    for (const json& spec : specs) {
        auto layer = vis::layerFromJson(spec);
        if (!layer) {
            error = qs(layer.message());
            return false;
        }
        if (Status s = workspace.stack().check(layer.value(), workspace.registry()); !s) {
            error = QStringLiteral("the ensemble's layer '%1': %2").arg(qs(layer.value().id), qs(s.message()));
            return false;
        }
        layers.push_back(layer.take());
    }
    if (p.value("replace", false))
        workspace.clearLayers();
    json added = json::array(), techniques = json::array();
    for (vis::Layer& layer : layers) {
        const std::string technique(vis::toString(layer.technique));
        auto id = workspace.addLayer(std::move(layer));
        if (!id) {
            // Not all of it: none of it.
            for (const json& done : added)
                (void)workspace.removeLayer(done.get<std::string>());
            error = qs(id.message());
            return false;
        }
        added.push_back(id.value());
        techniques.push_back(technique);
    }
    result["layers"] = added;
    result["techniques"] = techniques;
    finishStep(true, QString(), result);
    return true;
}

void DemoController::showLayersAgain(const json& p)
{
    namespace vis = resonant::visualization;
    VisualizationWorkspace& workspace = window_.visualization();
    const std::string op = str(p, "op");
    if (op == "sync")
        workspace.setTime(p.value("time", 0.0));
    else if (op == "compare")
        (void)workspace.restoreState(str(p, "to"));
    else if (op == "animate") {
        if (const vis::Layer* layer = workspace.stack().find(str(p, "layer"))) {
            json merged = vis::toJson(*layer);
            const json set = p.value("set", json::object());
            for (const auto& [key, value] : set.items()) {
                if (value.is_object() && merged.contains(key) && merged[key].is_object())
                    merged[key].update(value);
                else
                    merged[key] = value;
            }
            if (auto target = vis::layerFromJson(merged))
                (void)workspace.updateLayer(target.value());
        }
    }
    // A spotlight and an ensemble changed the stack when they ran; shown again, the stack is as it is.
}

Status DemoController::doVisualization(const json& p)
{
    const std::string domain = str(p, "domain", "acoustics");
    const std::string q = str(p, "quantity");
    if (domain == "acoustics") {
        using Q = render::FieldQuantity;
        static const std::map<std::string, Q> quantities = {{"magnitude", Q::Magnitude}, {"phase", Q::Phase}, {"instantaneous", Q::Instantaneous},
                                                            {"intensity", Q::RelativeIntensity}, {"decibels", Q::Decibels}};
        if (!q.empty()) {
            const auto it = quantities.find(q);
            if (it == quantities.end())
                return Status::failure("unknown acoustic quantity '" + q + "'");
            window_.acoustics().setQuantity(it->second);
        }
        if (p.contains("animate"))
            window_.acoustics().setAnimating(p["animate"].get<bool>());
    } else if (domain == "mechanics") {
        using Q = MechanicsController::Quantity;
        static const std::map<std::string, Q> quantities = {{"displacement", Q::DisplacementMagnitude}, {"normal", Q::NormalComponent},
                                                            {"x", Q::X}, {"y", Q::Y}, {"z", Q::Z}, {"velocity", Q::VelocityMagnitude},
                                                            {"acceleration", Q::AccelerationMagnitude}, {"von-mises", Q::VonMises}};
        if (!q.empty()) {
            const auto it = quantities.find(q);
            if (it == quantities.end())
                return Status::failure("unknown mechanical quantity '" + q + "'");
            window_.mechanics().setQuantity(it->second);
        }
        if (p.contains("animate"))
            window_.mechanics().setAnimating(p["animate"].get<bool>());
    } else if (domain == "em") {
        using Q = EmController::Quantity;
        static const std::map<std::string, Q> quantities = {{"magnitude", Q::Magnitude}, {"phase", Q::Phase}, {"instantaneous", Q::Instantaneous},
                                                            {"decibels", Q::Decibels}};
        if (!q.empty()) {
            const auto it = quantities.find(q);
            if (it == quantities.end())
                return Status::failure("unknown electromagnetic quantity '" + q + "'");
            window_.electromagnetics().setQuantity(it->second);
        }
    } else
        return Status::failure("unknown visualization domain '" + domain + "'");
    window_.viewport().refresh();
    return Status::success();
}

Status DemoController::doProjectAction(const json& p, json& result)
{
    const std::string id = str(p, "id");
    if (!automation::ActionRegistry::instance().knows(id))
        return Status::failure("unknown action '" + id + "'");
    auto copy = deserializeProject(serializeProject(window_.controller().project()));
    if (!copy)
        return Status::failure(copy.message());
    const json outputs = json::object();
    automation::ActionContext context{*copy.value().project, nullptr, outputs, runDirectory_.toStdString()};
    auto out = automation::ActionRegistry::instance().run(id, context, p.value("params", json::object()));
    if (!out)
        return Status::failure(id + ": " + out.message());
    result = out.value();
    return window_.applyProjectCopy(*copy.value().project, QStringLiteral("Demo: ") + qs(id));
}

Status DemoController::doPromote(const json& p, json& result)
{
    const auto w = window_.optimization().workspace();
    if (w.runs.empty())
        return Status::failure("there is no optimization run to promote from");
    const auto& run = w.runs.back();
    std::string candidate = str(p, "candidate", "best");
    if (candidate == "best") {
        if (!run.best)
            return Status::failure("the last run has no best feasible candidate");
        candidate = run.candidates[*run.best].id;
    }
    if (Status s = window_.optimization().promote(run.runId, candidate); !s)
        return s;
    result = {{"run", run.runId}, {"candidate", candidate}};
    return Status::success();
}

Status DemoController::doExperimentData(const json& p, json& result)
{
    const std::string op = str(p, "op");
    const std::string experiment = str(p, "experiment");
    ExperimentsController& x = window_.experiments();
    if (op == "import-touchstone") {
        const QString file = resolve(qs(str(p, "file")));
        if (Status s = x.importTouchstone(file, experiment); !s)
            return s;
        const auto records = x.measurements(experiment);
        if (records.empty())
            return Status::failure("the import produced no measurement");
        result = {{"measurement", records.back().id}, {"file", str(p, "file")}};
        window_.experimentsPanel().selectExperiment(experiment);
        return Status::success();
    }
    if (op == "compare") {
        std::string measurement = str(p, "measurement");
        if (measurement.empty()) {
            const auto records = x.measurements(experiment);
            if (records.empty())
                return Status::failure("the experiment has no measurement to compare");
            measurement = records.back().id;
        }
        auto c = x.compareWithSimulation(experiment, measurement);
        if (!c)
            return Status::failure(c.message());
        result = {{"kind", c.value().kind}, {"simulated", c.value().simulatedLabel}, {"metrics", c.value().metrics}, {"note", c.value().note}};
        return Status::success();
    }
    return Status::failure("unknown experiment-data operation '" + op + "'");
}

// A read-only call of the automation contract, its JSON response written into the run folder:
// the numbers a recording shows, exported by the same dispatch path every client uses.
Status DemoController::doExport(const json& p, const DemoStep& step, json& result)
{
#ifdef RESONANT_HAVE_AUTOMATION_API
    std::string method = str(p, "method");
    if (method.empty())
        return Status::failure("an export names a method");
    if (method.front() != '/')
        method = "/resonant.v1." + (method.find('/') == std::string::npos ? method : method.substr(0, method.find('/'))) +
                 (method.find('/') == std::string::npos ? std::string() : method.substr(method.find('/')));
    resonant::automation_api::Dispatcher dispatcher(window_.controller().session(), {}, static_cast<std::uint32_t>(resonant::services::Permission::Read));
    bool known = false;
    for (const auto& m : dispatcher.methods())
        if (m.method == method) {
            known = true;
            if (m.permission != resonant::services::Permission::Read || m.mutating)
                return Status::failure("an export only reads: " + method + " changes the project or needs more than read permission");
        }
    if (!known)
        return Status::failure("the automation contract has no method " + method);
    const json request = p.value("request", json::object());
    const auto reply = resonant::automation_api::callJson(dispatcher, method, request.dump(), resonant::services::Interface::Gui);
    if (reply.status != 0)
        return Status::failure(method + " answered status " + std::to_string(reply.status) + ": " + reply.json.substr(0, 300));
    const QString file = QDir(runDirectory_).absoluteFilePath(qs(str(p, "file")));
    QFile out(file);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return Status::failure("the export could not be written");
    const QByteArray bytes = QByteArray::fromStdString(json::parse(reply.json).dump(2));
    out.write(bytes);
    out.close();
    RunExport e;
    e.step = step.id;
    e.file = str(p, "file");
    e.method = method;
    e.sha256 = sha256OfFile(file.toStdString());
    e.bytes = static_cast<std::uint64_t>(bytes.size());
    run_.exports.push_back(e);
    result = {{"file", e.file}, {"method", method}, {"bytes", e.bytes}, {"sha256", e.sha256}};
    return Status::success();
#else
    (void)p;
    (void)step;
    (void)result;
    return Status::failure("this build has no automation API: exports are not available");
#endif
}

void DemoController::keepOverlaysOnTop()
{
    AnnotationOverlay& callouts = window_.annotationOverlay();
    NarrationOverlay& narration = window_.narrationOverlay();
    if (!callouts.isVisible() || !callouts.parentWidget())
        return;
    // On top already when only the narration, or nothing shown, follows it among its siblings.
    const QObjectList& siblings = callouts.parentWidget()->children();
    bool covered = false;
    for (qsizetype i = siblings.indexOf(&callouts) + 1; i < siblings.size() && !covered; ++i)
        if (siblings[i] != &narration && siblings[i]->isWidgetType() && static_cast<QWidget*>(siblings[i])->isVisible())
            covered = true;
    if (!covered)
        return;
    callouts.raise();
    if (narration.isVisible())
        narration.raise();
}

void DemoController::captureFrame(bool final)
{
    // A recorded presentation moves by the time since the previous captured frame, which is how long the video
    // holds that frame: the presentation runs on the video's clock and its stated playback rate is the video's.
    // On the frame clock the scheduler moves it by exactly 1 / fps before it asks for the frame (RES-DEMO-019).
    if (running_ && frameRate_ > 0.0 && !frameClocked() && window_.waveAnimation().frameLocked())
        window_.waveAnimation().advanceToFrame();
    if ((!running_ && !final) || frameRate_ <= 0.0)
        return;
    const int index = static_cast<int>(frameIndex_.size());
    const QString name = QStringLiteral("frame-%1.png").arg(index, 6, 10, QLatin1Char('0'));
    QElapsedTimer drawn;  // drawing and saving this frame (RES-DEMO-020)
    drawn.start();
    QImage image = window_.grab().toImage();
    if (image.size() != frameSize_ && frameSize_.isValid()) {
        // A video needs one frame size: a window that changed size is scaled into the first frame's size, centred.
        QImage canvas(frameSize_, QImage::Format_RGB32);
        canvas.fill(Qt::black);
        const QImage scaled = image.scaled(frameSize_, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        QPainter painter(&canvas);
        painter.drawImage((frameSize_.width() - scaled.width()) / 2, (frameSize_.height() - scaled.height()) / 2, scaled);
        painter.end();
        image = canvas;
    }
    const QString path = QDir(runDirectory_).absoluteFilePath(QStringLiteral("frames/") + name);
    if (!image.save(path))
        noteRecordingError(QStringLiteral("frame %1 could not be saved (is the disk full?)").arg(index));
    const double drawing = static_cast<double>(drawn.nsecsElapsed()) * 1e-6;
    status_.renderMilliseconds = drawing;
    renderMsTotal_ += drawing;
    renderMsMax_ = std::max(renderMsMax_, drawing);
    status_.outputBytes += QFileInfo(path).size();
    const bool clocked = frameClocked();
    const double t = clocked ? frameClock_.now() : std::chrono::duration<double>(std::chrono::steady_clock::now() - runStart_).count();
    const std::string stepId = index_ < 0 ? std::string("start") : index_ >= stepCount() || final ? std::string("end") : sequence_.steps[static_cast<size_t>(index_)].id;
    // What was in the picture: the viewport and the panels that were visible (plots, tables, numbers).
    json views = json::array();
    if (window_.viewport().isVisible())
        views.push_back("viewport");
    for (const QDockWidget* dock : window_.findChildren<QDockWidget*>())
        if (dock->isVisible() && !dock->visibleRegion().isEmpty())
            views.push_back(dock->objectName().toStdString());
    json frame = {{"frame", name.toStdString()}, {"seconds", t}, {"step", stepId}, {"caption", caption_.toStdString()}, {"views", views}};
    if (window_.narrationOverlay().isVisible())
        frame["narration"] = true;
    if (const int callouts = window_.annotationOverlay().isVisible() ? window_.annotationOverlay().calloutCount() : 0; callouts > 0)
        frame["annotations"] = callouts;
    // From where the scene was seen; on the frame clock also the picture's fingerprint and the
    // simulated time shown, so two recordings can be compared frame by frame (RES-DEMO-019). A camera
    // that is not a number is not recorded: the frame has no pose and the recording says so.
    if (json pose = cameraPose(); !pose.is_null())
        frame["camera"] = std::move(pose);
    else
        noteRecordingError(QStringLiteral("frame %1: the camera is not a number, so no pose is recorded for it").arg(index));
    if (clocked) {
        const QImage pixels = image.convertToFormat(QImage::Format_RGB32);
        QCryptographicHash hash(QCryptographicHash::Sha256);
        for (int y = 0; y < pixels.height(); ++y)
            hash.addData(QByteArrayView(reinterpret_cast<const char*>(pixels.constScanLine(y)), static_cast<qsizetype>(pixels.width()) * 4));
        frame["sha256"] = hash.result().toHex().toStdString();
        const WaveAnimationController& animation = window_.waveAnimation();
        if (animation.hasExperiment() && animation.hasResults())
            frame["simulationSeconds"] = animation.simulationTime();
    }
    frameIndex_.push_back(frame);
    if (clocked)
        frameClock_.tick();
    status_.frame = static_cast<int>(frameIndex_.size());
    status_.pictureSeconds = t;
    status_.recordingSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - runStart_).count();
    status_.simulationSeconds = frame.contains("simulationSeconds") ? frame["simulationSeconds"].get<double>() : -1.0;
    emit frameCaptured(index, t);
    emit recordingProgress();
}

void DemoController::finishFrames()
{
    if (!frameTimer_.isActive() && frameIndex_.empty())
        return;
    frameTimer_.stop();
    frameTick_.stop();
    captureFrame(true);  // the final state
    const QString index = QDir(runDirectory_).absoluteFilePath(QStringLiteral("frames/frames.json"));
    QFile f(index);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(QByteArray::fromStdString(json{{"fps", frameRate_}, {"frames", frameIndex_}}.dump(1)));
    // Every frame once, in order, at its time (REQ-CHAT-20261128-056).
    const FrameIndexCheck frameCheck = checkFrameIndex(json{{"fps", frameRate_}, {"frames", frameIndex_}}, frameClocked());
    for (const std::string& problem : frameCheck.problems)
        noteRecordingError(QStringLiteral("the frames were checked and ") + qs(problem));
    run_.frames = {{"fps", frameRate_}, {"count", frameIndex_.size()}, {"folder", "frames"}, {"index", "frames/frames.json"},
                   {"check", frameCheck.toJson()},
                   {"size", json::array({frameSize_.width(), frameSize_.height()})},
                   {"composition", composition_ == Composition::Presentation ? "presentation: the clean layout (viewport, narration, callouts and the panels a step shows)"
                                                                            : "workspace: the whole window"},
                   {"content", "each frame is the application's own window as drawn at that moment: the 3D viewport, plots, tables and "
                               "numerical panels, the narration and callouts; the index lists the views visible in each frame"},
                   {"clock", std::string(toString(clock_))},
                   {"note", frameClocked() ? "taken by the frame scheduler: frame k is at k / fps on the run's clock, each one when the previous one "
                                             "was saved; calculations take no time on that clock, holds and animations are counted in frames and "
                                             "no frame is dropped; every frame has the window's size at the start"
                                           : "captured at the nominal rate, each frame's actual time in the index; every frame has the window's size at the "
                                             "start (a resized window is scaled into it, centred)"}};
}

// --- the frame scheduler (RES-DEMO-019) ----------------------------------------------------

double DemoController::runSeconds() const
{
    return clockAt(std::chrono::steady_clock::now());
}

double DemoController::clockAt(std::chrono::steady_clock::time_point t) const
{
    // On the frame clock the run's time is the frames taken; otherwise the wall clock since the start.
    return frameClocked() ? frameClock_.now() : std::chrono::duration<double>(t - runStart_).count();
}

void DemoController::startHold(double seconds)
{
    if (frameClocked()) {
        holdUntil_ = frameClock_.now() + seconds;  // counted in frames by the scheduler
        frameTick_.start(0);
    } else
        holdTimer_.start(static_cast<int>(std::ceil(seconds * 1000.0)));
}

void DemoController::stopHold()
{
    holdTimer_.stop();
    holdUntil_ = -1.0;
}

void DemoController::frameTick()
{
    // One frame at a time: the next is asked for only when this one is saved. The clock runs while a
    // step is shown for its duration (a narration's hold, an animation playing, a finished step's own
    // frame); while a calculation runs or the presenter is awaited it stands still.
    if (!running_ || !frameClocked())
        return;
    WaveAnimationController& animation = window_.waveAnimation();
    const bool holding = wait_ == Wait::Narration && holdUntil_ >= 0.0;
    if (holding && frameClock_.reached(holdUntil_)) {
        holdUntil_ = -1.0;
        endHold();
        frameTick_.start(0);
        return;
    }
    BellPresentationController& bell = window_.bellPresentation();
    PendulumPresentationController& pendulum = window_.pendulumPresentation();
    FabricatorPresentationController& fabricator = window_.fabricatorPresentation();
    const bool playing = (wait_ == Wait::Animation && (animation.segmentActive() || bell.segmentActive() || pendulum.segmentActive() ||
                                                        fabricator.segmentActive() || camera_->active() ||
                                                        (layers_ && layers_->active()) || (playback_ && playback_->active()))) ||
                         transition_->active();
    if (!holding && !playing && !owesFrame_) {
        frameTick_.start(10);  // the clock stands still: look again soon
        return;
    }
    // Rendering a frame takes no time from the step's limit nor from the run's time budget: the limit
    // bounds the action and the budget the run's calculations and waits, and on this clock both move
    // only frame by frame (RES-DEMO-022: a recording slower than real time is not failed for that).
    const int limitLeft = timeout_.isActive() ? timeout_.remainingTime() : -1;
    const int budgetLeft = budget_.isActive() ? budget_.remainingTime() : -1;
    const double frame = 1.0 / frameRate_;
    if (playing && animation.segmentActive())
        animation.advance(frame);
    if (playing && bell.segmentActive())
        bell.advance(frame);
    if (playing && pendulum.segmentActive())
        pendulum.advance(frame);
    if (playing && fabricator.segmentActive())
        fabricator.advance(frame);
    if (playing && camera_->active())
        camera_->advance(frame);
    if (transition_->active())
        transition_->advance(frame);
    if (playing && layers_ && layers_->active())
        layers_->advance(frame);
    if (playing && playback_ && playback_->active())
        playback_->advance(frame);
    window_.acoustics().advanceAnimation(frame);
    window_.mechanics().advanceAnimation(frame);
    window_.physicalComputing().advancePlayback(frame);  // the Studio's full-wave field (REQ-AUTO-20261206-007)
    // Laid out as it is now (a step may just have shown or hidden a panel).
    QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
    if (index_ >= 0 && window_.annotationOverlay().timed())
        window_.annotationOverlay().setTime(frameClock_.now() + frame - stepStartSeconds_);  // the time of the frame taken now
    keepOverlaysOnTop();
    captureFrame();
    if (limitLeft >= 0 && timeout_.isActive())
        timeout_.start(limitLeft);
    if (budgetLeft >= 0 && budget_.isActive())
        budget_.start(budgetLeft);
    if (owesFrame_) {
        owesFrame_ = false;
        scheduleStep();
    }
    if (running_ && !frameTick_.isActive())
        frameTick_.start(0);
}

json DemoController::cameraPose() const
{
    // Null for a camera that is not a number (a NaN or an infinity in any of its numbers): such a
    // pose is never recorded (REQ-CHAT-20261204-001).
    if (!CameraDirector::stateOf(window_.viewport().camera()).finite())
        return nullptr;
    const render::CameraPose pose = render::CameraPose::of(window_.viewport().camera());
    return {{"yaw", pose.yaw * 180.0 / kPi}, {"pitch", pose.pitch * 180.0 / kPi}, {"distance", pose.distance},
            {"target", json::array({pose.target.x(), pose.target.y(), pose.target.z()})}, {"fov", window_.viewport().camera().verticalFov * 180.0 / kPi}};
}

void DemoController::noteKeyframes(const DemoStep& step)
{
    // The camera after each step that moved it, the visualization settings a step made, and the
    // files the run read: what a reproduction depends on besides the sequence.
    const json pose = cameraPose();
    if (!pose.is_null() && (keyframes_.empty() || keyframes_.back()["camera"] != pose))
        keyframes_.push_back({{"step", step.id}, {"camera", pose}});
    if (step.action == "visualization" || step.action == "animate" || step.action == "playback") {
        json settings = step.params;
        settings.erase("op");
        if (!settings.empty())
            visualization_.push_back({{"step", step.id}, {"settings", settings}});
    }
    const json& result = run_.steps.back().result;
    if (step.action == "open-project" && result.contains("sha256"))
        datasets_.push_back({{"role", "project"}, {"file", result.value("project", std::string())}, {"sha256", result.value("sha256", std::string())}});
    if (step.action == "experiment-data" && step.params.contains("file")) {
        const std::string file = str(step.params, "file");
        datasets_.push_back({{"role", "experiment data"}, {"file", file}, {"sha256", sha256OfFile(resolve(qs(file)).toStdString())}});
    }
    if (step.action == "run" && str(step.params, "what") == "laboratory.import" && step.params.contains("file")) {
        const std::string file = str(step.params, "file");  // a laboratory import (REQ-CHAT-20261128-051)
        datasets_.push_back({{"role", "laboratory data (" + str(step.params, "role", "raw") + ")"}, {"file", file},
                             {"sha256", sha256OfFile(resolve(qs(file)).toStdString())}});
    }
    if (!step.narration.audio.empty())
        datasets_.push_back({{"role", "recorded narration (supplied)"}, {"file", step.narration.audio},
                             {"sha256", sha256OfFile(resolve(qs(step.narration.audio)).toStdString())}});
    for (const StepSound& sound : step.sounds)
        if (!sound.file.empty())  // a computed sound is this run's output (its step records it), not a dataset read
            datasets_.push_back({{"role", "supplied sound: " + sound.label}, {"file", sound.file}, {"sha256", sha256OfFile(resolve(qs(sound.file)).toStdString())}});
}

// --- recording quality, diagnostics and the package (RES-DEMO-020) ----------------------------

void DemoController::setRecordingProfile(const RecordingProfile* profile)
{
    // A profile's settings at once; null: the defaults again (no frames unless a video asks for them).
    recordingProfile_ = profile ? std::optional<RecordingProfile>(*profile) : std::nullopt;
    frameRate_ = profile ? profile->fps : 0.0;
    clock_ = profile ? recordingClockFromString(profile->clock).value_or(RecordingClock::Wall) : RecordingClock::Wall;
    composition_ = profile && profile->composition == "presentation" ? Composition::Presentation : Composition::Workspace;
    encoding_ = profile ? profile->encoder : EncoderSettings{};
    recordingSize_ = profile ? QSize(profile->width, profile->height) : QSize();
    setRenderQuality(profile ? profile->renderQuality : std::string("standard"));
}

void DemoController::setRenderQuality(const std::string& quality)
{
    if (volumeSamplesFor(quality) == 0)
        return;
    renderQuality_ = quality;
    window_.waveAnimation().setRaySamples(volumeSamplesFor(quality));
}

QString DemoController::commandLine() const
{
    // The command line that runs this demonstration again with these settings, unattended.
    QStringList a = {QStringLiteral("resonant")};
    if (run_.tour.contains("id"))
        a << QStringLiteral("--run-tour") << qs(run_.tour.value("id", std::string()));
    else
        a << QStringLiteral("--run-demo") << qs(run_.profileId.empty() ? run_.sequenceId : run_.profileId);
    if (recordingProfile_)
        a << QStringLiteral("--recording-profile") << qs(recordingProfile_->id);
    if (video_)
        a << QStringLiteral("--demo-video") << QStringLiteral("--demo-voice") << (voice_ ? QStringLiteral("auto") : QStringLiteral("off"));
    if (frameRate_ > 0.0)
        a << QStringLiteral("--demo-frames") << QString::number(frameRate_);
    a << QStringLiteral("--demo-clock") << qs(std::string(toString(clock_))) << QStringLiteral("--demo-composition")
      << (composition_ == Composition::Presentation ? QStringLiteral("presentation") : QStringLiteral("workspace"));
    const QSize size = frameSize_.isValid() ? frameSize_ : window_.size();
    a << QStringLiteral("--window-size") << QStringLiteral("%1x%2").arg(size.width()).arg(size.height());
    if (video_) {
        if (encoding_.bitrateKbps > 0)
            a << QStringLiteral("--demo-bitrate") << QString::number(encoding_.bitrateKbps);
        else
            a << QStringLiteral("--demo-crf") << QString::number(encoding_.crf);
        a << QStringLiteral("--demo-preset") << qs(encoding_.preset);
    }
    a << QStringLiteral("--demo-antialiasing") << QString::number(render::viewportSamples());
    if (package_)
        a << QStringLiteral("--demo-package");
    a << QStringLiteral("--demo-output") << QStringLiteral("<folder>");
    return a.join(QLatin1Char(' '));
}

int DemoController::estimateFrames() const
{
    // About how many frames the run takes: every step one, a narrated step its hold, an animation its
    // segment. On the wall clock a calculation adds frames, so it is an estimate there.
    if (frameRate_ <= 0.0)
        return 0;
    const FrameClock clock(frameRate_);
    const double scale = window_.waveAnimation().segmentTimeScale();
    long long frames = 2;  // the first and the last
    for (int k = 0; k < stepCount(); ++k) {
        const DemoStep& s = sequence_.steps[static_cast<size_t>(k)];
        long long step = 1;
        if ((s.action == "animate" || s.action == "pendulum") && str(s.params, "op") == "play" && s.params.contains("seconds") && s.params["seconds"].is_number())
            step = std::max(step, clock.framesFor(s.params["seconds"].get<double>() / scale));
        if (s.action == "fabricator" && str(s.params, "op") == "play" && s.params.contains("seconds") && s.params["seconds"].is_number())
            step = std::max(step, clock.framesFor(s.params["seconds"].get<double>() / window_.fabricatorPresentation().segmentTimeScale()));
        if (s.action == "camera")
            step = std::max(step, clock.framesFor(plannedSeconds(s.params) / camera_->timeScale()));
        step = std::max(step, clock.framesFor(leastSeconds(k)));
        if (s.action == "layers" && isChoreography(str(s.params, "op")) && s.params.contains("seconds") && s.params["seconds"].is_number())
            step = std::max(step, clock.framesFor(s.params["seconds"].get<double>() / (layers_ ? layers_->timeScale() : 1.0)));
        if (s.action == "playback" && str(s.params, "op") != "close")
            if (auto plan = playbackPlanFromJson(s.params); plan && plan.value().playbackSeconds() > 0.0)
                step = std::max(step, clock.framesFor(plan.value().playbackSeconds() / (playback_ ? playback_->timeScale() : 1.0)));
        if (pacing_ == Pacing::FollowNarration && hasNarration(k))
            step = std::max(step, clock.framesFor(holdSeconds(k)));
        frames += step;
    }
    return static_cast<int>(frames);
}

void DemoController::noteRecordingError(const QString& text)
{
    status_.errors.append(text);
    logWarning("demo", "recording: " + text.toStdString());
    emit recordingProgress();
}

void DemoController::recordRecording()
{
    // What the recording was made with and how it went (RES-DEMO-020).
    if (frameIndex_.empty() && !video_) {
        run_.recording = json::object();
        return;
    }
    json& r = run_.recording;
    r = json::object();
    r["profile"] = recordingProfile_ ? toJson(*recordingProfile_) : json("none: the settings as they were given");
    r["size"] = {{"requested", recordingSize_.isValid() ? json::array({recordingSize_.width(), recordingSize_.height()}) : json("the window's")},
                 {"rendered", json::array({frameSize_.width(), frameSize_.height()})}};
    r["fps"] = frameRate_;
    r["encoder"] = encoding_.bitrateKbps > 0 ? json{{"bitrateKbps", encoding_.bitrateKbps}, {"preset", encoding_.preset}, {"audioKbps", encoding_.audioKbps}}
                                            : json{{"crf", encoding_.crf}, {"preset", encoding_.preset}, {"audioKbps", encoding_.audioKbps}};
    // The antialiasing the viewport has, which is set when the window opens: the samples of the
    // framebuffer it draws into (a QOpenGLWidget's own, bound by makeCurrent), read back.
    int samples = -1;
    ViewportWidget& viewport = window_.viewport();
    if (viewport.context() && viewport.isValid()) {
        viewport.makeCurrent();
        GLint value = -1;
        if (QOpenGLContext* current = QOpenGLContext::currentContext())
            current->functions()->glGetIntegerv(GL_SAMPLES, &value);
        viewport.doneCurrent();
        samples = value;
    }
    r["antialiasing"] = {{"requested", recordingProfile_ ? recordingProfile_->antialiasing : render::viewportSamples()},
                         {"viewport", samples < 0 ? json("unknown (no graphics context)") : json(samples)},
                         {"note", "the viewport's antialiasing is chosen when the window opens (--recording-profile, --demo-antialiasing)"}};
    r["renderQuality"] = {{"name", renderQuality_},
                          {"volumeRaySamples", window_.waveAnimation().raySamples()}};
    r["clock"] = std::string(toString(clock_));
    r["composition"] = composition_ == Composition::Presentation ? "presentation" : "workspace";
    const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - runStart_).count();
    r["diagnostics"] = {{"frames", frameIndex_.size()},
                        {"targetFrames", status_.targetFrames},
                        {"renderMillisecondsMean", frameIndex_.empty() ? 0.0 : renderMsTotal_ / static_cast<double>(frameIndex_.size())},
                        {"renderMillisecondsMax", renderMsMax_},
                        {"wallSeconds", wall},
                        {"frameBytes", status_.outputBytes}};
    json errors = json::array();
    for (const QString& e : status_.errors)
        errors.push_back(e.toStdString());
    r["errors"] = errors;
}

void DemoController::validateVideo(const QString& file)
{
    // The video's own streams against what was asked for: a size or rate is claimed only when the
    // file has it (RES-DEMO-020).
    json v = {{"ok", false}};
    const QString beside = QFileInfo(qs(voicePlayer_->tools().encoder)).absoluteDir().absoluteFilePath(QStringLiteral("ffprobe"));
    const QString probe = QFileInfo(beside).isExecutable() ? beside : qs(findProgram("ffprobe"));
    if (probe.isEmpty()) {
        v["reason"] = "ffprobe was not found: the video's streams were not checked";
        run_.video["validated"] = v;
        return;
    }
    QProcess p;
    p.start(probe, {QStringLiteral("-v"), QStringLiteral("error"), QStringLiteral("-show_entries"),
                    QStringLiteral("stream=codec_type,codec_name,width,height,r_frame_rate,pix_fmt,nb_frames,duration:format=duration"), QStringLiteral("-of"),
                    QStringLiteral("json"), file});
    if (!p.waitForFinished(30000)) {
        p.kill();
        v["reason"] = "ffprobe did not answer within 30 s";
        run_.video["validated"] = v;
        return;
    }
    const json info = json::parse(p.readAllStandardOutput().toStdString(), nullptr, false);
    json video, audio;
    if (info.is_object() && info.contains("streams"))
        for (const json& stream : info["streams"])
            (stream.value("codec_type", std::string()) == "video" ? video : audio) = stream;
    const auto rate = [](const std::string& r) {
        const size_t slash = r.find('/');
        const double num = std::atof(r.substr(0, slash).c_str()), den = slash == std::string::npos ? 1.0 : std::atof(r.substr(slash + 1).c_str());
        return den > 0.0 ? num / den : 0.0;
    };
    const double fps = video.is_object() ? rate(video.value("r_frame_rate", std::string("0"))) : 0.0;
    double seconds = 0.0;
    if (info.is_object() && info.contains("format") && info["format"].contains("duration"))
        seconds = std::atof(info["format"].value("duration", std::string("0")).c_str());
    const int w = video.is_object() ? video.value("width", 0) : 0, h = video.is_object() ? video.value("height", 0) : 0;
    const json size = videoPlan_.value("size", json::array({0, 0}));
    const double plannedFps = videoPlan_.value("fps", 0.0), plannedSeconds = videoPlan_.value("seconds", 0.0);
    json problems = json::array();
    if (!video.is_object() || video.value("codec_name", std::string()) != "h264")
        problems.push_back("the picture is not H.264");
    if (!size.is_array() || size.size() != 2 || w != size[0].get<int>() || h != size[1].get<int>())
        problems.push_back("the picture is " + std::to_string(w) + " x " + std::to_string(h) + ", not the size asked for");
    if (std::abs(fps - plannedFps) > 0.01)
        problems.push_back("the rate is " + std::to_string(fps) + " frames per second, not " + std::to_string(plannedFps));
    if (plannedFps > 0.0 && std::abs(seconds - plannedSeconds) > 1.0 / plannedFps + 0.1)
        problems.push_back("it lasts " + std::to_string(seconds) + " s, not " + std::to_string(plannedSeconds) + " s");
    if (videoPlan_.value("audio", false) != audio.is_object())
        problems.push_back(audio.is_object() ? "it has a sound track that was not asked for" : "its sound track is missing");
    // Every planned frame once (REQ-CHAT-20261128-056): the container's frame count against the plan's,
    // and the sound as long as the picture, within a frame (a sound that drifts ends early or late).
    const long long plannedFrames = videoPlan_.value("frames", 0LL);
    const long long frameCount = video.is_object() ? std::atoll(video.value("nb_frames", std::string("0")).c_str()) : 0;
    if (plannedFrames > 0 && frameCount > 0 && std::llabs(frameCount - plannedFrames) > 1)
        problems.push_back("it holds " + std::to_string(frameCount) + " frames, not the " + std::to_string(plannedFrames) + " planned (frames missing or repeated)");
    const double pictureSeconds = video.is_object() ? std::atof(video.value("duration", std::string("0")).c_str()) : 0.0;
    const double soundSeconds = audio.is_object() ? std::atof(audio.value("duration", std::string("0")).c_str()) : 0.0;
    if (audio.is_object() && pictureSeconds > 0.0 && soundSeconds > 0.0 && plannedFps > 0.0 &&
        std::abs(soundSeconds - pictureSeconds) > 1.0 / plannedFps + 0.1)
        problems.push_back("its sound lasts " + std::to_string(soundSeconds) + " s and its picture " + std::to_string(pictureSeconds) +
                           " s: they are not synchronized");
    v = {{"ok", problems.empty()},
         {"by", "ffprobe"},
         {"codec", video.is_object() ? video.value("codec_name", std::string()) : std::string()},
         {"size", json::array({w, h})},
         {"fps", fps},
         {"seconds", seconds},
         {"audio", audio.is_object() ? audio.value("codec_name", std::string()) : std::string("none")},
         {"frames", frameCount},
         {"pictureSeconds", pictureSeconds},
         {"soundSeconds", soundSeconds},
         {"problems", problems}};
    run_.video["validated"] = v;
    for (const json& problem : problems)
        noteRecordingError(QStringLiteral("the video was checked and ") + qs(problem.get<std::string>()));
}

void DemoController::writePackage()
{
    // The presentation package: copies of what an audience and a reviewer need, readable without the
    // run folder or this session (RES-DEMO-020, Part XIII of Prompt 29).
    if (!package_)
        return;
    if (stopRequested_) {
        run_.package = {{"status", "not-written"}, {"reason", "stopped by the user"}};
        exportManifest(manifestPath_);
        return;
    }
    if (run_.status != "completed") {
        run_.package = {{"status", "not-written"}, {"reason", "the run did not complete (" + run_.status + "): a package is made only of a completed run"}};
        exportManifest(manifestPath_);
        return;
    }
    const QDir run(runDirectory_);
    const QString folder = run.absoluteFilePath(QStringLiteral("package"));
    QDir(folder).removeRecursively();
    QDir().mkpath(folder);
    std::vector<std::string> files;
    QStringList missing;
    const auto copy = [&](const QString& from, const QString& to) {
        QDir().mkpath(QFileInfo(QDir(folder).absoluteFilePath(to)).absolutePath());
        if (QFile::copy(from, QDir(folder).absoluteFilePath(to)))
            files.push_back(to.toStdString());
        else
            missing << to;
    };
    const auto write = [&](const QString& to, const std::string& content) {
        QFile f(QDir(folder).absoluteFilePath(to));
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate) && f.write(QByteArray::fromStdString(content)) == static_cast<qint64>(content.size()))
            files.push_back(to.toStdString());
        else
            missing << to;
    };
    if (run_.video.value("status", std::string()) == "written" && !videoPath_.isEmpty())
        copy(videoPath_, QFileInfo(videoPath_).fileName());
    // The subtitles under a name players do not load by themselves: the narration is already in the
    // picture, and a player that found "<id>.srt" beside "<id>.mp4" would draw it a second time.
    if (run_.captions.contains("file"))
        copy(run.absoluteFilePath(qs(run_.captions.value("file", std::string()))), QStringLiteral("narration.srt"));
    // A thumbnail: the last frame that shows a computed result, else the middle frame.
    QString thumbnailFrame;
    for (const json& f : frameIndex_)
        if (f.value("caption", std::string()).rfind("[computed]", 0) == 0)
            thumbnailFrame = qs(f.value("frame", std::string()));
    if (thumbnailFrame.isEmpty() && !frameIndex_.empty())
        thumbnailFrame = qs(frameIndex_[frameIndex_.size() / 2].value("frame", std::string()));
    if (!thumbnailFrame.isEmpty()) {
        const QImage image(run.absoluteFilePath(QStringLiteral("frames/") + thumbnailFrame));
        if (!image.isNull() && image.scaledToWidth(std::min(640, image.width()), Qt::SmoothTransformation).save(QDir(folder).absoluteFilePath(QStringLiteral("thumbnail.png"))))
            files.push_back("thumbnail.png");
        else
            missing << QStringLiteral("thumbnail.png");
    }
    for (const std::string& shot : run_.screenshots)
        if (QFile::exists(run.absoluteFilePath(qs(shot))))
            copy(run.absoluteFilePath(qs(shot)), QStringLiteral("screenshots/") + QFileInfo(qs(shot)).fileName());
    for (const RunExport& e : run_.exports)
        copy(run.absoluteFilePath(qs(e.file)), QStringLiteral("data/") + QFileInfo(qs(e.file)).fileName());
    // The presenter's notes: the demonstration's notes file and the notes of its steps (not for the audience).
    std::string notes;
    if (profile_ && !profile_->notes.empty())
        if (QFile f(resolve(qs(profile_->notes))); f.open(QIODevice::ReadOnly))
            notes = f.readAll().toStdString();
    if (!run_.notes.empty()) {
        notes += (notes.empty() ? std::string("# Presenter notes\n") : std::string()) + "\n## Notes of the steps\n\n";
        for (const std::string& n : run_.notes)
            notes += "- " + n + "\n";
    }
    if (!notes.empty())
        write(QStringLiteral("presenter-notes.md"), notes);
    // The results and how to make the recording again.
    const json manifest = toJson(run_);
    write(QStringLiteral("results.md"), resultSummary(manifest));
    write(QStringLiteral("REPRODUCE.md"), reproductionInstructions(manifest, run_.reproduction.value("commandLine", std::string())));
    // The run manifest with the package recorded in it, then the presentation manifest.
    files.push_back("run-manifest.json");
    files.push_back("presentation.json");
    json missingList = json::array();
    for (const QString& m : missing)
        missingList.push_back(m.toStdString());
    run_.package = {{"status", missing.isEmpty() ? "written" : "written with gaps"},
                    {"folder", "package"},
                    {"files", files},
                    {"missing", missingList},
                    {"independent", "every file is a copy: the package needs neither the run folder nor the application session"}};
    if (run_.video.value("status", std::string()) != "written")
        run_.package["video"] = "none: " + run_.video.value("reason", std::string("no video was asked for"));
    exportManifest(manifestPath_);
    if (!QFile::copy(manifestPath_, QDir(folder).absoluteFilePath(QStringLiteral("run-manifest.json"))))
        missing << QStringLiteral("run-manifest.json");
    std::vector<std::string> limitations;
    if (profile_) {
        limitations = profile_->limitations;
        for (const std::string& r : profile_->remaining)
            limitations.push_back("not yet shown: " + r);
    }
    const json presentation = presentationManifest(toJson(run_), profile_ ? profile_->name : sequence_.name, limitations, files);
    if (QFile f(QDir(folder).absoluteFilePath(QStringLiteral("presentation.json"))); f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(QByteArray::fromStdString(presentation.dump(2)));
    packagePath_ = folder;
    logInfo("demo", "presentation package written: " + std::to_string(files.size()) + " files");
}

void DemoController::writeReproduction()
{
    // What the run depends on and where another run can still differ (RES-DEMO-019).
    json& r = run_.reproduction;
    r = json::object();
    const bool clocked = frameClocked();
    r["clock"] = {{"name", frameRate_ > 0.0 ? std::string(toString(clock_)) : std::string("none")},
                  {"fps", frameRate_},
                  {"statement", frameRate_ <= 0.0 ? "no frames were recorded"
                                : clocked         ? "frame clock: frame k at k / fps; calculations take no time on it; holds, narration and animations "
                                                    "are counted in frames, so the same configuration gives the same frames at the same times"
                                                  : "wall clock: frames were taken by a timer when the machine was ready; their number and times "
                                                    "depend on the machine and its load"}};
    json configuration = {{"sequence", {{"id", sequence_.id}, {"version", sequence_.version}, {"sha256", sha256OfText(toJson(sequence_).dump())}}},
                          {"composition", composition_ == Composition::Presentation ? "presentation" : "workspace"},
                          {"pacing", pacing_ == Pacing::FollowNarration ? "follow-narration" : pacing_ == Pacing::WaitForNext ? "wait-for-next" : "none"},
                          {"attended", attended_},
                          {"voice", voice_},
                          {"frameSize", json::array({frameSize_.width(), frameSize_.height()})}};
    if (profile_)
        configuration["profile"] = {{"id", profile_->id}, {"sha256", sha256OfText(toJson(*profile_).dump())}};
    if (!run_.projectFile.empty())
        configuration["project"] = {{"file", run_.projectFile}, {"sha256", run_.projectSha256}};
    if (!run_.tour.empty())
        configuration["tour"] = run_.tour;
    r["configuration"] = configuration;
    // The reusable components the sequence used (RES-DEMO-029): which, from where, their SHA-256 and what they became.
    if (!componentUses_.empty())
        r["components"] = componentUses_;
    // The application as built: a bundle's build record when there is one.
    json application = {{"name", kApplicationName}, {"version", kApplicationVersion}, {"qt", qVersion()},
#ifdef __VERSION__
                        {"compiler", __VERSION__},
#endif
                        {"build", "development build"}};
    const QString buildRecord = ResourcePaths::locate().runtimeManifest;
    if (QFile f(buildRecord); !buildRecord.isEmpty() && f.open(QIODevice::ReadOnly)) {
        const QJsonObject m = QJsonDocument::fromJson(f.readAll()).object();
        application["build"] = QStringLiteral("commit %1, %2").arg(m.value(QStringLiteral("commit")).toString(QStringLiteral("?")),
                                                                    m.value(QStringLiteral("buildType")).toString(QStringLiteral("?"))).toStdString();
    }
    r["application"] = application;
    // The solvers that calculated this run's results, with their versions.
    std::map<std::string, json> solvers;
    for (const SolverUse& use : solverUses(window_)) {
        if (resultsBefore_.contains(use.result))
            continue;
        const std::string key = use.domain + "|" + use.solver + "|" + use.version;
        json& entry = solvers[key];
        if (entry.is_null())
            entry = {{"domain", use.domain}, {"solver", use.solver.empty() ? std::string("(not named by its result)") : use.solver},
                     {"version", use.version.empty() ? std::string("(not given)") : use.version}, {"results", 0}};
        entry["results"] = entry["results"].get<int>() + 1;
        if (!use.backend.empty())
            entry["backend"] = use.backend;
    }
    json solverList = json::array();
    for (auto& [key, entry] : solvers)
        solverList.push_back(entry);
    r["solvers"] = solverList;
    json datasets = datasets_;
    if (profile_)
        for (const DatasetReference& d : profile_->datasets)
            datasets.push_back({{"role", "named by the profile"}, {"name", d.file.empty() ? d.description : d.file}, {"origin", d.origin}});
    r["datasets"] = datasets;
    // Every random choice of a solver derives from a seed in the project: the seeds as they were.
    json seeds = json::array();
    std::function<void(const json&, const std::string&)> walk = [&](const json& j, const std::string& at) {
        if (seeds.size() >= 50)
            return;
        if (j.is_object()) {
            for (auto it = j.begin(); it != j.end(); ++it) {
                const std::string key = it.key();
                const bool seed = key == "seed" || (key.size() > 4 && key.compare(key.size() - 4, 4, "Seed") == 0);
                if (seed && it.value().is_number())
                    seeds.push_back({{"path", at + "/" + key}, {"value", it.value()}});
                else
                    walk(it.value(), at + "/" + key);
            }
        } else if (j.is_array())
            for (size_t k = 0; k < j.size(); ++k)
                walk(j[k], at + "/" + std::to_string(k));
    };
    const json project = serializeProject(window_.controller().project());
    walk(project, "");
    r["seeds"] = seeds;
    r["camera"] = keyframes_;
    r["visualization"] = visualization_;
    r["commandLine"] = commandLine().toStdString();  // the command that makes a run like this one again
    const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - runStart_).count();
    r["timing"] = {{"frames", frameIndex_.size()},
                   {"seconds", clocked ? frameClock_.timeOf(static_cast<long long>(frameIndex_.size()) - 1) : wall},
                   {"wallSeconds", wall}};
    // Where another run of the same configuration can still differ.
    json n = json::array();
    if (!clocked && frameRate_ > 0.0)
        n.push_back("the frames followed the wall clock: their number and times depend on the machine and its load (the frame clock removes this)");
    n.push_back("dates, wall-clock durations and the machine's speed are recorded but differ from run to run; they are not part of a reproduction");
    n.push_back("a panel that shows how long a calculation took, or how far a calculation running in the background has got, shows "
                "different numbers in each run: frames that show it differ in those pixels");
    bool python = false, experiment = false, fullWave = false;
    for (const DemoStep& step : sequence_.steps) {
        python = python || step.action == "python";
        experiment = experiment || (step.action == "run" && str(step.params, "what") == "experiment");
        fullWave = fullWave || step.action == "animate" || (step.action == "run" && str(step.params, "what") == "full-wave");
    }
    if (python)
        n.push_back("a python step runs the user's code: it is reproducible when that code is");
    if (experiment)
        n.push_back("an experiment run reads its hardware or its simulated source: a live measurement is never the same twice");
    if (fullWave)
        n.push_back("a full-wave calculation on the GPU (CUDA) rounds differently from one on the processor: the backend of each is recorded, "
                    "and results agree to rounding, not bit for bit, between the two");
    bool engine = false;  // a configured voice engine (espeak-ng speaks a text the same way each time)
    if (const auto it = run_.narration.find("engines"); it != run_.narration.end() && it->is_object())
        for (const auto& [name, count] : it->items())
            engine = engine || (name != kEspeakEngine && count.is_number() && count.get<int>() > 0);
    if (engine)
        n.push_back("a configured voice engine may speak a line differently each time it synthesizes it; a line it has spoken is kept in the "
                    "cache by engine and text, so a cached line is the same clip");
    r["nondeterminism"] = n;
}

Status DemoController::doCapture(const json& p, const DemoStep& step, json& result)
{
    const QString name = qs(str(p, "name"));
    const QString target = qs(str(p, "target", "window"));
    QWidget* widget = nullptr;
    QWidget* temporary = nullptr;
    if (target == QLatin1String("window"))
        widget = &window_;
    else if (target == QLatin1String("viewport"))
        widget = &window_.viewport();
    else if (target == QLatin1String("help"))
        widget = &window_.helpWindow();
    else if (target == QLatin1String("script-editor")) {
        widget = &window_.scriptEditor();
        if (p.contains("open") && !window_.scriptEditor().openFile(resolve(qs(str(p, "open")))))
            return Status::failure("the script " + str(p, "open") + " could not be opened");
    }
    else if (target == QLatin1String("plugins"))
        widget = temporary = window_.showPluginsDialog();
    else if (target == QLatin1String("workflows"))
        widget = window_.showWorkflowsDialog();
    else if (target == QLatin1String("materials"))
        widget = temporary = window_.showMaterialsDialog();
    else if (QDockWidget* dock = dockFor(window_, target)) {
        dock->show();
        dock->raise();
        widget = dock;
    }
    if (!widget)
        return Status::failure("nothing to capture: '" + target.toStdString() + "'");
    if (p.contains("size") && p["size"].is_array() && p["size"].size() == 2 && widget->isWindow())
        widget->resize(p["size"][0].get<int>(), p["size"][1].get<int>());
    window_.statusBar()->clearMessage();
    // A screenshot shows the application, not the narration of the step that takes it.
    NarrationOverlay& overlay = window_.narrationOverlay();
    const bool narrated = overlay.isVisible();
    overlay.hide();
    const bool stepCallouts = window_.annotationOverlay().isVisible();
    window_.annotationOverlay().hide();
    widget->show();
    widget->raise();
    // Lay out and draw everything that is pending (the viewport renders on grab).
    for (int k = 0; k < 3; ++k)
        QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    window_.viewport().refresh();
    const QImage image = widget->grab().toImage();
    if (stepCallouts)
        window_.annotationOverlay().show();
    if (narrated) {
        overlay.show();
        overlay.raise();
    }
    if (temporary)
        temporary->close();
    if (image.isNull())
        return Status::failure("the capture of '" + target.toStdString() + "' is empty");
    const QString directory = p.contains("directory") ? resolve(qs(str(p, "directory"))) : runDirectory_;
    QDir().mkpath(directory);
    const QString file = QDir(directory).absoluteFilePath(name);
    if (!image.save(file, "PNG"))
        return Status::failure("could not write " + name.toStdString());
    run_.screenshots.push_back(name.toStdString());
    result = {{"file", name.toStdString()}, {"width", image.width()}, {"height", image.height()}, {"target", target.toStdString()}};
    if (!step.screenshot.empty())
        result["page"] = step.screenshot;
    if (p.contains("page"))
        result["page"] = p["page"];
    // An annotated copy with numbered callouts; the original stays unannotated.
    if (p.contains("annotations") && p["annotations"].is_array() && !p["annotations"].empty()) {
        QImage annotated = image.convertToFormat(QImage::Format_ARGB32);
        QPainter painter(&annotated);
        painter.setRenderHint(QPainter::Antialiasing);
        QFont font = painter.font();
        font.setBold(true);
        font.setPixelSize(15);
        painter.setFont(font);
        int number = 0;
        for (const json& a : p["annotations"]) {
            ++number;
            const QPointF at(a.value("x", 0.5) * annotated.width(), a.value("y", 0.5) * annotated.height());
            painter.setPen(QPen(QColor(255, 255, 255), 2));
            painter.setBrush(QColor(0xc8, 0x3a, 0x1e));
            painter.drawEllipse(at, 14, 14);
            painter.drawText(QRectF(at.x() - 14, at.y() - 14, 28, 28), Qt::AlignCenter, QString::number(number));
            const QString label = qs(str(a, "text"));
            if (!label.isEmpty()) {
                const QRectF box(at.x() + 18, at.y() - 12, painter.fontMetrics().horizontalAdvance(label) + 12, 24);
                painter.setPen(Qt::NoPen);
                painter.setBrush(QColor(0x13, 0x40, 0x6b, 225));
                painter.drawRoundedRect(box, 4, 4);
                painter.setPen(QColor(255, 255, 255));
                painter.drawText(box, Qt::AlignCenter, label);
            }
        }
        painter.end();
        QString annotatedName = name;
        annotatedName.replace(QLatin1String(".png"), QLatin1String("-annotated.png"));
        if (!annotated.save(QDir(directory).absoluteFilePath(annotatedName), "PNG"))
            return Status::failure("could not write " + annotatedName.toStdString());
        run_.screenshots.push_back(annotatedName.toStdString());
        result["annotated"] = annotatedName.toStdString();
    }
    return Status::success();
}

Status DemoController::checkExpect(const json& e, json& result)
{
    const Project& project = window_.controller().project();
    if (e.contains("object") && !objectId(project, e["object"].get<std::string>()))
        return Status::failure("expected the object '" + e["object"].get<std::string>() + "'");
    if (e.contains("minModes") && window_.mechanicsPanel().modeRowCount() < e["minModes"].get<int>())
        return Status::failure("expected at least " + std::to_string(e["minModes"].get<int>()) + " modes, found " +
                               std::to_string(window_.mechanicsPanel().modeRowCount()));
    if (e.contains("minCandidates") && window_.optimizationPanel().candidateRows() < e["minCandidates"].get<int>())
        return Status::failure("expected at least " + std::to_string(e["minCandidates"].get<int>()) + " candidates");
    if (e.contains("acousticResults") && static_cast<int>(window_.acoustics().results().size()) < e["acousticResults"].get<int>())
        return Status::failure("expected an acoustic field result");
    if (e.contains("consoleContains") && !window_.pythonConsole().outputText().contains(qs(e["consoleContains"].get<std::string>())))
        return Status::failure("expected the console to show '" + e["consoleContains"].get<std::string>() + "'");
    if (e.contains("patternContains") && !window_.emPanel().patternText().contains(qs(e["patternContains"].get<std::string>())))
        return Status::failure("expected the pattern summary to contain '" + e["patternContains"].get<std::string>() + "'");
    if (e.contains("undoAvailable") && window_.controller().commands().canUndo() != e["undoAvailable"].get<bool>())
        return Status::failure(e["undoAvailable"].get<bool>() ? "expected an undoable change" : "expected no undoable change");
    if (e.contains("revisions")) {
        const auto w = window_.optimization().workspace();
        if (static_cast<int>(w.revisions.size()) < e["revisions"].get<int>())
            return Status::failure("expected a promoted design revision");
    }
    result["checked"] = e;
    return Status::success();
}

// --- waiting actions ---------------------------------------------------------

void DemoController::startJobWait(size_t jobsBefore, const std::function<json()>& collect, const std::function<QString()>& failureText)
{
    const auto all = window_.controller().jobs().jobs();
    for (size_t k = jobsBefore; k < all.size(); ++k)
        jobs_.insert(all[k].id);
    collect_ = collect;
    failureText_ = failureText;
    wait_ = Wait::Jobs;
    const DemoStep& step = sequence_.steps[static_cast<size_t>(index_)];
    timeout_.start(static_cast<int>(step.timeoutSeconds * 1000.0));
    connections_.append(connect(&window_.controller(), &DocumentController::jobChanged, this, [this](const JobInfo&) { checkJobs(); }));
    // Fast jobs may have finished already; check from the event loop.
    QTimer::singleShot(0, this, &DemoController::checkJobs);
}

void DemoController::checkJobs()
{
    if (wait_ != Wait::Jobs)
        return;
    JobManager& jobs = window_.controller().jobs();
    for (const Id& id : jobs_) {
        const auto info = jobs.info(id);
        if (!info)
            continue;
        if (!isFinished(info->state))
            return;  // still running: wait for its event
        if (info->state == JobState::Failed)
            jobFailure_ = qs(info->name + " failed: " + info->message);
        else if (info->state == JobState::Cancelled)
            jobFailure_ = qs(info->name + " was cancelled");
    }
    // Every job finished; a controller that records its result on its own
    // schedule must also have said so (unless a job failed).
    if (needSignal_ && !signalSeen_ && jobFailure_.isEmpty())
        return;
    wait_ = Wait::None;
    QTimer::singleShot(0, this, [this, collect = collect_, failure = failureText_, error = jobFailure_] {
        if (!running_)
            return;
        if (!error.isEmpty()) {
            finishStep(false, error);
            return;
        }
        json result = collect ? collect() : json::object();
        const QString problem = failure ? failure() : QString();
        finishStep(problem.isEmpty(), problem, result);
    });
}

bool DemoController::beginRun(const json& p, QString& error)
{
    const std::string what = str(p, "what");
    // The controller's own completion signal, connected before the run starts.
    const auto awaitSignal = [this](QMetaObject::Connection c) {
        needSignal_ = true;
        signalSeen_ = false;
        connections_.append(c);
    };
    const auto seen = [this] {
        signalSeen_ = true;
        QTimer::singleShot(0, this, &DemoController::checkJobs);
    };
    if (what == "acoustics.field")
        awaitSignal(connect(&window_.acoustics(), &AcousticController::resultsChanged, this, seen));
    else if (what == "full-wave")
        awaitSignal(connect(&window_.fullWave(), &FdtdController::resultsChanged, this, seen));
    else if (what.rfind("mechanics.", 0) == 0)
        awaitSignal(connect(&window_.mechanics(), &MechanicsController::resultsChanged, this, seen));
    else if (what == "optimization")
        awaitSignal(connect(&window_.optimization(), &OptimizationController::runFinished, this, seen));
    else if (what == "experiment")
        awaitSignal(connect(&window_.experiments(), &ExperimentsController::runFinished, this, seen));
    const size_t before = window_.controller().jobs().jobs().size();
    const Project& project = window_.controller().project();
    const auto idOf = [&](const char* key) { return objectId(project, str(p, key)); };
    bool started = false;
    std::function<json()> collect;
    std::function<QString()> failed;
    if (what == "acoustics.field") {
        if (auto r = idOf("region"))
            window_.acousticsPanel().selectRegion(*r);
        const size_t results = window_.acoustics().results().size();
        started = window_.acousticsPanel().runSimulation();
        if (!started)
            error = QStringLiteral("the field could not be calculated: ") + window_.acousticsPanel().estimateText();
        collect = [this] {
            json out{{"summary", [this] {
                          json s = json::array();
                          for (const QString& item : window_.fieldAnalysis().summaryItems())
                              s.push_back(item.toStdString());
                          return s;
                      }()}};
            // The field's maximum and where it lies, as numbers a profile's checks and a step's callouts read
            // (REQ-CHAT-20261128-047): over the samples that are not inside a source, as the field's statistics state it.
            if (const auto field = window_.acoustics().displayedResult()) {
                const auto& s = field->statistics;
                out["maxPressurePa"] = s.maxMagnitude;
                out["maxPointM"] = {s.maxPoint.x(), s.maxPoint.y(), s.maxPoint.z()};
                out["gridSpacingM"] = field->frame.maxSpacing();
                out["frequencyHz"] = field->frequencyHz;
                // The maximum outside the sources' near field, beyond one wavelength from every source: an array's
                // focus rather than the pressure right next to one of its elements.
                const double wavelength = field->frequencyHz > 0.0 ? field->medium.soundSpeed / field->frequencyHz : 0.0;
                const auto& f = field->frame;
                double peak = -1.0;
                Vec3 at = Vec3::Zero();
                for (int iw = 0; iw < f.nw; ++iw)
                    for (int iv = 0; iv < f.nv; ++iv)
                        for (int iu = 0; iu < f.nu; ++iu) {
                            const size_t k = f.index(iu, iv, iw);
                            if (k >= field->pressure.size() || !(std::abs(field->pressure[k]) > peak))
                                continue;
                            const Vec3 point = f.point(iu, iv, iw);
                            const bool near = std::any_of(field->sources.begin(), field->sources.end(),
                                                          [&](const auto& source) { return (point - source.position).norm() < wavelength; });
                            if (!near) {
                                peak = std::abs(field->pressure[k]);
                                at = point;
                            }
                        }
                if (peak >= 0.0) {
                    out["farPeakPa"] = peak;
                    out["farPeakPointM"] = {at.x(), at.y(), at.z()};
                    out["nearFieldM"] = wavelength;
                }
                // The pressure amplitude at every probe and target of the scene, by object id.
                json points = json::object();
                for (const auto& report : window_.acoustics().pointReports(true))
                    points[report.objectId.str()] = std::abs(report.pressure);
                if (!points.empty())
                    out["pointsPa"] = points;
            }
            return out;
        };
        failed = [this, results] {
            return window_.acoustics().results().size() > results || !window_.acoustics().results().empty()
                       ? QString()
                       : QStringLiteral("the field calculation produced no result");
        };
    } else if (what == "acoustics.focus") {
        if (auto a = idOf("array"))
            window_.acousticsPanel().selectFocusArray(*a);
        if (auto t = idOf("target"))
            window_.acousticsPanel().selectFocusTarget(*t);
        started = window_.acousticsPanel().calculateFocus() && window_.acousticsPanel().applyFocus();
        if (!started)
            error = QStringLiteral("the array could not be focused (select an array and a target)");
    } else if (what == "full-wave") {
        if (auto r = idOf("region"))
            window_.fullWavePanel().selectRegion(*r);
        started = window_.fullWavePanel().run();
        if (!started)
            error = QStringLiteral("the full-wave solver refused: ") + window_.fullWavePanel().statusText();
        collect = [this] { return json{{"status", window_.fullWavePanel().statusText().toStdString()}}; };
        failed = [this] { return window_.fullWave().results().empty() ? QStringLiteral("the full-wave run produced no result") : QString(); };
    } else if (what.rfind("mechanics.", 0) == 0) {
        if (auto s = idOf("structure"))
            window_.mechanicsPanel().selectStructure(*s);
        MechanicsPanel& m = window_.mechanicsPanel();
        const std::string kind = what.substr(10);
        started = kind == "modal" ? m.runModal() : kind == "harmonic" ? m.runHarmonic() : kind == "transient" ? m.runTransient() : kind == "static" ? m.runStatic() : false;
        if (!started)
            error = QStringLiteral("the mechanical analysis could not run: ") + m.statusText();
        collect = [this] {
            json modes = json::array();
            MechanicsPanel& panel = window_.mechanicsPanel();
            for (int r = 0; r < std::min(6, panel.modeRowCount()); ++r)
                modes.push_back(panel.modeCell(r, 1).toStdString());
            json out = {{"status", panel.statusText().toStdString()}, {"modes", modes}};
            // The newest modal result's frequencies as numbers, for numerical verification (RES-DEMO-022).
            const auto& results = window_.mechanics().results();
            for (auto it = results.rbegin(); it != results.rend(); ++it)
                if ((*it)->modal) {
                    json hz = json::array();
                    for (const auto& mode : (*it)->modal->modes)
                        hz.push_back(mode.frequencyHz);
                    out["frequenciesHz"] = hz;
                    break;
                }
            return out;
        };
        failed = [this] { return window_.mechanics().results().empty() ? QStringLiteral("the mechanical analysis produced no result") : QString(); };
    } else if (what == "em.analyse" || what == "em.pattern") {
        if (auto o = idOf("object"))
            window_.emPanel().selectObject(*o);
        EmPanel& e = window_.emPanel();
        if (what == "em.analyse") {
            e.showTab(QStringLiteral("impedanceTab"));
            started = e.analyse();
            const std::optional<Id> antenna = idOf("object");
            collect = [this, antenna] {
                json out{{"report", window_.emPanel().reportText().toStdString()}};
                // The numbers of the report (REQ-CHAT-20261128-047): the input impedance and the directivity of the analytical model.
                if (antenna) {
                    const auto r = window_.electromagnetics().antennaReport(*antenna);
                    if (r.impedance)
                        out["inputOhm"] = {r.impedance->input.real(), r.impedance->input.imag()};
                    if (r.directivity > 0.0)
                        out["directivity"] = r.directivity;
                    out["frequencyHz"] = r.frequencyHz;
                }
                return out;
            };
        } else {
            e.showTab(QStringLiteral("patternTab"));
            started = e.calculatePattern();
            if (started && p.value("show3d", true))
                started = e.showPattern3D();
            collect = [this] { return json{{"pattern", window_.emPanel().patternText().toStdString()}}; };
        }
        if (!started)
            error = QStringLiteral("the antenna analysis could not run: ") + e.reportText() + e.patternText();
    } else if (what == "em.array") {
        if (auto o = idOf("object"))
            window_.emPanel().selectObject(*o);
        window_.emPanel().showTab(QStringLiteral("arrayTab"));
        started = window_.emPanel().analyseArray();
        if (!started)
            error = QStringLiteral("the array could not be analysed: ") + window_.emPanel().arrayText();
        collect = [this] { return json{{"array", window_.emPanel().arrayText().toStdString()}}; };
    } else if (what == "optimization") {
        OptimizationPanel& o = window_.optimizationPanel();
        auto w = window_.optimization().workspace();
        std::string id = str(p, "problem", "first");
        if (id == "first" && !w.problems.empty())
            id = w.problems.front().id;
        o.selectProblem(id);
        if (o.selectedProblem() != id) {
            error = QStringLiteral("the project has no optimization problem '%1'").arg(qs(id));
            return false;
        }
        o.showTab(QStringLiteral("runTab"));
        started = o.start();
        if (!started)
            error = QStringLiteral("the optimization could not start: ") + o.statusText();
        collect = [this] {
            window_.optimizationPanel().showTab(QStringLiteral("candidatesTab"));
            const auto ws = window_.optimization().workspace();
            json r = {{"status", window_.optimizationPanel().statusText().toStdString()}, {"candidates", window_.optimizationPanel().candidateRows()}};
            if (!ws.runs.empty() && ws.runs.back().best)
                r["bestObjective"] = ws.runs.back().candidates[*ws.runs.back().best].objectiveValues;
            return r;
        };
    } else if (what == "experiment") {
        ExperimentsPanel& x = window_.experimentsPanel();
        auto list = window_.experiments().workspace().experiments;
        std::string id = str(p, "experiment", "first");
        if (id == "first" && !list.empty())
            id = list.front().id;
        x.selectExperiment(id);
        if (x.selectedExperiment() != id) {
            error = QStringLiteral("the project has no experiment '%1'").arg(qs(id));
            return false;
        }
        // Never authorized here: an experiment with physical outputs refuses, as it must.
        started = x.runSelected();
        if (!started)
            error = QStringLiteral("the experiment did not start: ") + x.statusText();
        collect = [this] { return json{{"status", window_.experimentsPanel().statusText().toStdString()},
                                       {"measurements", window_.experimentsPanel().measurementCount()}}; };
    } else if (what == "computing.request") {
        // A request of the Physical Computing Studio on a design stored in the project, run within this call (REQ-CHAT-20261128-152).
        PhysicalComputingPanel& studio = window_.physicalComputingPanel();
        studio.selectStored(qs(str(p, "design")));
        const json shown = json::parse(studio.designText().toStdString(), nullptr, false);
        if (shown.is_discarded() || !shown.is_object() || shown.value("id", std::string()) != str(p, "design")) {
            error = QStringLiteral("the project has no physical computing design '") + qs(str(p, "design")) + QStringLiteral("'");
        } else {
            studio.setRequestText(QString::fromStdString(p.value("request", json::object()).dump(2)));
            started = studio.runRequest();
            if (!started)
                error = QStringLiteral("the physical computing request did not run: ") + studio.statusText();
        }
        collect = [this] {
            const PhysicalComputingPanel& panel = window_.physicalComputingPanel();
            const json& r = panel.result();
            json out = {{"status", panel.statusText().toStdString()}, {"kind", r.value("kind", std::string())}, {"designKey", r.value("designKey", std::string())}};
            const json inner = r.value("result", json::object());
            for (const char* k : {"comparison", "modes", "computedIn", "headline", "suppressionDb", "answers", "table", "label"})
                if (inner.contains(k))
                    out[k] = inner[k];
            out["fieldFrames"] = panel.fieldFrameCount();
            return out;
        };
    } else if (what == "adaptive.study") {
        // A study stored in the project, run by the Adaptive Systems panel within this call (REQ-CHAT-20261128-132).
        AdaptivePanel& adaptive = window_.adaptivePanel();
        started = adaptive.runStored(qs(str(p, "study")));
        if (!started)
            error = QStringLiteral("the adaptive study did not run: ") + adaptive.statusText();
        collect = [this] {
            const AdaptivePanel& panel = window_.adaptivePanel();
            json views = json::array();
            for (const QString& view : panel.viewChoices())
                views.push_back(view.toStdString());
            return json{{"kind", panel.result().value("kind", std::string())}, {"views", views}, {"status", panel.statusText().toStdString()},
                        {"provenance", "computed (a simulation of lumped models; no measurement)"}};
        };
    } else if (what == "distributed.evaluate") {
        // An evaluation of the Distributed Physical Systems Studio, run within this call (REQ-CHAT-20261128-179, Demo U).
        DistributedPanel& studio = window_.distributedPanel();
        QString why;
        started = studio.runRequest(p.value("request", json::object()), &why);
        if (!started)
            error = QStringLiteral("the distributed systems request did not run: ") + why;
        collect = [this] {
            const json& r = window_.distributedPanel().lastAnalysis();
            json out = {{"status", window_.distributedPanel().statusText().toStdString()},
                        {"provenance", "computed (a simulation of the distributed models; nothing measured)"}};
            for (const char* k : {"conclusions", "table", "format", "sections", "statement", "offsets"})
                if (r.is_object() && r.contains(k))
                    out[k] = r[k];
            return out;
        };
    } else if (what == "fpcm.evaluate") {
        // An evaluation or edit of the Field-Programmable Materials Studio, run within this call (REQ-CHAT-20261128-162, Demo S).
        FpcmPanel& studio = window_.fpcmPanel();
        QString why;
        started = studio.runRequest(p.value("request", json::object()), &why);
        if (!started)
            error = QStringLiteral("the field-programmable materials request did not run: ") + why;
        collect = [this, op = p.value("request", json::object()).value("operation", std::string())] {
            const FpcmPanel& panel = window_.fpcmPanel();
            const json& r = panel.lastResult();
            json out = {{"status", panel.statusText().toStdString()}, {"operation", op}, {"provenance", "computed (a simulation of the stated models; nothing measured)"}};
            if (op == "scene") {
                json ids = json::array();
                for (const auto& item : panel.lastScene().value("items", json::array()))
                    ids.push_back(item.value("id", std::string()));
                out["datasets"] = ids;
            }
            for (const char* k : {"conclusions", "between", "energy", "channelEnvelope", "fieldEnvelope", "validationStatus", "maxField"})
                if (r.is_object() && r.contains(k))
                    out[k] = r[k];
            return out;
        };
    } else if (what == "programmable.study") {
        // PWS-1's reference study, run by the Programmable Structures panel within this call (REQ-CHAT-20261128-141).
        ProgrammablePanel& programmable = window_.programmablePanel();
        if (p.contains("structure"))
            programmable.selectStructure(qs(str(p, "structure")));
        QString why;
        started = programmable.runReferenceStudy(&why);
        if (!started)
            error = QStringLiteral("the reference study did not run: ") + why;
        collect = [this] {
            const json& study = window_.programmablePanel().study();
            return json{{"reachable", study.value("reachable", false)},
                        {"configurations", study.value("configurations", json::array()).size()},
                        {"transitions", study.value("transitions", json::array()).size()},
                        {"provenance", "computed (a simulation of the structure's models; no measurement)"}};
        };
    } else if (what == "accounting.run") {
        // An accounting study run as a job by the Accounting panel (REQ-CHAT-20261128-052, Demo M), awaited with the
        // controller's own signal. The energy check's status, the inputs and the junctions the step names are checked.
        AccountingPanel& acc = window_.accountingPanel();
        if (auto* dock = dockFor(window_, QStringLiteral("accounting"))) {
            dock->show();
            dock->raise();
        }
        if (p.contains("study"))
            acc.selectStudy(qs(str(p, "study")));
        auto problem = std::make_shared<QString>();
        if (p.contains("study") && acc.currentStudy() != qs(str(p, "study"))) {
            error = QStringLiteral("the project has no accounting study '%1'").arg(qs(str(p, "study")));
            return false;
        }
        awaitSignal(connect(&window_.accounting(), &AccountingController::resultReady, this, seen));
        connections_.append(connect(&window_.accounting(), &AccountingController::runFailed, this, [problem, seen](const QString& message) {
            *problem = QStringLiteral("the accounting failed: ") + message;
            seen();
        }));
        QString why;
        started = acc.runStudy(&why);
        if (!started)
            error = QStringLiteral("the accounting did not start: ") + why;
        collect = [this, p, problem] {
            AccountingPanel& panel = window_.accountingPanel();
            if (p.contains("tab"))
                panel.showTab(qs(str(p, "tab")));
            return accountingOutcome(panel, p, *problem);
        };
        failed = [problem] { return *problem; };
    } else if (what.rfind("accounting.", 0) == 0) {
        // The energy in space and its playback (REQ-CHAT-20261128-052, Demo M), each within this call.
        auto outcome = runAccounting(what, p);
        if (!outcome) {
            error = qs(outcome.message());
            return false;
        }
        const json r = outcome.take();
        collect = [r] { return r; };
        started = true;
    } else if (what == "laboratory.calibrate") {
        // A calibration job of the Laboratory panel (REQ-CHAT-20261128-051, Demo L), awaited with the controller's own
        // signal. The step names the parameters; a status or an identifiability other than the step names fails it,
        // and the result is kept as a calibration record only when the step says so.
        LaboratoryPanel& lab = window_.laboratoryPanel();
        if (auto* dock = dockFor(window_, QStringLiteral("laboratory"))) {
            dock->show();
            dock->raise();
        }
        if (p.contains("study"))
            lab.selectStudy(qs(str(p, "study")));
        lab.showTab(QStringLiteral("calibrate"));
        QStringList ids;
        for (const json& id : p.value("parameters", json::array()))
            if (id.is_string())
                ids << qs(id.get<std::string>());
        auto problem = std::make_shared<QString>();
        awaitSignal(connect(&window_.laboratory(), &LaboratoryController::calibrationReady, this, seen));
        connections_.append(connect(&window_.laboratory(), &LaboratoryController::calibrationFailed, this, [problem, seen](const QString& message) {
            *problem = QStringLiteral("the calibration failed: ") + message;
            seen();
        }));
        QString why;
        started = lab.calibrateParameters(ids, &why);
        if (!started)
            error = QStringLiteral("the calibration did not start: ") + why;
        collect = [this, p, problem] {
            LaboratoryPanel& panel = window_.laboratoryPanel();
            const json r = panel.lastCalibration();
            const json result = r.value("result", json::object());
            json params = json::array();
            for (const json& q : result.value("parameters", json::array())) {
                json entry = json::object();
                for (const char* key : {"id", "estimate", "standardError", "lower", "upper", "relativeError", "identifiability", "unit"})
                    if (q.contains(key))
                        entry[key] = q[key];
                params.push_back(entry);
            }
            json out{{"calibration", r.value("id", std::string())}, {"status", r.value("status", std::string())}, {"identified", result.value("identified", false)},
                     {"parameters", params}, {"singularValues", result.value("singularValues", json::array())},
                     {"conditionNumber", result.value("conditionNumber", 0.0)}, {"reducedChiSquare", result.value("reducedChiSquare", 0.0)},
                     {"notes", r.value("notes", json::array())}, {"provenance", kLaboratoryProvenance}};
            if (!problem->isEmpty())
                return out;
            const std::string status = out["status"];
            if (p.contains("status") && status != str(p, "status")) {
                *problem = qs("the calibration's status is '" + status + "', the step expects '" + str(p, "status") + "'");
                return out;
            }
            const json expected = p.value("identifiability", json::object());  // named first: items() of a temporary dangles
            for (const auto& [name, cls] : expected.items()) {
                bool found = false;
                for (const json& q : params) {
                    const std::string id = q.value("id", std::string());
                    if (id == name || (id.size() > name.size() && id.compare(id.size() - name.size() - 1, std::string::npos, "." + name) == 0)) {
                        found = true;
                        if (cls.is_string() && q.value("identifiability", std::string()) != cls.get<std::string>())
                            *problem = qs("'" + name + "' is " + q.value("identifiability", std::string()) + ", the step expects " + cls.get<std::string>());
                    }
                }
                if (!found)
                    *problem = qs("the calibration has no parameter '" + name + "'");
                if (!problem->isEmpty())
                    return out;
            }
            if (p.value("keep", false)) {
                auto kept = panel.keepCalibration();
                if (!kept)
                    *problem = qs("the calibration was not kept: " + kept.message());
                else
                    out["kept"] = kept.value().value("id", std::string());
            }
            return out;
        };
        failed = [problem] { return *problem; };
    } else if (what.rfind("laboratory.", 0) == 0) {
        // The other operations of the Laboratory panel (REQ-CHAT-20261128-051, Demo L), each within this call.
        auto outcome = runLaboratory(what, p);
        if (!outcome) {
            error = qs(outcome.message());
            return false;
        }
        const json r = outcome.take();
        collect = [r] { return r; };
        started = true;
    } else if (what.rfind("structure.", 0) == 0 || what.rfind("metamaterial.", 0) == 0) {
        // Engineered structures (REQ-CHAT-20261128-049): their own waits (a panel's study, a focusing experiment's job).
        return beginStructureStep(what, p, error);
    } else if (what.rfind("optics.", 0) == 0) {
        // Sculpting Light (REQ-CHAT-20261206-007, RES-COPT-033), through the Optical Engineering workspace as its own buttons
        // run it: optics.scene keeps or restores a configuration and changes its parameters or a member (one undoable step
        // each); optics.design, optics.forward and optics.analysis are OpticsService jobs, awaited with the panel's signal;
        // optics.view shows one of the six views in the viewport. The outcome is the scene, the result's metrics or the
        // view's quantities, every one computed by the service.
        OpticsPanel& panel = window_.opticsPanel();
        if (auto* dock = dockFor(window_, QStringLiteral("optics"))) {
            dock->show();
            dock->raise();
        }
        auto problem = std::make_shared<QString>();
        awaitSignal(connect(&panel, &OpticsPanel::runFinished, this, [problem, seen](bool ok, const QString& message) {
            if (!ok)
                *problem = message;
            seen();
        }));
        QString why;
        started = panel.runDemoStep(what, p, &why);
        if (!started)
            error = QStringLiteral("the optical engineering step did not run: ") + why;
        collect = [this, what] { return window_.opticsPanel().stepOutcome(what); };
        failed = [problem] { return *problem; };
    } else if (what.rfind("matter.", 0) == 0) {
        // Architected matter (REQ-CHAT-20261128-050, Demo K): each operation runs within this call through the Matter panel.
        auto outcome = runMatter(what, p);
        if (!outcome) {
            error = qs(outcome.message());
            return false;
        }
        const json r = outcome.take();
        collect = [r] { return r; };
        started = true;
    } else if (what.rfind("harvester.", 0) == 0) {
        // The Energy Harvester workspace (REQ-CHAT-20261128-121): each operation runs within this call through the panel, and a
        // result that is not verified fails the step.
        auto outcome = runHarvester(what, p);
        if (!outcome) {
            error = qs(outcome.message());
            return false;
        }
        const json r = outcome.take();
        collect = [r] { return r; };
        started = true;
    } else {
        error = QStringLiteral("unknown run '%1'").arg(qs(what));
        return false;
    }
    if (!started) {
        clearWait();
        return false;
    }
    // A run that started no job finished inside the call (and said so already, or never will).
    if (window_.controller().jobs().jobs().size() == before)
        needSignal_ = false;
    startJobWait(before, collect, failed);
    return true;
}

// The Energy Harvester steps of a demonstration (REQ-CHAT-20261128-121, Demo O): each one an operation of the workspace,
// so what the viewer sees is what the panel computed; a result that is not verified, or a check that fails, fails the step.
// Architected matter (REQ-CHAT-20261128-050, Demo K), through the Matter panel so that the presenter sees each operation:
//   matter.analyze            a stack analysis (analysis, options) in the Analyze tab; its metrics, result, assumptions, warnings
//   matter.view               the 3D material view (field, options, layers {regions, layerBoundaries, interfaces, directions,
//                             field}) in the viewport; the field's statement and range
//   matter.visualize          the internal architecture (options: feature or region, voxels, solve, ...; or a stack and
//                             one of its fields) registered in the visualization workspace under matter/; the dataset
//                             ids; "clearView" first takes the stack's body out of the viewport
//   matter.manufacturability  the full report (internal geometry and layers) in the Manufacture tab; "status" expects one
//   matter.compare            architectures side by side (architectures, analyses) in the Compare tab
//   matter.evaluate           an evaluation of the service (operation, options); "tab" shows the panel's tab for it
//                             (Explore: the evaluation written out there; Workspace: the guided workflow read again)
// A refusal fails the step with the service's reason. Nothing here computes: the panel and the service do.
resonant::Result<json> DemoController::runMatter(const std::string& what, const json& p)
{
    using R = resonant::Result<json>;
    MatterPanel& panel = window_.matterPanel();
    if (auto* dock = dockFor(window_, QStringLiteral("matter"))) {
        dock->show();
        dock->raise();
    }
    const std::string architecture = str(p, "architecture");
    if (!architecture.empty()) {
        if (window_.matter().architecture(qs(architecture)).empty())
            return R::failure("the project has no architecture '" + architecture + "'");
        panel.selectArchitecture(qs(architecture));
    }
    if (p.contains("stack") && !panel.selectStack(qs(str(p, "stack"))))
        return R::failure("the architecture has no stack '" + str(p, "stack") + "'");
    const json provenance = "computed (the architecture's models in this run, from handbook values and stated, illustrative limits; nothing measured)";
    const json options = p.value("options", json::object());
    if (what == "matter.analyze") {
        const std::string analysis = str(p, "analysis");
        panel.showTab(QStringLiteral("Analyze"));
        panel.selectAnalysis(qs(analysis));
        panel.setOptions(qs(options.dump()));
        panel.runButton()->click();
        const json& r = panel.lastAnalysis();
        if (r.empty() || r.value("analysis", std::string()) != analysis)
            return R::failure("the analysis '" + analysis + "' did not run: " + panel.resultText().left(600).toStdString());
        return R(json{{"architecture", r.value("architecture", architecture)}, {"revision", r.value("revision", json())}, {"stack", r.value("stack", json())},
                      {"analysis", analysis}, {"metrics", r.value("metrics", json::object())}, {"result", r.value("result", json::object())},
                      {"assumptions", r.value("assumptions", json::array())}, {"warnings", r.value("warnings", json::array())}, {"provenance", provenance}});
    }
    if (what == "matter.view") {
        panel.showTab(QStringLiteral("3D View"));
        panel.selectViewField(qs(str(p, "field")));
        panel.setViewOptions(options.empty() ? QString() : qs(options.dump()));
        const json layers = p.value("layers", json::object());
        panel.setViewLayers(layers.value("regions", true), layers.value("layerBoundaries", true), layers.value("interfaces", true), layers.value("directions", true),
                            layers.value("field", true));
        panel.viewShowButton()->click();
        const json& view = panel.lastView();
        if (view.empty())
            return R::failure("the 3D view was not shown: " + panel.viewLegend().left(600).toStdString());
        if (!str(p, "field").empty() && view.value("field", json::object()).value("key", std::string()) != str(p, "field"))
            return R::failure("the 3D view does not show the field '" + str(p, "field") + "': " + panel.viewLegend().left(400).toStdString());
        json out = view;
        out["architecture"] = architecture;
        out["provenance"] = provenance;
        return R(out);
    }
    if (what == "matter.visualize") {
        panel.showTab(QStringLiteral("3D View"));
        if (p.value("clearView", false))
            panel.clearView();  // the body is drawn in the architecture's frame, where the cell's voxels are
        panel.setMicrostructureOptions(qs(options.dump()));
        panel.visualizeButton()->click();
        const QStringList ids = panel.lastRegistered();
        if (ids.isEmpty())
            return R::failure("nothing was registered in the visualization workspace: " + panel.visualizationText().left(600).toStdString());
        json datasets = json::array();
        for (const QString& id : ids)
            datasets.push_back(id.toStdString());
        return R(json{{"architecture", architecture}, {"datasets", datasets}, {"summary", panel.visualizationText().toStdString()}, {"provenance", provenance}});
    }
    if (what == "matter.manufacturability") {
        panel.showTab(QStringLiteral("Manufacture"));
        panel.manufactureButton()->click();
        auto report = window_.matter().evaluate(qs(architecture), QStringLiteral("manufacturability"), json::object());
        if (!report)
            return R::failure("the manufacturability was not assessed: " + report.message());
        const json& m = report.value();
        json counts = json::object(), findings = json::array();
        for (const json& f : m.value("findings", json::array())) {
            const std::string state = f.value("status", std::string());
            counts[state] = counts.value(state, 0) + 1;
            if (state == "violated" || state == "satisfied")
                findings.push_back({{"question", f.value("question", std::string())}, {"element", f.value("element", std::string())}, {"status", state},
                                    {"message", f.value("message", std::string())}, {"values", f.value("values", json::object())}});
        }
        const std::string status = m.value("status", std::string());
        if (p.contains("status") && status != str(p, "status"))
            return R::failure("the manufacturability is '" + status + "', the step expects '" + str(p, "status") + "'");
        return R(json{{"architecture", architecture}, {"status", status}, {"counts", counts}, {"findings", findings}, {"shown", panel.manufactureStatus().toStdString()},
                      {"provenance", provenance}});
    }
    if (what == "matter.compare") {
        QStringList ids;
        for (const json& id : p.value("architectures", json::array()))
            if (id.is_string())
                ids << qs(id.get<std::string>());
        panel.showTab(QStringLiteral("Compare"));
        if (!panel.compareArchitectures(ids, p.value("analyses", json::array())))
            return R::failure("the architectures were not compared: " + panel.statusText().toStdString());
        const json& c = panel.lastComparison();
        json refusals = json::object();
        for (const json& column : c.value("architectures", json::array()))
            if (!column.value("refusals", json::object()).empty())
                refusals[column.value("architecture", std::string())] = column["refusals"];
        return R(json{{"architectures", p.value("architectures", json::array())}, {"metrics", c.value("metrics", json::object())}, {"refusals", refusals},
                      {"note", c.value("note", std::string())}, {"provenance", provenance}});
    }
    if (what == "matter.evaluate") {
        if (p.contains("tab") && !panel.showTab(qs(str(p, "tab"))))
            return R::failure("the Matter panel has no tab '" + str(p, "tab") + "'");
        if (str(p, "tab") == "Workspace")
            panel.showWorkspace();
        auto r = window_.matter().evaluate(qs(architecture), qs(str(p, "operation")), options);
        if (!r)
            return R::failure("the evaluation '" + str(p, "operation") + "' was refused: " + r.message());
        json out = r.value();
        if (str(p, "tab") == "Explore")
            panel.showEvaluation(qs(str(p, "operation")), out);
        out["provenance"] = provenance;
        return R(out);
    }
    return R::failure("no matter operation '" + what + "' (matter.analyze, matter.view, matter.visualize, matter.manufacturability, matter.compare, "
                      "matter.evaluate)");
}

resonant::Result<json> DemoController::runHarvester(const std::string& what, const json& p)
{
    using R = resonant::Result<json>;
    EnergyHarvesterPanel& h = window_.energyHarvesterPanel();
    if (auto* dock = dockFor(window_, QStringLiteral("energy-harvester"))) {
        dock->show();
        dock->raise();
    }
    if (p.contains("device") && !h.selectDevice(qs(str(p, "device"))))
        return R::failure("the project has no energy harvester '" + str(p, "device") + "'");
    if (p.contains("startHz") || p.contains("endHz") || p.contains("points"))
        h.setRange(p.value("startHz", 0.0), p.value("endHz", 0.0), p.value("points", 121));
    if (p.contains("frequencyHz"))
        h.setFrequency(p.value("frequencyHz", 0.0));
    const json provenance = "computed (reduced-order models of this run; no measurement)";
    if (what == "harvester.analysis") {
        h.setAnalysis(qs(str(p, "analysis", "harmonic")));
        h.run();
        const json& out = h.lastResult();
        if (out.empty() || out.value("operation", std::string()) != str(p, "analysis", "harmonic"))
            return R::failure("the analysis did not run: " + h.statusText().toStdString());
        const json result = out.value("result", json::object());
        if (out["operation"] == "harmonic" && !result.value("verified", false))
            return R::failure("the steady state's energy accounting is not verified");
        return R(json{{"device", out.value("device", json())}, {"revision", out.value("revision", json())}, {"operation", out["operation"]},
                      {"fidelity", out.value("fidelity", json())}, {"configuration", out.value("configuration", json())}, {"provenance", provenance}});
    }
    if (what == "harvester.scene") {
        if (p.contains("style"))
            h.setStyle(qs(str(p, "style")));
        h.computeScene();
        if (h.rows("scene") <= 0)
            return R::failure("no scene: " + h.statusText().toStdString());
        // "show": the dataset (or datasets) drawn in the viewport, in order.
        const json show = p.value("show", json());
        for (const json& id : show.is_array() ? show : show.is_string() ? json::array({show}) : json::array()) {
            QString why;
            if (!h.showDataset(qs(id.get<std::string>()), &why))
                return R::failure("the scene's dataset '" + id.get<std::string>() + "' is not shown: " + why.toStdString());
        }
        return R(json{{"datasets", h.rows("scene")}, {"instant", h.rows("instant")}, {"status", h.statusText().toStdString()}, {"provenance", provenance}});
    }
    if (what == "harvester.compare") {
        int ticked = 0;
        const json designs = p.value("designs", json::array());
        for (int row = 0; row < h.designRows(); ++row)
            h.checkDesign(row, false);
        for (const json& id : designs) {
            const int row = h.designRow(qs(id.get<std::string>()));
            if (row < 0)
                return R::failure("no device or revision '" + id.get<std::string>() + "' to compare with");
            h.checkDesign(row, true);
            ++ticked;
        }
        h.compare();
        if (h.rows("comparison") != ticked + 1)
            return R::failure("the comparison did not run: " + h.statusText().toStdString());
        return R(json{{"designs", h.rows("comparison")}, {"status", h.statusText().toStdString()}, {"provenance", provenance}});
    }
    if (what == "harvester.check") {
        h.check();
        if (h.rows("check") <= 0)
            return R::failure("no diagnostics: " + h.statusText().toStdString());
        for (int row = 0; row < h.rows("check"); ++row)
            if (h.cell("check", row, 1) == QLatin1String("fail"))
                return R::failure("a conservation check failed: " + h.cell("check", row, 0).toStdString());
        return R(json{{"checks", h.rows("check")}, {"summary", h.validationSummary().toStdString()}, {"provenance", provenance}});
    }
    if (what == "harvester.study") {
        // The reference study through the service; its report and exports go into the run folder as application output.
        json request = {{"operation", "reference-study"}};
        for (const char* key : {"device", "revision", "startHz", "endHz", "points", "optimizationEvaluations", "robustSamples", "optimizationPoints"})
            if (p.contains(key))
                request[key] = p[key];
        auto out = window_.energyHarvester().evaluate(request);
        if (!out)
            return R::failure("the reference study did not run: " + out.message());
        const json r = out.value().value("result", json::object());
        const json study = r.value("study", json::object());
        const std::string runId = study.value("runId", std::string());
        if (runId.empty())
            return R::failure("the reference study returned no run id");
        std::vector<std::pair<std::string, std::string>> files = {{runId + "-report.md", r.value("report", std::string())},
                                                                   {runId + "-report.html", r.value("reportHtml", std::string())},
                                                                   {runId + ".json", study.dump(2)}};
        // Bound to a named value first: items() of a temporary dangles in a range-for.
        const json exports = r.value("exports", json::object());
        for (const auto& [what_, csv] : exports.items())
            files.push_back({runId + "-" + what_ + ".csv", csv.get<std::string>()});
        json written = json::array();
        for (const auto& [name, content] : files) {
            const QString path = QDir(runDirectory_).absoluteFilePath(qs(name));
            QFile f(path);
            if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
                return R::failure("the study's file " + name + " could not be written");
            f.write(QByteArray::fromStdString(content));
            f.close();
            RunExport e;
            e.step = sequence_.steps[static_cast<size_t>(index_)].id;
            e.file = name;
            e.method = "EnergyHarvesterService.EvaluateEnergyHarvester (reference-study)";
            e.sha256 = sha256OfFile(path.toStdString());
            e.bytes = static_cast<std::uint64_t>(content.size());
            run_.exports.push_back(e);
            written.push_back({{"file", name}, {"sha256", e.sha256}});
        }
        return R(json{{"runId", runId}, {"device", study.value("device", json())}, {"revision", study.value("revision", json())}, {"files", written},
                      {"provenance", provenance}});
    }
    return R::failure("unknown energy-harvester step '" + what + "'");
}

// The laboratory steps of a demonstration (REQ-CHAT-20261128-051, Demo L) other than the calibration job: each one an
// operation of the Laboratory panel, so what the viewer sees is what the panel did; a refused or failed operation, or a
// verdict or status other than the step names, fails the step.
resonant::Result<json> DemoController::runLaboratory(const std::string& what, const json& p)
{
    using R = resonant::Result<json>;
    LaboratoryPanel& lab = window_.laboratoryPanel();
    if (auto* dock = dockFor(window_, QStringLiteral("laboratory"))) {
        dock->show();
        dock->raise();
    }
    if (p.contains("study"))
        lab.selectStudy(qs(str(p, "study")));
    if (what == "laboratory.import") {
        const std::string file = str(p, "file");
        if (file.empty())
            return R::failure("an import names its file");
        auto r = lab.importFile(resolve(qs(file)), qs(str(p, "role", "raw")));
        if (!r)
            return R::failure("the file was not imported: " + r.message());
        const json& report = r.value();
        if (!report.value("accepted", false))
            return R::failure("the import report does not accept " + file + ": " + std::to_string(report.value("errors", 0)) + " errors");
        lab.showTab(QStringLiteral("data"));
        json summary = json::object();
        for (const char* key : {"id", "file", "format", "sha256", "bytes", "rows", "columns", "kind", "provenance", "errors", "warnings", "datasets"})
            if (report.contains(key))
                summary[key] = report[key];
        return R(json{{"file", file}, {"role", str(p, "role", "raw")}, {"report", summary}, {"provenance", kLaboratoryProvenance}});
    }
    if (what == "laboratory.compare") {
        const QString measured = laboratoryDataset(lab, p, "measured");
        if (measured.isEmpty())
            return R::failure("the study has no dataset to compare: import it first");
        // The study's model: nominal, calibrated (the kept estimates) or stated (the step's parameters, such as
        // those synthetic data were generated with: REQ-CHAT-20261204-007).
        const std::string model = str(p, "model", "nominal");
        if (model != "nominal" && model != "calibrated" && model != "stated")
            return R::failure("the comparison's model is nominal, calibrated or stated, not '" + model + "'");
        const bool calibrated = model == "calibrated";
        const json stated = model == "stated" ? p.value("parameters", json::object()) : json();
        if (model == "stated" && (!stated.is_object() || stated.empty()))
            return R::failure("a comparison at stated parameters names them: \"parameters\": {\"<parameter id>\": value}");
        if (model == "stated")
            for (const auto& [id, v] : stated.items())
                if (!v.is_number())
                    return R::failure("the stated parameter '" + id + "' is not a number");
        auto r = lab.compareStudy(qs(str(p, "kind", "transient")), measured, calibrated, stated);
        if (!r)
            return R::failure("the comparison did not run: " + r.message());
        lab.showTab(QStringLiteral("compare"));
        const json& rec = r.value();
        const std::string verdict = rec.value("verdict", std::string());
        if (p.contains("verdict") && verdict.rfind(str(p, "verdict"), 0) != 0)
            return R::failure("the comparison's verdict is '" + verdict + "', the step expects '" + str(p, "verdict") + "'");
        // A transient comparison states fractionWithin, a response comparison fractionWithinCombined (and its metrics under base).
        const json& compared = rec.value("result", json::object());
        const double within = compared.contains("fractionWithin") ? compared.value("fractionWithin", -1.0) : compared.value("fractionWithinCombined", -1.0);
        if (p.contains("minFractionWithin") && !(within >= p.value("minFractionWithin", 0.0)))
            return R::failure("the fraction of points within the combined uncertainty is " + std::to_string(within) + ", the step expects at least " +
                              std::to_string(p.value("minFractionWithin", 0.0)));
        json out{{"record", rec.value("id", std::string())}, {"name", rec.value("name", std::string())}, {"measured", measured.toStdString()},
                 {"model", calibrated ? "calibrated (" + lab.keptCalibration().toStdString() + ")" : model == "stated" ? rec.value("name", std::string()) : std::string("nominal")},
                 {"verdict", verdict},
                 {"provenance", kLaboratoryProvenance}};
        if (model == "stated")
            out["parameters"] = stated;
        const json result = rec.value("result", json::object());
        for (const char* key : {"rms", "maxDeviation", "normalizedRms", "fractionWithin", "correlation", "unit", "points", "spectralSimilarity"})
            if (result.contains(key))
                out[key] = result[key];
        if (!out.contains("fractionWithin") && within >= 0.0)
            out["fractionWithin"] = within;
        const json base = result.value("base", json::object());
        for (const char* key : {"points", "rmsMagnitudeErrorDb", "maxMagnitudeErrorDb", "rmsPhaseErrorDeg"})
            if (base.contains(key) && !out.contains(key))
                out[key] = base[key];
        return R(out);
    }
    if (what == "laboratory.validate") {
        if (lab.keptCalibration().isEmpty())
            return R::failure("there is no kept calibration to validate");
        auto r = lab.validateKept();
        if (!r)
            return R::failure("the validation did not run: " + r.message());
        lab.showTab(QStringLiteral("calibrate"));
        const std::string status = r.value().value("status", std::string());
        if (p.contains("status") && status != str(p, "status"))
            return R::failure("the validation's status is '" + status + "', the step expects '" + str(p, "status") + "'");
        return R(json{{"validation", r.value().value("id", std::string())}, {"calibration", lab.keptCalibration().toStdString()}, {"status", status},
                      {"datasets", r.value().value("datasets", json::array())}, {"performance", r.value().value("validationPerformance", json::array())},
                      {"provenance", kLaboratoryProvenance}});
    }
    if (what == "laboratory.apply") {
        if (lab.keptCalibration().isEmpty())
            return R::failure("there is no kept calibration to apply");
        auto r = lab.applyKept();
        if (!r)
            return R::failure("the calibration was not applied: " + r.message());
        lab.showTab(QStringLiteral("calibrate"));
        return R(json{{"calibration", lab.keptCalibration().toStdString()}, {"applied", r.value()}, {"provenance", kLaboratoryProvenance}});
    }
    if (what == "laboratory.preserve") {
        auto r = lab.checkOriginalRecord();
        if (!r)
            return R::failure("the original record could not be checked: " + r.message());
        lab.showTab(QStringLiteral("report"));
        const json& v = r.value();
        if (!v.value("preserved", false)) {
            for (const json& c : v.value("checks", json::array()))
                if (c.value("status", std::string()) != "preserved")
                    return R::failure("the original record is not preserved: " + c.value("check", std::string()) + " " + c.value("subject", std::string()) + " - " +
                                      c.value("detail", std::string()));
            return R::failure("the original record is not preserved");
        }
        json statuses = json::array();
        for (const json& c : v.value("checks", json::array()))
            statuses.push_back({{"check", c.value("check", std::string())}, {"subject", c.value("subject", std::string())}, {"status", c.value("status", std::string())}});
        return R(json{{"preserved", true}, {"checks", statuses}, {"records", v.value("records", json::object())}, {"provenance", "computed: checked, nothing changed"}});
    }
    if (what == "laboratory.report") {
        auto r = lab.generateReport();
        if (!r)
            return R::failure("the study's report could not be made: " + r.message());
        lab.showTab(QStringLiteral("report"));
        const std::string name = str(p, "file", "laboratory-report.md");
        if (name.empty() || name.find('/') != std::string::npos || name.find("..") != std::string::npos)
            return R::failure("the report's file is a plain name in the run folder");
        const QString path = QDir(runDirectory_).absoluteFilePath(qs(name));
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return R::failure("the report " + name + " could not be written");
        const QByteArray bytes = r.value().toUtf8();
        f.write(bytes);
        f.close();
        RunExport e;
        e.step = sequence_.steps[static_cast<size_t>(index_)].id;
        e.file = name;
        e.method = "LaboratoryService.Report (markdown)";
        e.sha256 = sha256OfFile(path.toStdString());
        e.bytes = static_cast<std::uint64_t>(bytes.size());
        run_.exports.push_back(e);
        return R(json{{"file", name}, {"sha256", e.sha256}, {"bytes", e.bytes}, {"provenance", kLaboratoryProvenance}});
    }
    return R::failure("unknown laboratory step '" + what + "'");
}

// The outcome of an accounting run (REQ-CHAT-20261128-052, Demo M): the energy check of the whole system, the energy's
// breakdown, the junctions; what the step names (status, inputs, junctions within) is checked.
json DemoController::accountingOutcome(AccountingPanel& panel, const json& p, QString& problem)
{
    const json& report = panel.report();
    json energy = json::object(), breakdown = json::object(), inputs = json::array();
    for (const json& c : report.value("checks", json::array()))
        if (c.value("model", std::string()) == "energy.total")
            for (const char* key : {"status", "residual", "numericalError", "tolerance", "attribution", "unit"})
                if (c.contains(key))
                    energy[key] = c[key];
    for (const json& b : report.value("breakdown", json::array()))
        if (b.value("family", std::string()) == "energy") {
            for (const char* key : {"input", "output", "dissipated", "stored", "residual", "unit", "status"})
                if (b.contains(key))
                    breakdown[key] = b[key];
            for (const json& x : b.value("contributions", json::array()))
                if (x.value("role", std::string()) == "input")
                    inputs.push_back(x.value("mechanism", std::string()));
        }
    json junctions = json::array();
    bool closed = true;
    for (const json& j : resonant::coupling::accountingJunctions(panel.result())) {
        junctions.push_back({{"junction", j.value("junction", std::string())}, {"status", j.value("status", std::string())},
                             {"difference", j.value("difference", 0.0)}, {"tolerance", j.value("tolerance", 0.0)}});
        closed = closed && j.value("status", std::string()) == "within";
    }
    const json out{{"study", panel.result().value("study", json())}, {"energy", energy}, {"breakdown", breakdown}, {"inputs", inputs},
                   {"junctions", junctions}, {"provenance", "computed (the coupled engine and the accounting of this run; nothing measured)"}};
    if (!problem.isEmpty())
        return out;
    if (p.contains("status") && energy.value("status", std::string()) != str(p, "status"))
        problem = qs("the energy check is '" + energy.value("status", std::string()) + "', the step expects '" + str(p, "status") + "'");
    else if (p.contains("inputs") && inputs != p["inputs"])
        problem = qs("the inputs are " + inputs.dump() + ", the step expects " + p["inputs"].dump());
    else if (str(p, "junctions") == "within" && (!closed || junctions.empty()))
        problem = QStringLiteral("a junction of the ledger is not within its tolerance");
    return out;
}

resonant::Result<json> DemoController::runAccounting(const std::string& what, const json& p)
{
    using R = resonant::Result<json>;
    AccountingPanel& acc = window_.accountingPanel();
    if (auto* dock = dockFor(window_, QStringLiteral("accounting"))) {
        dock->show();
        dock->raise();
    }
    EnergyFlowPresenter& flow = window_.energyFlow();
    if (what == "accounting.scene") {
        if (p.contains("study"))
            acc.selectStudy(qs(str(p, "study")));
        json view = {{"map", str(p, "map", "em-density")}, {"vectors", str(p, "vectors", "poynting")}, {"tracers", p.value("tracers", false)}};
        auto shown = window_.showEnergyScene(acc.currentStudy(), view);
        if (!shown)
            return R::failure("the energy scene could not be shown: " + shown.message());
        json r = shown.take();
        if (!r.value("closed", false))
            return R::failure("a junction of the energy scene is not within its tolerance");
        const std::string frame = p.contains("frame") ? (p["frame"].is_boolean() ? (p["frame"].get<bool>() ? "plane" : "") : str(p, "frame")) : std::string();
        if (!frame.empty() && frame != "plane" && frame != "slab")
            return R::failure("an energy scene is framed as 'plane' or 'slab', not '" + frame + "'");
        if (!frame.empty()) {
            // Face on, the whole plane (or the slab with half its thickness either side) in view; a narrow viewport is
            // filled by its height or its width, whichever needs more.
            const json placement = r.value("placement", json::object());
            const json lo = placement.value("min", json::array()), hi = placement.value("max", json::array());
            if (lo.size() == 3 && hi.size() == 3) {
                Aabb box;
                const double margin = 0.5 * (placement.value("exitFace", 0.0) - placement.value("incidentFace", 0.0));
                const double z0 = frame == "slab" ? placement.value("incidentFace", 0.0) - margin : lo[2].get<double>();
                const double z1 = frame == "slab" ? placement.value("exitFace", 0.0) + margin : hi[2].get<double>();
                box.extend(Vec3(lo[0].get<double>(), lo[1].get<double>(), z0));
                box.extend(Vec3(hi[0].get<double>(), hi[1].get<double>(), z1));
                ViewportWidget& v = window_.viewport();
                v.viewFront();
                v.frameBox(box);
                auto& cam = v.camera();
                const double aspect = v.width() > 0 && v.height() > 0 ? static_cast<double>(v.width()) / v.height() : 1.0;
                const double t = std::tan(0.5 * cam.verticalFov);
                cam.distance = std::max(cam.distance, 1.15 * std::max(0.5 * box.size().z() / t, 0.5 * box.size().x() / (aspect * t)));
                v.refresh();
            }
        }
        if (const QString why = expectationProblem(p.value("expect", json::array()), r); !why.isEmpty())
            return R::failure(why.toStdString());
        r["provenance"] = "computed (the exact layered solution and the coupled engine of this run; nothing measured)";
        return R(r);
    }
    if (what == "accounting.flow") {
        if (p.value("stop", false)) {
            flow.stop();
            return R(json{{"playing", false}});
        }
        const double seconds = p.value("loopSeconds", 6.0);
        // A recording follows its own clock frame by frame; otherwise the tracers follow the wall clock.
        if (Status s = flow.play(seconds, frameRate_ <= 0.0); !s)
            return R::failure(s.message());
        if (frameRate_ > 0.0)
            flow.followFrames(*this, frameRate_);
        if (p.contains("minSlowdown") && flow.slowdown() < p.value("minSlowdown", 0.0))
            return R::failure("the tracers are slowed down " + std::to_string(flow.slowdown()) + " times, less than the step states");
        return R(json{{"playing", true}, {"loopSeconds", seconds}, {"energyLoopSeconds", flow.scene() ? flow.scene()->loopSeconds : 0.0},
                      {"slowdown", flow.slowdown()}, {"provenance", "computed (the energy's transport velocity; shown slowed down by the stated factor)"}});
    }
    return R::failure("unknown accounting step '" + what + "'");
}

// The engineered structures' steps of a demonstration (REQ-CHAT-20261128-049, Demo J). structure.analyze and structure.sweep
// operate the Functional Structures panel and wait for its study; metamaterial.focus runs a focusing experiment as a job and
// registers its datasets in the visualization workspace under "metamaterial/<as>"; metamaterial.compare sets two of this
// run's focusing experiments (and the wave experiment's two configurations, when they are current) against each other and
// writes the comparison into the run folder.
bool DemoController::beginStructureStep(const std::string& what, const json& p, QString& error)
{
    const size_t before = window_.controller().jobs().jobs().size();
    const auto showPanel = [this] {
        if (QDockWidget* dock = dockFor(window_, QStringLiteral("functional"))) {
            dock->show();
            dock->raise();
        }
    };
    if (what == "structure.analyze" || what == "structure.sweep") {
        FunctionalPanel& panel = window_.functionalPanel();
        const QString id = qs(str(p, "structure"));
        showPanel();
        panel.selectStructure(id);
        if (id.isEmpty() || panel.currentStructure() != id) {
            error = QStringLiteral("the project has no functional structure '%1'").arg(id);
            return false;
        }
        auto resultId = std::make_shared<QString>();
        auto failure = std::make_shared<QString>();
        needSignal_ = true;
        signalSeen_ = false;
        connections_.append(connect(&window_.functional(), &FunctionalController::resultReady, this, [this, resultId](const QString& rid, const QString&) {
            *resultId = rid;
            signalSeen_ = true;
            QTimer::singleShot(0, this, &DemoController::checkJobs);
        }));
        connections_.append(connect(&window_.functional(), &FunctionalController::studyFailed, this, [this, failure](const QString& message) {
            *failure = message;
            signalSeen_ = true;
            QTimer::singleShot(0, this, &DemoController::checkJobs);
        }));
        if (what == "structure.analyze")
            panel.analyzeButton()->click();
        else
            panel.startSweep(qs(str(p, "parameter")), p.value("from", 0.0), p.value("to", 0.0), p.value("points", 5), qs(str(p, "metric")));
        if (window_.controller().jobs().jobs().size() == before) {
            clearWait();
            error = QStringLiteral("the study did not start: ") + panel.statusText();
            return false;
        }
        const std::string curve = str(p, "curve");
        const std::string metric = str(p, "metric");
        startJobWait(
            before,
            [this, resultId, what, curve, metric] {
                const json r = window_.functional().result(*resultId);
                json out = {{"structure", r.value("structure", json::object()).value("id", std::string())},
                            {"analysis", r.value("analysis", json::object()).value("kind", std::string())},
                            {"provenance", "computed (the structure's analysis in this run; no measurement)"}};
                if (what == "structure.analyze") {
                    json metrics = json::object();
                    for (const json& m : r.value("metrics", json::array()))
                        if (m.contains("key") && m.contains("value"))
                            metrics[m["key"].get<std::string>()] = m["value"];
                    out["metrics"] = metrics;
                    json curves = json::array();
                    for (const json& c : r.value("curves", json::array()))
                        curves.push_back(c.value("id", std::string()));
                    out["curves"] = curves;
                    out["warnings"] = r.value("warnings", json::array());
                    out["model"] = r.value("model", json::object()).value("id", std::string());
                    if (!curve.empty()) {
                        FunctionalPanel& panel = window_.functionalPanel();
                        const int index = static_cast<int>(panel.curveChoices().indexOf(qs(curve)));
                        if (index >= 0) {
                            panel.showCurve(index);
                            showFunctionalPlot(panel);
                        }
                        out["curveShown"] = index >= 0 ? json(curve) : json(nullptr);
                    }
                } else {
                    // The sweep's points as (parameter value, metric) pairs, and the best of them by the metric.
                    const json axes = r.value("axes", json::array());
                    const std::string parameter = axes.empty() ? std::string() : axes[0].value("parameter", std::string());
                    json points = json::array();
                    double bestValue = 0.0, bestMetric = -std::numeric_limits<double>::infinity();
                    for (const json& point : r.value("points", json::array())) {
                        if (point.value("status", std::string()) != "ok")
                            continue;
                        const json values = point.value("values", json::object());
                        const json metrics = point.value("metrics", json::object());
                        if (!values.contains(parameter) || !metrics.contains(metric) || !metrics[metric].is_number())
                            continue;
                        const double x = values[parameter].get<double>(), y = metrics[metric].get<double>();
                        points.push_back({x, y});
                        if (y > bestMetric) {
                            bestMetric = y;
                            bestValue = x;
                        }
                    }
                    showFunctionalPlot(window_.functionalPanel());
                    out["parameter"] = parameter;
                    out["metric"] = metric;
                    out["points"] = points;
                    if (!points.empty())
                        out["best"] = {{"value", bestValue}, {"metric", bestMetric}};
                }
                return out;
            },
            [resultId, failure, what] {
                if (!failure->isEmpty())
                    return QStringLiteral("the study failed: ") + *failure;
                return resultId->isEmpty() ? QStringLiteral("the study returned no result") : QString();
            });
        return true;
    }
    if (what == "metamaterial.focus") {
        const std::string id = str(p, "structure");
        auto all = functional::structuresOf(window_.controller().project());
        if (!all) {
            error = qs(all.message());
            return false;
        }
        const auto found = std::find_if(all.value().begin(), all.value().end(), [&](const functional::FunctionalStructure& f) { return f.id == id; });
        if (found == all.value().end()) {
            error = QStringLiteral("the project has no functional structure '%1'").arg(qs(id));
            return false;
        }
        functional::Values overrides;
        const json set = p.value("set", json::object());  // named: items() of a temporary would dangle
        for (const auto& [key, value] : set.items()) {
            if (!value.is_number()) {
                error = QStringLiteral("set: '%1' needs a number").arg(qs(key));
                return false;
            }
            overrides[key] = value.get<double>();
        }
        auto copy = deserializeProject(serializeProject(window_.controller().project()));
        if (!copy) {
            error = qs(copy.message());
            return false;
        }
        const std::shared_ptr<const Project> project(std::move(copy.value().project));
        auto job = std::make_shared<FocusingRunJob>(project, *found, overrides);
        window_.controller().submitJob(job);
        needSignal_ = false;
        const std::string name = str(p, "as", id);
        const json box = p.value("box", json::array());
        auto problem = std::make_shared<QString>();
        startJobWait(
            before,
            [this, job, id, name, box, problem] {
                if (!job->result)
                    return json::object();
                const coupling::StructureFocusingRun& run = *job->result;
                // The power is taken around the structure: the rectangle given, or the structure's own box widened by a cell
                // of the lattice along the wave and one and a half across it, which keeps its sides in the air.
                Vec3 lower = run.structureBounds[0] - Vec3(0.01, 0.015, 0.0), upper = run.structureBounds[1] + Vec3(0.01, 0.015, 0.0);
                if (box.is_array() && box.size() == 2 && box[0].size() == 2 && box[1].size() == 2) {
                    lower = Vec3(box[0][0].get<double>(), box[0][1].get<double>(), 0.0);
                    upper = Vec3(box[1][0].get<double>(), box[1][1].get<double>(), 0.0);
                }
                auto power = fdtd::powerBox(*run.result, lower, upper);
                if (!power) {
                    *problem = QStringLiteral("the power around the structure: ") + qs(power.message());
                    return json::object();
                }
                json out = focusSummary(run, power.value());
                out["structure"] = id;
                out["as"] = name;
                // The flow's streamlines start at the box's front side, downstream of the source.
                out["datasets"] = window_.visualization().registerFocusing("metamaterial/" + name, run.result, lower.x());
                out["provenance"] = "computed (a two-dimensional steady full-wave field of this run, with and without the structure; no measurement)";
                focusRuns_[name] = out;
                focusResults_[name] = run.result;
                return out;
            },
            [job, problem] {
                if (!problem->isEmpty())
                    return *problem;
                return job->result ? QString() : QStringLiteral("the focusing experiment produced no result");
            });
        return true;
    }
    if (what == "metamaterial.difference") {
        // Two focusing experiments of this run on one grid: the engineered structure's energy density minus its reference
        // geometry's, as a map in the visualization workspace, and the numbers that compare them (REQ-CHAT-20261128-091).
        const std::string engineered = str(p, "engineered"), reference = str(p, "reference");
        const std::string name = str(p, "as", engineered + "-minus-" + reference);
        const auto a = focusResults_.find(engineered), b = focusResults_.find(reference);
        if (a == focusResults_.end() || b == focusResults_.end()) {
            error = QStringLiteral("the difference needs two focusing experiments of this run ('%1' and '%2')").arg(qs(engineered), qs(reference));
            return false;
        }
        auto difference = coupling::focusEnergyDifferenceDataset(a->second, b->second);
        if (!difference) {
            error = qs(difference.message());
            return false;
        }
        const std::string dataset = "metamaterial/" + name + "/energy-difference";
        window_.visualization().registerField(dataset, std::make_shared<const visualization::FieldDataset>(difference.take()));
        const json& e = focusRuns_[engineered];
        const json& r = focusRuns_[reference];
        const double ew = e.value("targetMeanEnergyDensity", 0.0), rw = r.value("targetMeanEnergyDensity", 0.0);
        const json out = {{"engineered", engineered},
                          {"reference", reference},
                          {"dataset", dataset},
                          {"targetMeanDifference", ew - rw},
                          {"targetMeanRatio", rw > 0.0 ? ew / rw : 0.0},
                          {"gainDifference", e.value("gain", 0.0) - r.value("gain", 0.0)},
                          {"concentrationRatioDifference", e.value("concentrationRatio", 0.0) - r.value("concentrationRatio", 0.0)},
                          {"provenance", "computed (the difference of two steady full-wave fields of this run; no measurement)"}};
        needSignal_ = false;
        startJobWait(before, [out] { return out; }, {});
        return true;
    }
    if (what == "metamaterial.compare") {
        auto compared = compareFocusing(p);
        if (!compared) {
            error = qs(compared.message());
            return false;
        }
        const json out = compared.take();
        needSignal_ = false;
        startJobWait(before, [out] { return out; }, {});
        return true;
    }
    error = QStringLiteral("unknown run '%1'").arg(qs(what));
    return false;
}

// Two focusing experiments of this run set against each other (REQ-CHAT-20261128-049): the ratios of their measures, the
// wave experiment's two configurations when both are current, and the whole of it written into the run folder.
resonant::Result<json> DemoController::compareFocusing(const json& p)
{
    using R = resonant::Result<json>;
    const std::string engineered = str(p, "engineered"), reference = str(p, "reference");
    const auto e = focusRuns_.find(engineered), r = focusRuns_.find(reference);
    if (e == focusRuns_.end() || r == focusRuns_.end())
        return R::failure("the comparison needs two focusing experiments of this run ('" + engineered + "' and '" + reference + "')");
    const auto ratio = [](const json& a, const json& b, const char* key) {
        const double x = a.value(key, 0.0), y = b.value(key, 0.0);
        return y > 0.0 ? x / y : 0.0;
    };
    json out = {{"engineered", engineered},
                {"reference", reference},
                {"gainRatio", ratio(e->second, r->second, "gain")},
                {"concentrationRatio", ratio(e->second, r->second, "concentrationRatio")},
                {"engineeredGain", e->second.value("gain", 0.0)},
                {"referenceGain", r->second.value("gain", 0.0)},
                {"engineeredReflectedShare", e->second.value("reflectedShare", 0.0)},
                {"referenceReflectedShare", r->second.value("reflectedShare", 0.0)},
                {"balanceResidual", std::max(e->second.value("balanceResidual", 0.0), r->second.value("balanceResidual", 0.0))},
                {"threeDimensional", nullptr}};
    // The wave experiment's configurations, in three dimensions, when both are current.
    const WaveAnimationController& wave = window_.waveAnimation();
    const int a = wave.slotOf("reference"), b = wave.slotOf("engineered");
    if (a >= 0 && b >= 0) {
        const WaveAnimationController::Slot& ref = wave.entries()[static_cast<size_t>(a)];
        const WaveAnimationController::Slot& eng = wave.entries()[static_cast<size_t>(b)];
        if (ref.result && eng.result && !ref.stale && !eng.stale && ref.metrics.valid && eng.metrics.valid) {
            json three = fdtd::compareMetrics(ref.metrics, eng.metrics);
            three["frequencyScale"] = eng.frequencyScale;
            out["threeDimensional"] = three;
        }
    }
    json runs = json::object();
    for (const auto& [name, summary] : focusRuns_)
        runs[name] = summary;
    const json report = {{"format", "resonant.focusing-comparison"},
                         {"version", 1},
                         {"comparison", out},
                         {"runs", runs},
                         {"provenance", "computed in this run by the full-wave solver (two-dimensional steady fields; the three-dimensional wave "
                                        "experiment where present); nothing measured"}};
    const std::string file = str(p, "file", "focusing-comparison.json");
    if (file.find('/') != std::string::npos || file.find('\\') != std::string::npos)
        return R::failure("the comparison's file is a plain file name in the run folder");
    const QString path = QDir(runDirectory_).absoluteFilePath(qs(file));
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return R::failure("the comparison could not be written to the run folder");
    const QByteArray bytes = QByteArray::fromStdString(report.dump(2) + "\n");
    f.write(bytes);
    f.close();
    RunExport x;
    x.step = sequence_.steps[static_cast<size_t>(index_)].id;
    x.file = file;
    x.method = "Demo Studio metamaterial.compare (this run's focusing experiments)";
    x.sha256 = sha256OfFile(path.toStdString());
    x.bytes = static_cast<std::uint64_t>(bytes.size());
    run_.exports.push_back(x);
    out["file"] = file;
    out["sha256"] = x.sha256;
    out["provenance"] = "computed (ratios of this run's calculations; no measurement)";
    return R(out);
}

bool DemoController::beginWorkflow(const json& p, QString& error)
{
    const auto w = automation::WorkflowLibrary::instance().find(str(p, "id"));
    if (!w) {
        error = QStringLiteral("no workflow '%1'").arg(qs(str(p, "id")));
        return false;
    }
    const json params = p.value("parameters", json::object());
    if (auto r = automation::resolveParameters(*w, params); !r) {
        error = qs(r.message());
        return false;
    }
    auto job = std::make_shared<automation::WorkflowJob>(serializeProject(window_.controller().project()), *w, params,
                                                          QDir(runDirectory_).absoluteFilePath(QStringLiteral("workflow")).toStdString());
    const size_t before = window_.controller().jobs().jobs().size();
    window_.controller().submitJob(job);
    startJobWait(
        before,
        [this, job] {
            json r = json::object();
            if (const auto run = job->result()) {
                r = {{"status", std::string(automation::toString(run->status))}, {"steps", run->steps.size()}, {"message", run->message}};
                if (run->status == automation::RunStatus::Completed) {
                    auto loaded = deserializeProject(job->resultingProject());
                    if (loaded) {
                        loaded.value().project->extensions[automation::kAutomationExtensionKey] =
                            automation::appendHistory(window_.controller().project(), *run);
                        if (Status s = window_.applyProjectCopy(*loaded.value().project, QStringLiteral("Workflow: ") + qs(run->workflowId)); !s)
                            r["applyError"] = s.message();
                    }
                }
            }
            return r;
        },
        [job] {
            const auto run = job->result();
            return run && run->status == automation::RunStatus::Completed ? QString() : QStringLiteral("the workflow did not complete");
        });
    return true;
}

bool DemoController::beginPython(const json& p, QString& error)
{
    PythonSession& session = window_.pythonSession();
    window_.showPythonConsole();
    PythonConsole& console = window_.pythonConsole();
    if (!session.isRunning() && !window_.startPython()) {
        error = QStringLiteral("Python is not available: ") + session.startupError();
        return false;
    }
    consoleMark_ = static_cast<size_t>(console.outputText().size());
    // Queued before the code: the worker handles requests in order, so the
    // script always sees the project as it is now (also in a worker just started).
    if (p.value("sendProject", true))
        console.sendProject(false);
    QString code = qs(str(p, "code"));
    code.replace(QStringLiteral("${runDirectory}"), runDirectory_);
    const int id = console.runCode(code, qs(str(p, "label", "demo")));
    if (id == 0) {
        error = QStringLiteral("the console is busy");
        return false;
    }
    pythonRequest_ = id;
    wait_ = Wait::Python;
    timeout_.start(static_cast<int>(sequence_.steps[static_cast<size_t>(index_)].timeoutSeconds * 1000.0));
    connections_.append(connect(&session, &PythonSession::finished, this, [this](int rid, bool ok) {
        if (rid != pythonRequest_)
            return;
        // Let the console show the last output and the application apply any change first.
        QTimer::singleShot(0, this, [this, ok] {
            const QString output = window_.pythonConsole().outputText().mid(static_cast<int>(consoleMark_));
            json result = {{"output", output.right(4000).toStdString()}};
            finishStep(ok, ok ? QString() : QStringLiteral("the script raised an error: ") + output.right(400).trimmed(), result);
        });
    }));
    return true;
}

// --- narration (RES-DEMO-013, RES-DEMO-014) -----------------------------------

VoiceTools DemoController::voiceTools() const
{
    return voicePlayer_->tools();
}

void DemoController::setVoiceTools(const VoiceTools& tools)
{
    voicePlayer_->setTools(tools);
    soundPlayer_->setTools(tools);
}

bool DemoController::hasNarration(int index) const
{
    return index >= 0 && index < static_cast<int>(voices_.size()) && !voices_[static_cast<size_t>(index)].text.isEmpty();
}

int DemoController::previousNarrated(int index) const
{
    for (int k = std::min(index, stepCount()) - 1; k >= 0; --k)
        if (hasNarration(k))
            return k;
    return -1;
}

void DemoController::prepareNarration()
{
    voices_.assign(sequence_.steps.size(), StepVoice{});
    // The steps' other sounds: supplied files, copied into the run folder and named as supplied.
    sounds_.assign(sequence_.steps.size(), json::array());
    for (size_t k = 0; k < sequence_.steps.size(); ++k) {
        int number = 0;
        for (const StepSound& sound : sequence_.steps[k].sounds) {
            if (!sound.output.empty()) {
                // A computed sound is written by the run itself: it is found when its step begins.
                json item = {{"label", sound.label}, {"source", "computed"}, {"offset", sound.offset}, {"output", sound.output}};
                if (sound.volume != 1.0)
                    item["volume"] = sound.volume;
                if (sound.fadeIn != 0.0)
                    item["fadeIn"] = sound.fadeIn;
                if (sound.fadeOut != 0.0)
                    item["fadeOut"] = sound.fadeOut;
                sounds_[k].push_back(item);
                continue;
            }
            json item = {{"label", sound.label}, {"source", "supplied"}, {"offset", sound.offset}};
            const QString relative = QStringLiteral("sounds/%1-%2.wav").arg(k + 1, 3, 10, QLatin1Char('0')).arg(++number);
            const QString file = QDir(runDirectory_).absoluteFilePath(relative);
            QDir().mkpath(QFileInfo(file).absolutePath());
            QFile::remove(file);
            auto seconds = QFile::copy(resolve(qs(sound.file)), file) ? wavSeconds(file.toStdString()) : Result<double>::failure("it could not be copied into the run folder");
            if (seconds) {
                item["file"] = relative.toStdString();
                item["seconds"] = seconds.value();
                if (sound.volume != 1.0)
                    item["volume"] = sound.volume;
                if (sound.fadeIn != 0.0)
                    item["fadeIn"] = sound.fadeIn;
                if (sound.fadeOut != 0.0)
                    item["fadeOut"] = sound.fadeOut;
            } else {
                QFile::remove(file);
                item["reason"] = "the sound cannot be used (" + seconds.message() + "): it is left out";
                logWarning("demo", sequence_.steps[k].id + ": " + item["reason"].get<std::string>());
            }
            sounds_[k].push_back(item);
        }
    }
    const VoiceTools tools = voicePlayer_->tools();
    struct Planned {
        size_t step;
        VoicePlan plan;
        QString file, cached;
    };
    std::vector<Planned> planned;
    for (size_t k = 0; k < sequence_.steps.size(); ++k) {
        const DemoStep& step = sequence_.steps[k];
        StepVoice& v = voices_[k];
        v.text = qs(narrationText(step));
        if (v.text.isEmpty())
            continue;
        Planned p{k, planVoice(step, (demoRoot_.isEmpty() ? root_ : demoRoot_).toStdString(), tools, voice_), {}, {}};
        v.source = p.plan.source;
        v.reason = qs(p.plan.reason);
        v.engine = qs(p.plan.engine);
        // A clip per narrated step in the run folder, named by its position and step.
        QString name = qs(step.id);
        for (QChar& c : name)
            if (!c.isLetterOrNumber() && c != QLatin1Char('-') && c != QLatin1Char('_'))
                c = QLatin1Char('_');
        v.file = QStringLiteral("narration/%1-%2.wav").arg(k + 1, 3, 10, QLatin1Char('0')).arg(name);
        p.file = QDir(runDirectory_).absoluteFilePath(v.file);
        if (v.source != VoiceSource::None)
            QDir().mkpath(QFileInfo(p.file).absolutePath());
        planned.push_back(std::move(p));
    }
    // The configured voice engine: a line it has spoken before is taken from the cache (the same
    // text, the same engine: the same clip); the others are spoken now, in one start of the engine
    // when the command takes a list.
    const QDir cache(QDir(narrationCache_).absoluteFilePath(qs(tools.voiceEngine.empty() ? std::string(kUnnamedEngine) : tools.voiceEngine)));
    QList<QPair<QString, QString>> toSpeak;
    for (Planned& p : planned) {
        if (!p.plan.command)
            continue;
        cache.mkpath(QStringLiteral("."));
        StepVoice& v = voices_[p.step];
        p.cached = cache.absoluteFilePath(qs(voiceCacheName(p.plan.engine, v.text.toStdString())));
        if (wavSeconds(p.cached.toStdString()))
            v.cached = true;
        else {
            QFile::remove(p.cached);
            bool listed = false;
            for (const auto& line : toSpeak)
                listed = listed || line.first == p.cached;
            if (!listed)
                toSpeak.append({p.cached, v.text});
        }
    }
    QString commandFailure;
    if (!toSpeak.isEmpty()) {
        logInfo("demo", "narration: " + std::to_string(toSpeak.size()) + " line(s) to be spoken by the voice engine '" + tools.voiceEngine + "'");
        if (voiceCommandIsBatch(tools.voiceCommand)) {
            // The list goes into this run's own folder: runs at the same time share the cache, and a
            // list there would be overwritten (and removed) by another run's (REQ-CHAT-20261206-011).
            const QString list = QDir(runDirectory_).absoluteFilePath(QStringLiteral("narration/lines-to-speak.tsv"));
            QDir().mkpath(QFileInfo(list).absolutePath());
            if (Status s = voicePlayer_->speakBatchWithCommand(toSpeak, list); !s)
                commandFailure = qs(s.message());
        } else
            for (const auto& line : toSpeak)
                if (auto seconds = voicePlayer_->speakWithCommand(line.second, line.first); !seconds) {
                    commandFailure = qs(seconds.message());
                    QFile::remove(line.first);
                }
    }
    int recorded = 0, none = 0;
    std::map<std::string, int> synthesized;
    for (Planned& p : planned) {
        const DemoStep& step = sequence_.steps[p.step];
        StepVoice& v = voices_[p.step];
        const auto unusable = [&](const QString& why) {
            v.source = VoiceSource::None;
            v.reason = why;
            QFile::remove(p.file);
        };
        if (v.source == VoiceSource::Recorded) {
            QFile::remove(p.file);
            auto seconds = QFile::copy(qs(p.plan.file), p.file) ? wavSeconds(p.file.toStdString()) : Result<double>::failure("it could not be copied into the run folder");
            if (seconds)
                v.seconds = seconds.value();
            else
                unusable(QStringLiteral("the recording %1 cannot be used (%2): the narration is shown on screen only").arg(qs(step.narration.audio), qs(seconds.message())));
        } else if (v.source == VoiceSource::Synthesized) {
            bool spoken = false;
            QString failure;
            if (p.plan.command) {
                QFile::remove(p.file);
                auto seconds = QFile::copy(p.cached, p.file) ? wavSeconds(p.file.toStdString()) : Result<double>::failure("the voice command wrote no usable clip for this line");
                if (seconds) {
                    v.seconds = seconds.value();
                    spoken = true;
                } else {
                    // The configured voice did not speak this line: said so, and the next source is used.
                    failure = QStringLiteral("the configured voice engine '%1' did not speak this line (%2)")
                                  .arg(v.engine, commandFailure.isEmpty() ? qs(seconds.message()) : commandFailure);
                    logWarning("demo", step.id + ": " + failure.toStdString());
                    v.cached = false;
                    v.engine = tools.synthesizer.empty() ? QString() : QString::fromLatin1(kEspeakEngine);
                }
            }
            if (!spoken && !tools.synthesizer.empty()) {
                if (auto seconds = voicePlayer_->synthesize(v.text, p.file); seconds) {
                    v.seconds = seconds.value();
                    spoken = true;
                    if (!failure.isEmpty())
                        v.reason = failure + QStringLiteral("; espeak-ng was used instead");
                } else
                    failure = failure.isEmpty() ? qs(seconds.message()) : failure + QStringLiteral("; ") + qs(seconds.message());
            }
            if (!spoken)
                unusable(QStringLiteral("%1: the narration is shown on screen only").arg(failure));
        }
        if (v.source == VoiceSource::None) {
            v.file.clear();
            v.engine.clear();
            v.seconds = readingSeconds(v.text.toStdString());
            ++none;
            if (voice_)
                logWarning("demo", step.id + ": no voice - " + v.reason.toStdString());
        } else if (v.source == VoiceSource::Recorded)
            ++recorded;
        else
            ++synthesized[v.engine.toStdString()];
    }
    run_.narration = voiceStatement(recorded, synthesized, none, tools, voice_);
    run_.narration["pacing"] = pacing_ == Pacing::FollowNarration ? "each narrated step holds for the duration of its narration"
                               : pacing_ == Pacing::WaitForNext && attended_ ? "each narrated step waits for the presenter's Next"
                               : attended_ ? "narration pauses wait for the presenter's Next" : "none: steps follow one another at once";
}

void DemoController::showNarration(int index)
{
    if (!hasNarration(index))
        return;  // what was said last stays on screen until the next narration
    const StepVoice& v = voices_[static_cast<size_t>(index)];
    const DemoStep& step = sequence_.steps[static_cast<size_t>(index)];
    narration_ = v.text;
    const QString provenance = qs(narrationProvenance(step));
    voiceNote_ = v.source == VoiceSource::Recorded ? tr("voice: recorded") : v.source == VoiceSource::Synthesized ? tr("voice: synthesized (%1)").arg(v.engine) : tr("text only");
    voicePlayer_->stop();
    const int token = ++voiceToken_;
    // A live walk-through speaks the clip; a recording puts it into the video's sound track instead.
    // (A live voice is spoken as it is: volume and fades shape the recording's sound track.)
    if (v.source != VoiceSource::None && !video_ && !frameClocked() && (attended_ || pacing_ == Pacing::FollowNarration)) {
        const QString clip = QDir(runDirectory_).absoluteFilePath(v.file);
        if (voicePlayer_->tools().player.empty())
            voiceNote_ += tr(" - not spoken: %1").arg(tr("no audio player (aplay, paplay, pw-play or ffplay) was found"));
        else if (step.narration.delay > 0.0)
            QTimer::singleShot(static_cast<int>(step.narration.delay * 1000.0), this, [this, token, clip] {
                if (running_ && token == voiceToken_)
                    voicePlayer_->play(clip);
            });
        else {
            QString error;
            if (!voicePlayer_->play(clip, &error))
                voiceNote_ += tr(" - not spoken: %1").arg(error);
        }
    }
    const QString title = qs(profile_ ? profile_->name : sequence_.name);
    window_.narrationOverlay().showNarration(title, index, stepCount(), narration_, provenance, qs(step.caption), voiceNote_);
    updateOverlay();
    emit narrationChanged(index, narration_, provenance);
}

void DemoController::playComputedSounds(const json& sounds)
{
    // A live walk-through plays the step's computed sounds (a recording mixes them into its sound track instead);
    // through their own player, so a narration does not cut them off. Nothing is played aloud on the frame clock
    // either: its pace is the frames', not the listener's (RES-DEMO-019).
    if (video_ || frameClocked() || !(attended_ || pacing_ == Pacing::FollowNarration))
        return;
    for (const json& sound : sounds) {
        if (sound.value("source", std::string()) != "computed" || !sound.contains("file"))
            continue;
        const QString clip = QDir(runDirectory_).absoluteFilePath(qs(sound.value("file", std::string())));
        const int token = voiceToken_;
        QTimer::singleShot(static_cast<int>(1000.0 * std::max(0.0, sound.value("offset", 0.0))), this, [this, clip, token] {
            if (running_ && token == voiceToken_)
                soundPlayer_->play(clip);
        });
    }
}

QString DemoController::showAnnotations(int index)
{
    // A step's annotations are shown with the step and go when the next step begins (RES-DEMO-018,
    // RES-DEMO-025). What each needs is resolved now: a scientific object's place and bounds in the scene,
    // and a number from the result an earlier step of this run recorded - never typed in.
    const DemoStep& step = sequence_.steps[static_cast<size_t>(index)];
    std::vector<AnnotationOverlay::Item> items;
    std::shared_ptr<const CameraScene> scene;
    const auto objectOf = [&](const std::string& name) -> const CameraSceneObject* {
        if (!scene)
            scene = cameraScene();
        return scene->find(name);
    };
    for (const StepAnnotation& a : step.annotations) {
        AnnotationOverlay::Item item;
        item.annotation = a;
        item.text = qs(a.text);
        if (a.point)
            item.point = *a.point;
        if (!a.object.empty()) {
            const CameraSceneObject* o = objectOf(a.object);
            if (!o)
                return QStringLiteral("the annotation names the object '%1', which the scene does not show").arg(qs(a.object));
            item.point = o->box.center();
            if (a.kind == "box") {
                for (int c = 0; c < 8; ++c)
                    item.corners.push_back(Vec3((c & 1) ? o->box.max.x() : o->box.min.x(), (c & 2) ? o->box.max.y() : o->box.min.y(),
                                                (c & 4) ? o->box.max.z() : o->box.min.z()));
                if (item.text.isEmpty())
                    item.text = qs(o->name.empty() ? o->id : o->name);
            }
        }
        if (a.to.is_string()) {
            const CameraSceneObject* o = objectOf(a.to.get<std::string>());
            if (!o)
                return QStringLiteral("the annotation points at the object '%1', which the scene does not show").arg(qs(a.to.get<std::string>()));
            item.toPoint = o->box.center();
        } else if (a.to.is_array() && a.to.size() == 3) {
            item.toPoint = Vec3(a.to[0].get<double>(), a.to[1].get<double>(), a.to[2].get<double>());
        }
        if (!a.value.is_null()) {
            // The number the run computed, as the step recorded it.
            const std::string source = a.value["step"].get<std::string>(), pointer = a.value["pointer"].get<std::string>();
            const StepRun* from = nullptr;
            for (const StepRun& s : run_.steps)
                if (s.id == source && s.outcome == StepOutcome::Done)
                    from = &s;
            if (!from)
                return QStringLiteral("the annotation shows a number of the step '%1', which has not completed in this run").arg(qs(source));
            const json::json_pointer at(pointer);
            if (!from->result.contains(at) || !from->result[at].is_number())
                return QStringLiteral("the step '%1' recorded no number at %2").arg(qs(source), qs(pointer));
            const QString number = QString::number(from->result[at].get<double>(), 'g', a.digits) + QStringLiteral(" ") + qs(a.unit);
            item.text = a.text.empty() ? number : qs(a.text) + QStringLiteral(" = ") + number;
        } else if (a.kind == "quantity") {
            item.text = qs(a.text) + QStringLiteral(" (") + qs(a.unit) + QStringLiteral(")");
        }
        items.push_back(std::move(item));
    }
    AnnotationOverlay& overlay = window_.annotationOverlay();
    overlay.setItems(std::move(items));
    overlay.setTime(0.0);
    if (overlay.timed() && !frameClocked())
        annotationClock_.start();
    else
        annotationClock_.stop();
    if (!step.annotations.empty() && window_.narrationOverlay().isVisible())
        window_.narrationOverlay().raise();  // the narration stays readable above them
    return {};
}

double DemoController::holdSeconds(int index) const
{
    // The narration's place in its step, its length, the pause it asks for, and a breath.
    const StepNarration& n = sequence_.steps[static_cast<size_t>(index)].narration;
    return n.delay + voices_[static_cast<size_t>(index)].seconds + n.pauseAfter + kNarrationGap;
}

void DemoController::writeCaptions()
{
    // Subtitles of what was said, when it was said (RES-DEMO-017). Only a run whose pace the
    // narration set has timings worth reading.
    if (!video_ && pacing_ != Pacing::FollowNarration)
        return;
    std::vector<Subtitle> cues;
    for (const StepRun& s : run_.steps)
        if (s.narration.contains("text")) {
            const double start = s.narration.value("startSeconds", 0.0);
            cues.push_back({start, start + s.narration.value("seconds", 0.0), s.narration.value("text", std::string())});
        }
    if (cues.empty())
        return;
    // Named narration.srt, never after the video: a player that finds "<id>.srt" (or
    // "<id>.subtitles.srt") beside "<id>.mp4" loads it by itself and draws the narration a second
    // time, large, over the picture that already shows it (REQ-CHAT-20261129-003).
    const QString name = QString::fromLatin1(kSubtitleFile);
    QFile file(QDir(runDirectory_).absoluteFilePath(name));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        run_.captions = {{"status", "not-written"}, {"reason", "the subtitle file could not be written into the run folder"}};
        return;
    }
    file.write(QByteArray::fromStdString(toSrt(cues)));
    run_.captions = {{"status", "written"},
                     {"file", name.toStdString()},
                     {"format", "SubRip (.srt)"},
                     {"cues", cues.size()},
                     {"text", "each step's narration, the same text that is on screen and spoken"},
                     {"timing", "from when each narration began to its end (or the next narration), on the run's clock - the video's clock"},
                     {"name", "narration.srt, not named after the video, so that a player does not show it by itself: the narration is already in the picture"}};
    if (tourActive_ && run_.video.value("status", std::string()) == "written")
        for (const Subtitle& c : cues)
            tourCues_.push_back({c.start + tourSeconds_, c.end + tourSeconds_, c.text});
}

void DemoController::hideNarration()
{
    ++voiceToken_;
    voicePlayer_->stop();
    narration_.clear();
    window_.narrationOverlay().clearNarration();
}

void DemoController::updateOverlay()
{
    NarrationOverlay& overlay = window_.narrationOverlay();
    overlay.setControlsVisible(attended_ && running_);
    overlay.setPaused(paused_);
    overlay.setWaiting(wait_ == Wait::Presenter);
    overlay.setBackEnabled(canGoBack());
    overlay.setHint(wait_ == Wait::Presenter ? tr("Next: Page Down  ·  Back: Page Up") : QString());
}

bool DemoController::canGoBack() const
{
    if (!running_ || wait_ == Wait::Jobs || wait_ == Wait::Python || wait_ == Wait::Video || wait_ == Wait::Condition)
        return false;
    if (wait_ == Wait::None && !paused_)
        return false;  // a step is about to run
    return previousNarrated(index_) >= 0;
}

bool DemoController::seekStep(int index)
{
    if (!running_ || index < 0 || index >= index_ || wait_ == Wait::Jobs || wait_ == Wait::Python || wait_ == Wait::Video || wait_ == Wait::Condition)
        return false;
    if (wait_ == Wait::None && !paused_)
        return false;  // a step is about to run
    return goBackTo(index, "seek");
}

double DemoController::stepElapsedSeconds() const
{
    return running_ && index_ >= 0 ? runSeconds() - stepStartSeconds_ : 0.0;
}

void DemoController::back()
{
    if (!canGoBack())
        return;
    goBackTo(previousNarrated(index_), "back");
}

bool DemoController::goBackTo(int target, const char* action)
{
    const std::string from = index_ >= 0 && index_ < stepCount() ? sequence_.steps[static_cast<size_t>(index_)].id : std::string();
    stopHold();
    voicePlayer_->stop();
    camera_->stop();
    transition_->stop();
    if (wait_ != Wait::None) {
        const bool presenter = wait_ == Wait::Presenter;
        wait_ = Wait::None;
        if (replayWait_)
            replayWait_ = false;
        else if (pending_) {
            Pending p = std::move(*pending_);
            pending_.reset();
            recordStep(true, p.text, std::move(p.result));  // its action is done and stays done
        } else if (presenter)
            recordStep(true, QString(), json{{"presenter", "went back"}});
    }
    replayUntil_ = std::max(replayUntil_, index_);
    run_.navigation.push_back({{"action", action},
                               {"from", from},
                               {"to", sequence_.steps[static_cast<size_t>(target)].id},
                               {"seconds", runSeconds()},
                               {"note", "shown again: view actions run again, calculations are not repeated and nothing is un-computed"}});
    paused_ = false;
    index_ = target - 1;
    publishState();
    scheduleStep();
    return true;
}

void DemoController::replayStep()
{
    const DemoStep& step = sequence_.steps[static_cast<size_t>(index_)];
    stepStart_ = std::chrono::steady_clock::now();
    stepStartSeconds_ = clockAt(stepStart_);
    stepFirstFrame_ = frameClock_.frames();
    caption_ = step.caption.empty() ? QString() : QStringLiteral("[%1] %2").arg(qs(step.provenance), qs(step.caption));
    if (!caption_.isEmpty())
        window_.statusBar()->showMessage(caption_);
    showNarration(index_);
    if (const QString problem = showAnnotations(index_); !problem.isEmpty())
        logWarning("demo", step.id + " (shown again): " + problem.toStdString());
    paceStage_ = 0;
    emit stepStarted(index_);
    // What only changes the view is done again; what calculates or changes the project is not.
    const std::string& a = step.action;
    Status status = Status::success();
    if (a == "workspace")
        status = doWorkspace(step.params);
    else if (a == "select")
        status = doSelect(step.params);
    else if (a == "camera") {
        if (!isCameraShot(step.params))
            status = doCamera(step.params);
        else if (const auto end = shotEnds_.find(index_); end != shotEnds_.end()) {
            // A shot shown again: where it ended, at once (Back repeats no movement).
            if (CameraDirector::apply(end->second, window_.viewport().camera()))
                window_.viewport().update();
            else
                status = Status::failure("the shot's end camera is not a number");
        }
    } else if (a == "visualization")
        status = doVisualization(step.params);
    else if (a == "show")
        status = doShow(step.params);
    else if (a == "help")
        window_.showHelp(qs(str(step.params, "topic")));
    else if (a == "presenter")
        window_.setPresenterMode(step.params.value("on", true));
    else if (a == "playback") {
        // Where the playback ended, at once (Back repeats no movement).
        if (str(step.params, "op") == "close")
            simulationAnimator().close();
        else
            status = simulationAnimator().showEnd(step.params);
    } else if (a == "layers") {
        if (isChoreography(str(step.params, "op")))
            showLayersAgain(step.params);
        else {
            json shown;
            status = window_.visualization().demoAction(step.params, shown, window_);
        }
    } else if (a == "bell" && str(step.params, "op") == "show") {
        json shown;
        bool waits = false;
        status = window_.bellPresentation().demoStep(step.params, runDirectory_, shown, waits);
    } else if (a == "pendulum" && str(step.params, "op") == "show") {
        json shown;
        bool waits = false;
        status = window_.pendulumPresentation().demoStep(step.params, runDirectory_, shown, waits);
    } else if (a == "fabricator" && (str(step.params, "op") == "show" || str(step.params, "op") == "play")) {
        status = window_.fabricatorPresentation().showAgain(step.params);
    }
    if (!status)
        logWarning("demo", step.id + " (shown again): " + status.message());
    emit stepFinished(index_, true, tr("shown again"));
    if (hasNarration(index_)) {
        if (pacing_ == Pacing::FollowNarration) {
            replayWait_ = true;
            wait_ = Wait::Narration;
            startHold(holdSeconds(index_));
            publishState();
            return;
        }
        if (attended_ && (pacing_ == Pacing::WaitForNext || a == "pause")) {
            replayWait_ = true;
            wait_ = Wait::Presenter;
            emit waitingForPresenter(index_, narration_);
            publishState();
            return;
        }
    }
    publishState();
    nextAfterFrame();
}

// --- the video (RES-DEMO-015) -------------------------------------------------

bool DemoController::beginVideo()
{
    run_.video = {{"requested", true}};
    const auto refuse = [this](const std::string& reason) {
        run_.video["status"] = "not-assembled";
        run_.video["reason"] = reason;
        logWarning("demo", "no video: " + reason);
        return false;
    };
    if (run_.status != "completed")
        return refuse("the run did not complete (" + run_.status + "): a video is assembled only from a completed run; the frames and narration clips are in the run folder");
    const VoiceTools tools = voicePlayer_->tools();
    if (tools.encoder.empty())
        return refuse("ffmpeg was not found (on the PATH, or named by RESONANT_FFMPEG): the frames and narration clips are in the run folder");
    VideoRequest request;
    request.fps = frameRate_;
    for (const json& f : frameIndex_)
        request.frames.push_back({f.value("frame", std::string()), f.value("seconds", 0.0)});
    for (const StepRun& s : run_.steps) {
        if (s.narration.contains("file"))
            request.clips.push_back({s.id, s.narration.value("file", std::string()), s.narration.value("startSeconds", 0.0), s.narration.value("seconds", 0.0),
                                     s.narration.value("volume", 1.0), s.narration.value("fadeIn", 0.0), s.narration.value("fadeOut", 0.0)});
        for (const json& sound : s.sounds)
            if (sound.contains("file") && sound.contains("startSeconds"))
                request.clips.push_back({s.id, sound.value("file", std::string()), sound.value("startSeconds", 0.0), sound.value("seconds", 0.0),
                                         sound.value("volume", 1.0), sound.value("fadeIn", 0.0), sound.value("fadeOut", 0.0)});
    }
    const QString name = qs(run_.profileId.empty() ? run_.sequenceId : run_.profileId) + QStringLiteral(".mp4");
    // Written under a temporary name and renamed when complete: a stopped or failed encoding never
    // leaves a file under the video's name (RES-DEMO-020).
    const QString partial = QFileInfo(name).completeBaseName() + QStringLiteral(".partial.mp4");
    request.output = partial.toStdString();
    request.encoder = encoding_;
    request.progress = true;
    request.silentTrack = voice_;  // a voiced tour joins videos: each has a sound track, silent if need be
    auto plan = planVideo(request);
    if (!plan)
        return refuse(plan.message());
    QFile list(QDir(runDirectory_).absoluteFilePath(qs(request.frameList)));
    if (!list.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return refuse("the frame list could not be written into the run folder");
    list.write(QByteArray::fromStdString(plan.value().frameList));
    list.close();
    QStringList arguments;
    for (const std::string& a : plan.value().arguments)
        arguments.append(qs(a));
    videoPlan_ = {{"file", name.toStdString()},
                  {"writtenAs", partial.toStdString() + ", renamed when complete"},
                  {"seconds", plan.value().seconds},
                  {"frames", plan.value().frames},
                  {"fps", request.fps},
                  {"size", json::array({frameSize_.width() - frameSize_.width() % 2, frameSize_.height() - frameSize_.height() % 2})},
                  {"audio", plan.value().audio},
                  {"narrationClips", request.clips.size()},
                  {"encoder", "ffmpeg (H.264 video, AAC audio, MP4), run by the application"},
                  {"encoding", encoding_.bitrateKbps > 0 ? json{{"bitrateKbps", encoding_.bitrateKbps}, {"preset", encoding_.preset}, {"audioKbps", encoding_.audioKbps}}
                                                         : json{{"crf", encoding_.crf}, {"preset", encoding_.preset}, {"audioKbps", encoding_.audioKbps}}},
                  {"arguments", plan.value().arguments},
                  {"timing", "each captured frame at the time recorded in frames/frames.json; each narration clip at the time its step began"},
                  {"narration", "in the picture (the overlay is part of the captured window) and, where a clip exists, in the sound track"}};
    encoder_ = new QProcess(this);
    encoder_->setWorkingDirectory(runDirectory_);
    encoder_->setProcessChannelMode(QProcess::SeparateChannels);  // progress on the output, errors on the error channel
    QProcess* process = encoder_;
    const double seconds = plan.value().seconds;
    connect(process, &QProcess::readyReadStandardOutput, this, [this, process, seconds] {
        readEncoderProgress(process->readAllStandardOutput().toStdString(), progressPending_, progress_);
        status_.encodedFraction = seconds > 0.0 ? std::clamp(progress_.seconds / seconds, 0.0, 1.0) : 0.0;
        status_.outputBytes = progress_.bytes;
        emit recordingProgress();
    });
    connect(process, &QProcess::finished, this, [this, process](int code, QProcess::ExitStatus exit) {
        videoFinished(code, exit != QProcess::NormalExit, QString::fromLocal8Bit(process->readAllStandardError()));
    });
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            videoFinished(-1, true, process->errorString());
    });
    wait_ = Wait::Video;
    status_.recording = false;
    status_.encoding = true;
    status_.outputBytes = 0;
    encodeStart_ = std::chrono::steady_clock::now();
    emit recordingProgress();
    logInfo("demo", "assembling the video " + name.toStdString() + " (" + std::to_string(plan.value().frames) + " frames)");
    publishState();
    encoder_->start(qs(tools.encoder), arguments);
    return true;
}

void DemoController::videoFinished(int exitCode, bool crashed, const QString& errors)
{
    if (!encoder_)
        return;
    encoder_->deleteLater();
    encoder_ = nullptr;
    wait_ = Wait::None;
    const QString file = QDir(runDirectory_).absoluteFilePath(qs(videoPlan_.value("file", std::string())));
    const QString partial = QDir(runDirectory_).absoluteFilePath(QFileInfo(file).completeBaseName() + QStringLiteral(".partial.mp4"));
    status_.encoding = false;
    if (!run_.recording.empty())
        run_.recording["diagnostics"]["encodeSeconds"] = std::chrono::duration<double>(std::chrono::steady_clock::now() - encodeStart_).count();
    if (stopRequested_) {
        QFile::remove(partial);  // never a half-written video: the stopped encoding's file goes, the video's name was never used
        run_.video["status"] = "cancelled";
        run_.video["reason"] = "stopped by the user while the video was being assembled; the frames and narration clips are in the run folder";
    } else if (exitCode == 0 && !crashed && QFileInfo(partial).size() > 0 && !((!QFile::exists(file) || QFile::remove(file)) && QFile::rename(partial, file))) {
        QFile::remove(partial);
        run_.video["status"] = "failed";
        run_.video["reason"] = "the encoded video could not be given its name (" + QFileInfo(file).fileName().toStdString() +
                               "): the frames and narration clips are in the run folder";
        noteRecordingError(qs(run_.video["reason"].get<std::string>()));
    } else if (exitCode == 0 && !crashed && QFile::exists(file) && !QFile::exists(partial)) {
        run_.video = videoPlan_;
        run_.video["requested"] = true;
        run_.video["status"] = "written";
        run_.video["bytes"] = QFileInfo(file).size();
        run_.video["sha256"] = sha256OfFile(file.toStdString());
        videoPath_ = file;
        status_.encodedFraction = 1.0;
        status_.outputBytes = QFileInfo(file).size();
        validateVideo(file);
    } else {
        QFile::remove(partial);
        run_.video["status"] = "failed";
        run_.video["reason"] = "ffmpeg failed" + (errors.trimmed().isEmpty() ? std::string() : ": " + errors.trimmed().right(400).toStdString()) +
                               "; the frames and narration clips are in the run folder";
        logError("demo", run_.video["reason"].get<std::string>());
    }
    concludeRun();
}

// --- tours (RES-DEMO-016) -----------------------------------------------------

bool DemoController::startTour(const QString& id, bool attended)
{
    if (running_ || tourActive_)
        return false;
    const DemoTour* tour = library_.findTour(id.toStdString());
    if (!tour) {
        logError("demo", "no demonstration tour '" + id.toStdString() + "'");
        return false;
    }
    auto stops = resolveTour(*tour, library_);
    if (!stops) {
        logError("demo", stops.message());
        return false;
    }
    tour_ = *tour;
    tourStops_ = stops.take();
    tourAt_ = -1;
    tourAttended_ = attended;
    tourActive_ = true;
    tourVideos_.clear();
    tourCues_.clear();
    tourSeconds_ = 0.0;
    tourVideosHaveAudio_ = true;
    tourFrameSize_ = QSize();
    tourManifestPath_.clear();
    const std::string started = utcNowIso8601();
    const QString stamp = QString::fromStdString(started).remove(QLatin1Char(':')).remove(QLatin1Char('-'));
    tourSavedOutput_ = outputDirectory_;
    tourDirectory_ = QDir(outputDirectory_).absoluteFilePath(QStringLiteral("tour-") + id + QLatin1Char('-') + stamp);
    QDir().mkpath(tourDirectory_);
    outputDirectory_ = tourDirectory_;
    tourRecord_ = {{"format", kTourRunFormat},   {"version", kFormatVersion}, {"tour", tour_.id}, {"name", tour_.name},
                   {"applicationVersion", kApplicationVersion}, {"startedUtc", started}, {"status", "running"}, {"stops", json::array()}};
    logInfo("demo", "tour " + tour_.id + " started" + (attended ? " (presenter)" : " (unattended)"));
    advanceTour();
    return true;
}

void DemoController::advanceTour()
{
    const int count = static_cast<int>(tourStops_.size());
    while (++tourAt_ < count) {
        const TourStop& stop = tourStops_[static_cast<size_t>(tourAt_)];
        if (!stop.plays) {
            // An optional stop that cannot be run is passed, and the manifest says why.
            tourRecord_["stops"].push_back({{"demo", stop.entry.demo}, {"status", "skipped"}, {"message", stop.reason}});
            logInfo("demo", "tour " + tour_.id + ": skipped - " + stop.reason);
            continue;
        }
        const LoadedDemo* demo = library_.find(stop.entry.demo);
        tourInfo_ = {{"id", tour_.id}, {"stop", tourAt_ + 1}, {"stops", count}};
        // A stop is checked before it runs, like a demonstration started on its own (RES-DEMO-028).
        const DemoSequence introduced = demo ? withTourIntroduction(*demo, stop.entry) : DemoSequence{};
        std::string why = "the demonstration could not start";
        if (demo) {
            validation_ = validate(introduced, &demo->profile);
            validated_ = validation_.ok();
            if (!validated_)
                why = "not ready to run: " + validation_.summary();
        }
        if (demo)
            nextDemoRoot_ = demo->origin == "imported" ? QString::fromStdString(demo->root.string()) : QString();
        if (!demo || !validated_ || !start(introduced, &demo->profile, tourAttended_)) {
            validated_ = false;
            tourInfo_ = json::object();
            logError("demo", "tour " + tour_.id + ": '" + stop.entry.demo + "' " + why);
            tourRecord_["stops"].push_back({{"demo", stop.entry.demo}, {"status", "failed"}, {"message", why}});
            finishTour(QStringLiteral("failed"), QStringLiteral("'%1' could not start").arg(qs(stop.entry.demo)));
        }
        return;
    }
    finishTour(QStringLiteral("completed"), QString());
}

void DemoController::finishTour(const QString& status, const QString& message)
{
    tourRecord_["status"] = status.toStdString();
    tourRecord_["message"] = message.toStdString();
    if (video_) {
        const VoiceTools tools = voicePlayer_->tools();
        std::string reason;
        if (status != QLatin1String("completed"))
            reason = "the tour did not complete: each stop's own video is in its folder";
        else if (tourVideos_.isEmpty())
            reason = "no stop has a video";
        else if (tools.encoder.empty())
            reason = "ffmpeg was not found (on the PATH, or named by RESONANT_FFMPEG)";
        if (reason.empty()) {
            std::vector<std::string> files;
            for (const QString& v : tourVideos_)
                files.push_back(v.toStdString());
            QFile list(QDir(tourDirectory_).absoluteFilePath(QStringLiteral("tour-videos.txt")));
            const std::string output = tour_.id + ".mp4";
            if (list.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                list.write(QByteArray::fromStdString(joinList(files)));
                list.close();
                QStringList arguments;
                for (const std::string& a : joinArguments("tour-videos.txt", output, tourVideosHaveAudio_))
                    arguments.append(qs(a));
                tourJoin_ = new QProcess(this);
                tourJoin_->setWorkingDirectory(tourDirectory_);
                tourJoin_->setProcessChannelMode(QProcess::MergedChannels);
                QProcess* process = tourJoin_;
                const auto done = [this, process, status, message, output, files](bool ok, const QString& errors) {
                    if (tourJoin_ != process)
                        return;
                    tourJoin_->deleteLater();
                    tourJoin_ = nullptr;
                    const QString file = QDir(tourDirectory_).absoluteFilePath(qs(output));
                    if (ok && QFileInfo(file).size() > 0 && !tourCues_.empty()) {
                        // The tour's subtitles: each stop's cues, moved by the length of the stops before it.
                        const std::string name = kSubtitleFile;  // never named after the video (REQ-CHAT-20261129-003)
                        QFile srt(QDir(tourDirectory_).absoluteFilePath(qs(name)));
                        if (srt.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                            srt.write(QByteArray::fromStdString(toSrt(tourCues_)));
                            tourRecord_["captions"] = {{"status", "written"}, {"file", name}, {"format", "SubRip (.srt)"}, {"cues", tourCues_.size()}};
                        }
                    }
                    if (ok && QFileInfo(file).size() > 0)
                        tourRecord_["video"] = {{"requested", true}, {"status", "written"}, {"file", output}, {"bytes", QFileInfo(file).size()},
                                                {"sha256", sha256OfFile(file.toStdString())}, {"joined", files}, {"audio", tourVideosHaveAudio_},
                                                {"encoder", "ffmpeg, run by the application: the stops' videos one after the other"}};
                    else {
                        QFile::remove(file);
                        tourRecord_["video"] = {{"requested", true}, {"status", "failed"},
                                                {"reason", "ffmpeg could not join the stops' videos: " + errors.trimmed().right(400).toStdString()}};
                    }
                    concludeTour(status, message);
                };
                connect(process, &QProcess::finished, this, [done, process](int code, QProcess::ExitStatus exit) {
                    done(code == 0 && exit == QProcess::NormalExit, QString::fromLocal8Bit(process->readAll()));
                });
                connect(process, &QProcess::errorOccurred, this, [done, process](QProcess::ProcessError error) {
                    if (error == QProcess::FailedToStart)
                        done(false, process->errorString());
                });
                publishState();
                tourJoin_->start(qs(tools.encoder), arguments);
                return;
            }
            reason = "the list of videos could not be written";
        }
        tourRecord_["video"] = {{"requested", true}, {"status", "not-assembled"}, {"reason", reason}};
        logWarning("demo", "no tour video: " + reason);
    }
    concludeTour(status, message);
}

void DemoController::concludeTour(const QString& status, const QString& message)
{
    tourActive_ = false;
    outputDirectory_ = tourSavedOutput_;
    tourRecord_["finishedUtc"] = utcNowIso8601();
    tourRecord_["applicationOutput"] = "each stop is an ordinary demonstration run with its own manifest in its folder; the tour's video is the "
                                       "stops' videos joined, nothing added";
    tourManifestPath_ = QDir(tourDirectory_).absoluteFilePath(QStringLiteral("tour-manifest.json"));
    QFile f(tourManifestPath_);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(QByteArray::fromStdString(tourRecord_.dump(2)));
    logInfo("demo", "tour " + tour_.id + " finished: " + status.toStdString() + (message.isEmpty() ? "" : " - " + message.toStdString()));
    emit tourFinished(status, message);
    publishState();
}

// --- the wave experiment's animation (a separate block: see WaveAnimationController) ---

bool DemoController::beginAnimate(const json& p, const DemoStep& step, QString& error)
{
    WaveAnimationController& animation = window_.waveAnimation();
    // While frames are captured, the presentation follows the frames, not the wall clock.
    animation.setFrameLocked(frameRate_ > 0.0);
    json result = json::object();
    bool waits = false;
    if (Status s = animation.demoStep(p, runDirectory_, result, waits); !s) {
        error = qs(s.message());
        return false;
    }
    if (result.value("exported", false)) {
        RunExport e;
        e.step = step.id;
        e.file = result.value("file", std::string());
        e.method = result.value("method", std::string());
        e.sha256 = result.value("sha256", std::string());
        e.bytes = result.value("bytes", std::uint64_t{0});
        run_.exports.push_back(e);
    }
    if (!waits) {
        finishStep(true, QString(), result);
        return true;
    }
    wait_ = Wait::Animation;
    timeout_.start(static_cast<int>(step.timeoutSeconds * 1000.0));
    const std::string op = str(p, "op");
    const auto finish = [this, result, op](bool ok, const QString& message) {
        // From the event loop, so the last frame is on screen before the next step starts.
        QTimer::singleShot(0, this, [this, ok, message, result, op] {
            if (!running_ || wait_ != Wait::Animation)
                return;
            wait_ = Wait::None;
            json r = result;
            r["status"] = window_.waveAnimation().statusText().toStdString();
            if (op == "prepare" || op == "await")
                r["configurations"] = window_.waveAnimation().origins();  // computed in this run, or loaded from the cache
            finishStep(ok, message, r);
        });
    };
    if (op == "prepare")
        connections_.append(connect(&animation, &WaveAnimationController::preparationFinished, this, [this, finish](bool ok) {
            finish(ok, ok ? QString() : window_.waveAnimation().statusText());
        }));
    else if (op == "await")
        connections_.append(connect(&animation, &WaveAnimationController::awaitFinished, this, [this, finish](bool ok) {
            finish(ok, ok ? QString() : QStringLiteral("the calculation ended without the results this step waits for: ") + window_.waveAnimation().statusText());
        }));
    else
        connections_.append(connect(&animation, &WaveAnimationController::segmentFinished, this, [finish] { finish(true, QString()); }));
    return true;
}

// --- the Electric Bell's presentation (a separate block: see BellPresentationController) ---

bool DemoController::beginBell(const json& p, const DemoStep& step, QString& error)
{
    BellPresentationController& bell = window_.bellPresentation();
    json result = json::object();
    bool waits = false;
    if (Status s = bell.demoStep(p, runDirectory_, result, waits); !s) {
        error = qs(s.message());
        return false;
    }
    if (result.value("exported", false)) {
        RunExport e;
        e.step = step.id;
        e.file = result.value("file", std::string());
        e.method = result.value("method", std::string());
        e.sha256 = result.value("sha256", std::string());
        e.bytes = result.value("bytes", std::uint64_t{0});
        run_.exports.push_back(e);
    }
    if (!waits) {
        finishStep(true, QString(), result);
        return true;
    }
    wait_ = Wait::Animation;
    timeout_.start(static_cast<int>(step.timeoutSeconds * 1000.0));
    const auto finish = [this, result](bool ok, const QString& message) {
        // From the event loop, so the last frame is on screen before the next step starts.
        QTimer::singleShot(0, this, [this, ok, message, result] {
            if (!running_ || wait_ != Wait::Animation)
                return;
            wait_ = Wait::None;
            json r = result;
            r["status"] = window_.bellPresentation().statusText().toStdString();
            finishStep(ok, message, r);
        });
    };
    if (str(p, "op") == "await")
        connections_.append(connect(&bell, &BellPresentationController::preparationFinished, this, [this, finish](bool ok) {
            finish(ok, ok ? QString() : window_.bellPresentation().statusText());
        }));
    else
        connections_.append(connect(&bell, &BellPresentationController::segmentFinished, this, [finish] { finish(true, QString()); }));
    return true;
}

// --- the Matter Fabricator's presentation (Demo W, REQ-CHAT-20261130-019: see FabricatorPresentationController) ---

bool DemoController::beginFabricator(const json& p, const DemoStep& step, QString& error)
{
    FabricatorPresentationController& fabricator = window_.fabricatorPresentation();
    json result = json::object();
    bool waits = false;
    if (Status s = fabricator.demoStep(p, result, waits); !s) {
        error = qs(s.message());
        return false;
    }
    if (!waits) {
        finishStep(true, QString(), result);
        return true;
    }
    wait_ = Wait::Animation;
    timeout_.start(static_cast<int>(step.timeoutSeconds * 1000.0));
    connections_.append(connect(&fabricator, &FabricatorPresentationController::finished, this, [this](bool ok, const QString& message) {
        // From the event loop, so the last frame is on screen before the next step starts.
        QTimer::singleShot(0, this, [this, ok, message] {
            if (!running_ || wait_ != Wait::Animation)
                return;
            wait_ = Wait::None;
            finishStep(ok, message, window_.fabricatorPresentation().lastResult());
        });
    }));
    return true;
}

// --- the Resonant Pendulum's presentation (Demonstration N, REQ-CHAT-20261128-053: see PendulumPresentationController) ---

bool DemoController::beginPendulum(const json& p, const DemoStep& step, QString& error)
{
    PendulumPresentationController& pendulum = window_.pendulumPresentation();
    json result = json::object();
    bool waits = false;
    if (Status s = pendulum.demoStep(p, runDirectory_, result, waits); !s) {
        error = qs(s.message());
        return false;
    }
    if (result.value("exported", false)) {
        RunExport e;
        e.step = step.id;
        e.file = result.value("file", std::string());
        e.method = result.value("method", std::string());
        e.sha256 = result.value("sha256", std::string());
        e.bytes = result.value("bytes", std::uint64_t{0});
        run_.exports.push_back(e);
    }
    if (!waits) {
        finishStep(true, QString(), result);
        return true;
    }
    wait_ = Wait::Animation;
    timeout_.start(static_cast<int>(step.timeoutSeconds * 1000.0));
    const bool preparing = str(p, "op") == "prepare";
    const auto finish = [this, result, preparing](bool ok, const QString& message) {
        // From the event loop, so the last frame is on screen before the next step starts.
        QTimer::singleShot(0, this, [this, ok, message, result, preparing] {
            if (!running_ || wait_ != Wait::Animation)
                return;
            wait_ = Wait::None;
            json r = result;
            PendulumPresentationController& shown = window_.pendulumPresentation();
            r["status"] = shown.statusText().toStdString();
            if (preparing && ok) {
                // The numbers the run computed, for the profile's verification criteria and the manifest.
                json quantities = json::object();
                for (const std::string& key : resonant::coupling::pendulumQuantityKeys())
                    if (auto v = shown.quantity(key))
                        quantities[key] = *v;
                r["quantities"] = quantities;
                r["provenance"] = "computed in this run (a lumped model of the apparatus; nothing measured)";
            }
            finishStep(ok, message, r);
        });
    };
    if (preparing)
        connections_.append(connect(&pendulum, &PendulumPresentationController::preparationFinished, this, [this, finish](bool ok) {
            finish(ok, ok ? QString() : window_.pendulumPresentation().statusText());
        }));
    else
        connections_.append(connect(&pendulum, &PendulumPresentationController::segmentFinished, this, [finish] { finish(true, QString()); }));
    return true;
}

// --- Demonstration authoring and validation (RES-DEMO-028, REQ-CHAT-20261128-044) -------------------

ValidationEnvironment DemoController::validationEnvironment(const QString& demoRoot) const
{
    ValidationEnvironment env;
    env.resources = (demoRoot.isEmpty() ? root_ : demoRoot).toStdString();
    const PythonLaunch python = pythonLaunch(ResourcePaths::locate());
    for (const std::string& engine : physicsEngines())
        if (engine != "python" || python.usable())
            env.engines.push_back(engine);
    if (!python.usable())
        env.pythonProblem = python.error.isEmpty() ? std::string("no Python interpreter was found") : python.error.toStdString();
    for (const automation::Workflow& w : automation::WorkflowLibrary::instance().workflows())
        env.workflows.push_back(w.id);
    const auto objectsOf = [](const Project& project) {
        std::vector<std::string> out;
        project.scene.forEach([&out](const SceneObject& o) {
            out.push_back(o.state.name);
            out.push_back(o.id().str());
        });
        return out;
    };
    const QString root = demoRoot.isEmpty() ? root_ : demoRoot;
    env.projectObjects = [root, objectsOf](const std::string& path, std::string& why) -> std::optional<std::vector<std::string>> {
        auto loaded = loadProjectFile((QDir(root).absoluteFilePath(qs(path))).toStdString());
        if (!loaded) {
            why = loaded.message();
            return std::nullopt;
        }
        return objectsOf(*loaded.value().project);
    };
    env.openObjects = objectsOf(window_.controller().project());
    env.openProjectKnown = true;
    env.bookmarks = cameraBookmarks();
    env.components = &components_;
    env.frames = frameRate_ > 0.0;
    env.video = video_;
    env.voice = voice_;
    env.package = package_;
    env.frameRate = frameRate_;
    env.recordingProfile = recordingProfile_ ? recordingProfile_->id : std::string();
    const VoiceTools tools = voiceTools();
    env.encoderAvailable = !tools.encoder.empty();
    env.synthesizerAvailable = !tools.synthesizer.empty() || !tools.voiceCommand.empty();
    env.output = outputDirectory_.toStdString();
    // The free space of the nearest folder that exists (the run's folder is created inside it).
    QString existing = outputDirectory_;
    while (!existing.isEmpty() && !QFileInfo::exists(existing) && QFileInfo(existing).absolutePath() != existing)
        existing = QFileInfo(existing).absolutePath();
    if (!existing.isEmpty() && QFileInfo::exists(existing))
        env.freeBytes = static_cast<double>(QStorageInfo(existing).bytesAvailable());
    return env;
}

ValidationReport DemoController::validate(const DemoSequence& sequence, const DemoProfile* profile) const
{
    // An imported demonstration is checked against its own folder, where its files are (RES-DEMO-030).
    QString demoRoot;
    if (profile)
        if (const LoadedDemo* d = library_.find(profile->id); d && d->origin == "imported")
            demoRoot = QString::fromStdString(d->root.string());
    ValidationEnvironment env = validationEnvironment(demoRoot);
    if (profile)
        env.components = &componentsOf(profile->id);  // an imported demonstration's own components with the others
    return validateDemonstration(sequence, profile, env);
}

CameraState DemoController::viewportCamera() const
{
    return CameraDirector::stateOf(window_.viewport().camera());
}

void DemoController::showCamera(const CameraState& camera)
{
    if (camera_->active())
        camera_->stop();
    CameraDirector::apply(camera, window_.viewport().camera());
    window_.viewport().update();
}

json DemoController::workspaceLayers() const
{
    json layers = json::array();
    for (const resonant::visualization::Layer& l : window_.visualization().stack().layers())
        layers.push_back(resonant::visualization::toJson(l));
    return layers;
}

// --- Reusable components (RES-DEMO-029, REQ-CHAT-20261128-045) ------------------------------------

void DemoController::loadComponentLibrary()
{
    components_ = ComponentLibrary{};
    if (!root_.isEmpty())
        loadComponents(components_, std::filesystem::path(root_.toStdString()) / "demos" / "components", "bundled");
    if (!userComponentFolder_.isEmpty())
        loadComponents(components_, std::filesystem::path(userComponentFolder_.toStdString()), "user");
    for (const std::string& e : components_.errors)
        logWarning("demo", "component " + e);
    // An imported demonstration's own components (<package>/demos/components) are loaded with it, after these,
    // and its uses resolve to them: for that demonstration only (REQ-CHAT-20261204-005).
    packageComponents_.clear();
    for (const LoadedDemo& d : library_.demos)
        if (d.origin == "imported") {
            ComponentLibrary own = componentLibraryFor(d, components_);
            for (size_t i = components_.errors.size(); i < own.errors.size(); ++i)
                logWarning("demo", "component " + own.errors[i]);
            packageComponents_.insert_or_assign(d.profile.id, std::move(own));
        }
    // Their recording profiles are offered after the built-in ones (a package's own are not: see REUSABLE_COMPONENTS.md).
    std::vector<RecordingProfile> profiles;
    for (const DemoComponent& c : components_.components)
        if (c.kind == "recording-profile")
            if (auto r = recordingProfileOf(c))
                profiles.push_back(r.take());
    addRecordingProfiles(profiles);
}

const ComponentLibrary& DemoController::componentsOf(const std::string& demoId) const
{
    const auto it = packageComponents_.find(demoId);
    return it == packageComponents_.end() ? components_ : it->second;
}

void DemoController::setUserComponentFolder(const QString& folder)
{
    userComponentFolder_ = folder;
    loadComponentLibrary();
    emit libraryReloaded();
}

bool DemoController::saveComponent(const DemoComponent& component, QString* error)
{
    const auto fail = [&](const QString& why) {
        if (error)
            *error = why;
        return false;
    };
    if (Status s = component.validate(); !s)
        return fail(qs(s.message()));
    if (userComponentFolder_.isEmpty() || !QDir().mkpath(userComponentFolder_))
        return fail(tr("the folder of your components cannot be made"));
    QFile file(QDir(userComponentFolder_).filePath(qs(component.id) + QStringLiteral(".json")));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write(QByteArray::fromStdString(toJson(component).dump(1) + "\n")) < 0)
        return fail(tr("the component could not be written"));
    file.close();
    loadComponentLibrary();
    emit libraryReloaded();
    return true;
}
