// The GUI's one route to LumaForge's operations (REQ-CHAT-20261206-013, RES-LUMA-018): every
// change the windows make goes through LumaForgeService::call, the same JSON operation the
// automation interface will call, and is announced to the windows by `changed`.
#pragma once

#include "LumaForgeService.h"
#include "SimulationRecord.h"

#include "foundation/Id.h"
#include "simulation/Job.h"

#include <QObject>
#include <QString>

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
    QString lastError() const { return lastError_; }

    bool newProject(const QString& name = {});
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

signals:
    void changed();                 // any change of the open project or its state
    void projectReplaced();         // a different project was opened, created or closed
    void failed(const QString& message);
    void simulationStarted();
    void simulationProgress(double fraction);
    void simulationFinished(bool ok, const QString& message);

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
};

}  // namespace lumaforge
