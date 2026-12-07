// Fabrication Engineering (REQ-CHAT-20261206-027, RES-LUMA-031, RES-OFAB-001..009): the window of
// what a machine can make of the open design, opened from Design > Fabrication Engineering and the
// diffractive designer's step 6. Above, the process, device, material and replication chain (the
// project's choice, fabrication.select) and how the process resolves on the device (its own limits,
// its calibration). Tabs:
//   Device       the device's parameters with their basis and source, editable and saved as its
//                next version (in the project or the user's library); the process's effective
//                limits on it;
//   Feasibility  the design's relief judged against the resolved process and simulated as made,
//                the three resolutions, the checks, the reasons; the fabrication-aware variants;
//   Replication  the master the process makes copied through the chain: stages, warnings with
//                their locations, the copy simulated against the design;
//   Job          the relief (or a calibration artifact) as a job for the device: layers, passes,
//                hatch, time, the preflight, and its export. Nothing is ever executed;
//   Calibration  the test structures for the process and device, and measurements recorded as a
//                new revision of the calibration.
//
// Every figure comes from the service's operations (FabricationOperations.h), the same JSON as the
// automation interface: the long ones (feasibility, optimize, replication, job) run in the
// background on a copy of the project's state; the ones that change the project go through the
// controller.
#pragma once

#include <QString>
#include <QWidget>

#include <nlohmann/json.hpp>

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace Ui {
class FabricationWorkspace;
}

namespace lumaforge {

class BackgroundTask;
class DemoViewWidget;
class LumaProjectController;
struct FabricationContext;

class FabricationWorkspace : public QWidget {
    Q_OBJECT
public:
    explicit FabricationWorkspace(LumaProjectController* controller, QWidget* parent = nullptr);
    ~FabricationWorkspace() override;

    Ui::FabricationWorkspace& ui() { return *ui_; }
    // Reads the library and the project's choice again (another project, or a change elsewhere).
    void refresh();
    // Chooses the process, device, material and chain (kept in the open project). "" device: none.
    bool choose(const QString& process, const QString& device, const QString& material, const QString& chain = {});
    QString process() const;
    QString device() const;
    QString material() const;
    QString chain() const;
    // The resolution of the shown choice (fabrication.resolve).
    const nlohmann::json& resolved() const { return resolved_; }

    // The long calculations, in the background (false when one cannot start).
    bool assess();
    bool optimize();
    bool replicate();
    bool prepareJob();
    bool running() const;
    bool waitForResult(int milliseconds);
    // The last result of "feasibility", "optimize", "replication" or "job" (null before one).
    const nlohmann::json& result(const std::string& kind) const;

    // Writes the prepared job's files into `directory` (the folder chooser's when empty).
    bool exportJob(const QString& directory = {});
    // The Job tab with a calibration artifact as its source (the laboratory's calibration manager,
    // steps 2 and 3: generate and export it); false when the artifact is not offered.
    bool showArtifactJob(const QString& artifact);
    // Sets a device parameter's shown setting (the unit shown beside it); saved by saveDevice.
    bool setParameter(const QString& id, const QString& shown);
    bool saveDevice(bool userLibrary = false);
    // A measurement to record, in the unit shown for its quantity (µm, or ° for a slope).
    bool addMeasurement(const QString& quantity, double shown, const QString& artifact = {});
    bool recordCalibration();
    // The pictures: the relief as designed and as made, the master and the copy, the job, and where the
    // process changes the relief (the feasibility overlay).
    std::vector<DemoViewWidget*> viewWidgets() const { return views_; }
    QString lastError() const { return lastError_; }

    // The export folder (a dialog otherwise); replaced by the tests.
    std::function<QString()> chooseDirectory;

private:
    void populateChoices();
    void showResolved();
    void showDevice();
    void showFeasibility();
    void showOptimization();
    void showReplication();
    void showJob();
    void showArtifacts();
    void storeChoice();
    void fail(const QString& message);
    nlohmann::json choiceArguments() const;
    nlohmann::json jobSettings() const;
    FabricationContext context() const;
    bool start(const std::string& kind, const std::string& operation, nlohmann::json arguments);

    LumaProjectController* controller_;
    std::unique_ptr<Ui::FabricationWorkspace> ui_;
    BackgroundTask* task_;
    nlohmann::json library_, resolved_, deviceProfile_;
    std::map<std::string, nlohmann::json> results_;
    std::shared_ptr<nlohmann::json> pending_;
    std::string pendingKind_;
    nlohmann::json measurements_ = nlohmann::json::array();
    std::vector<DemoViewWidget*> views_;
    bool loading_ = false;
    QString lastError_;
};

}  // namespace lumaforge
