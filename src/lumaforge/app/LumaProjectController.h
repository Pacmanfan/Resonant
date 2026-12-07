// The GUI's one route to LumaForge's operations (REQ-CHAT-20261206-013, RES-LUMA-018): every
// change the windows make goes through LumaForgeService::call, the same JSON operation the
// automation interface will call, and is announced to the windows by `changed`.
#pragma once

#include "LumaDesign.h"
#include "LumaForgeService.h"
#include "LumaStudies.h"
#include "SimulationRecord.h"
#include "TargetPipeline.h"

#include "foundation/Id.h"
#include "simulation/Job.h"

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QStringList>

#include <memory>

namespace resonant::optics {
class OpticsTraceJob;
}

namespace lumaforge {

class LumaProjectController : public QObject {
    Q_OBJECT
public:
    explicit LumaProjectController(QObject* parent = nullptr);
    ~LumaProjectController() override;

    LumaForgeService& service() { return service_; }
    const LumaForgeService& service() const { return service_; }
    bool hasProject() const { return service_.hasProject(); }
    const LumaProject& project() const { return service_.project(); }
    QString path() const { return QString::fromStdString(service_.path().string()); }
    bool modified() const { return service_.modified(); }
    // "Name" or "Name *" when changed since the last save.
    QString displayName() const;

    // Calls an operation; on failure emits `failed` with the message and returns a null result.
    nlohmann::json call(const std::string& operation, const nlohmann::json& arguments = nlohmann::json::object());
    // The same call with the service's whole reply ({"ok", "result" | "error"}): the automation
    // transport serving this window (lumaforge --automation) keeps the error's code.
    nlohmann::json reply(const std::string& operation, const nlohmann::json& arguments = nlohmann::json::object());
    QString lastError() const { return lastError_; }

    // kind: freeform (a refractive or reflective optic) or diffractive (REQ-CHAT-20261206-023).
    bool newProject(const QString& name = {}, const QString& kind = {});
    // The open project's kind ("freeform" when none is open).
    QString projectKind() const;
    // A diffractive surface or a computer-generated hologram: both are designed in the diffractive
    // workspace (REQ-CHAT-20261206-025).
    bool diffractiveKind() const;
    bool hybridKind() const;  // a Hybrid Optical Assembly (REQ-CHAT-20261206-026)
    bool openProject(const QString& path);
    bool openExample(const QString& id);
    // Saves as a .lumaforge package (or a folder when `folder`); an empty path saves where it was saved.
    bool save(const QString& path = {}, bool folder = false);
    bool duplicate();
    void close();

    // A forward simulation of the open project as a background job on the shared engine; its
    // result is recorded in the project when it completes (RES-LUMA-011). `quality` "" uses the
    // project's.
    bool startSimulation(const QString& quality = {});
    void cancelSimulation();
    bool simulationRunning() const { return running_; }
    double simulationProgressValue() const { return progress_; }
    // Processes events until the running simulation has finished (tests, automation).
    bool waitForSimulation(int milliseconds);

    // Physical geometry (RES-LUMA-015) derived from the open project in a background job, kept
    // here (not in the project: it is a pure function of the design and the fabrication settings)
    // until it is exported. `overrides` as for the fabrication.generate operation.
    bool startGeometry(const nlohmann::json& overrides = nlohmann::json::object());
    bool geometryRunning() const { return geometryRunning_; }
    bool waitForGeometry(int milliseconds);
    // The last generated geometry of the open project, or null.
    const GeneratedGeometry* geometry() const { return geometry_.get(); }
    // Whether it was generated from the project as it is now.
    bool geometryCurrent() const;
    // Writes the generated geometry into `directory` and records the export in the project;
    // returns the export entry or null (and emits `failed`).
    nlohmann::json exportGeometry(const QString& directory, const QStringList& formats, const QString& baseName = {});

