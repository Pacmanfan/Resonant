// LumaForge's Demo Studio window (REQ-CHAT-20261206-022, RES-LUMA-034, ADR-000338 decision 9):
// the nine demonstrations of computational optical design, opened from the home screen and
// Help > Demo Studio. Left: the gallery (a demonstration of a later phase is listed with its
// phase and can be read, not run). Right, from the top: what it shows and how it works, the
// parameters (the advanced ones folded away), Run, the computed views with their method and
// scale, the acceptance criteria with the measured values, the measurements, and the model,
// limitations, feasibility and manufacturing status.
//
// A run is computed in the background (resonant::JobManager) by the model's runDemo(), the same
// calculation as `lumaforge --run-demo` and the automation operation `demos.run`.
#pragma once

#include "DemoStudio.h"

#include <QString>
#include <QVariant>
#include <QWidget>

#include <map>
#include <memory>

namespace Ui {
class DemoStudioWindow;
}

namespace resonant {
class JobManager;
struct JobInfo;
namespace compute {
class ThreadPool;
}
}  // namespace resonant

namespace lumaforge {

class CollapsibleSection;
class DemoViewWidget;

class DemoStudioWindow : public QWidget {
    Q_OBJECT
public:
    explicit DemoStudioWindow(const QString& demosDirectory, QWidget* parent = nullptr);
    ~DemoStudioWindow() override;

    Ui::DemoStudioWindow& ui() { return *ui_; }
    const std::vector<DemoInfo>& demos() const { return demos_; }
    QString loadError() const { return loadError_; }

    bool selectDemo(const QString& id);  // an id or a letter
    QString currentDemo() const;
    // The parameters as the window holds them, and one of them changed (false: no such
    // parameter, or a value its editor cannot take).
    nlohmann::json parameterValues() const;
    bool setParameter(const QString& name, const QVariant& value);
    void restoreDefaults();

    // Starts the current demonstration (false, with lastError(), when it cannot run).
    bool runCurrent();
    bool isRunning() const { return running_; }
    bool waitForRun(int milliseconds);
    const DemoRun* lastRun() const { return run_.get(); }
    QString lastError() const { return lastError_; }
    // Writes the shown run into `directory` (manifest.json, views.json, the pictures).
    bool exportRun(const QString& directory);
    std::vector<DemoViewWidget*> viewWidgets() const { return viewWidgets_; }

signals:
    void runFinished(bool passed);

private:
    void showDemo(int row);
    void buildParameters(const DemoInfo& demo);
    void showRun();
    void clearResults(const QString& message);
    void onJob(const resonant::JobInfo& info);
    void chooseExport();
    const DemoInfo* current() const;

    std::unique_ptr<Ui::DemoStudioWindow> ui_;
    std::vector<DemoInfo> demos_;
    QString loadError_;
    std::map<std::string, QWidget*> editors_;
    CollapsibleSection* explanation_ = nullptr;
    CollapsibleSection* advanced_ = nullptr;
    CollapsibleSection* details_ = nullptr;
    std::unique_ptr<resonant::compute::ThreadPool> pool_;
    std::unique_ptr<resonant::JobManager> jobs_;
    int listener_ = -1;
    std::shared_ptr<class DemoJob> job_;
    bool running_ = false;
    std::unique_ptr<DemoRun> run_;
    QString lastError_;
    std::vector<DemoViewWidget*> viewWidgets_;
};

}  // namespace lumaforge