    // The inverse design (RES-LUMA-012) as a background job on the shared engine: solved,
    // checked by an independent forward simulation and analysed (LumaDesign), then recorded in
    // the project if its configuration is still the one the design was calculated from.
    // `refine` adds two rounds of forward-validated correction. Refused while the feasibility
    // check (DesignFeasibility) finds a blocker.
    bool startDesign(bool refine = false);
    void cancelDesign();
    bool designRunning() const { return designRunning_; }
    double designProgressValue() const { return designProgress_; }
    QString designStage() const { return designStage_; }
    double designElapsedSeconds() const;
    // An estimate from the progress so far, once it is meaningful (otherwise negative).
    double designRemainingSeconds() const;
    bool waitForDesign(int milliseconds);
    // The running design's latest round (its preliminary surface and traced projection), or null.
    const DesignRoundPreview* designPreview() const { return designPreview_.get(); }

    // The open project's processed target (RES-LUMA-009) for the preview and the assessment,
    // computed by the model (TargetPipeline) when the target, its file or the projection's size
    // changed since the last call. Null when there is no target; `targetProblem` says why.
    // Studies of the designed optic (LumaStudies), one at a time in the background on a copy of
    // the project: kind sweep {parameter, values | materials, quality}, robustness {quality} or
    // colour {quality}. The newest result of each kind stays until the project is replaced.
    bool startStudy(const QString& kind, const nlohmann::json& arguments = nlohmann::json::object());
    void cancelStudy();
    bool studyRunning() const { return studyRunning_; }
    bool waitForStudy(int milliseconds);
    const SweepResult* sweepResult() const { return sweep_.get(); }
    const RobustnessResult* robustnessResult() const { return robustness_.get(); }
    const ColourStudy* colourResult() const { return colour_.get(); }
    // Keeps the newest study of `kind` in the project's history; its entry, or null.
    nlohmann::json recordStudy(const QString& kind);

    // Applies a laboratory operation's result (LaboratoryOperations.h) calculated in the background
    // on a copy of the project, if the project has not changed since `basedOn` (its changeCount
    // when the work started); null and `failed` otherwise (REQ-CHAT-20261206-028).
    nlohmann::json recordLaboratory(const LaboratoryUpdate& update, std::uint64_t basedOn);
    std::uint64_t changeCount() const { return service_.changeCount(); }
    const ProcessedTarget* processedTarget();
    QString targetProblem() const { return targetProblem_; }

signals:
    void changed();                 // any change of the open project or its state
    void projectReplaced();         // a different project was opened, created or closed
    void failed(const QString& message);
    void simulationStarted();
    void simulationProgress(double fraction);
    void simulationFinished(bool ok, const QString& message);
    void geometryStarted();
    void geometryFinished(bool ok, const QString& message);
    void designStarted();
    void designProgress(double fraction, const QString& stage);
    void designFinished(bool ok, const QString& message);
    void designRoundReady();
    void studyStarted(const QString& kind);
    void studyProgress(double fraction, const QString& stage);
    void studyFinished(const QString& kind, bool ok, const QString& message);

private:
    void onJob(const resonant::JobInfo& info);

    LumaForgeService service_;
    QString lastError_;
    std::unique_ptr<resonant::JobManager> jobs_;
    int listener_ = 0;
    std::shared_ptr<resonant::optics::OpticsTraceJob> job_;
    std::unique_ptr<PreparedSimulation> prepared_;
    resonant::Id jobId_;
    std::string simulationProject_;
    bool running_ = false;
    double progress_ = 0.0;

    std::shared_ptr<class GeometryJob> geometryJob_;
    resonant::Id geometryJobId_;
    std::string geometryProject_;
    bool geometryRunning_ = false;
    std::unique_ptr<GeneratedGeometry> geometry_;
    std::shared_ptr<class DesignJob> designJob_;
    resonant::Id designJobId_;
    std::string designProject_;
    bool designRunning_ = false;
    double designProgress_ = 0.0;
    QString designStage_;
    QElapsedTimer designTimer_;
    std::unique_ptr<DesignRoundPreview> designPreview_;
    std::shared_ptr<class StudyJob> studyJob_;
    resonant::Id studyJobId_;
    std::string studyProject_;
    QString studyKind_;
    bool studyRunning_ = false;
    std::unique_ptr<SweepResult> sweep_;
    std::unique_ptr<RobustnessResult> robustness_;
    std::unique_ptr<ColourStudy> colour_;
    std::string targetKey_;
    std::unique_ptr<ProcessedTarget> target_;
    QString targetProblem_;
};

}  // namespace lumaforge
