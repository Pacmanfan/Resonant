// The Laboratory (REQ-CHAT-20261206-028; RES-LUMA-032, RES-LUMA-033, RES-OFAB-009, RES-OFAB-010):
// the window of what was made and measured, opened from the home screen's Optical Experiment,
// Design > Laboratory and the diffractive designer's step 9. Tabs:
//   Experiments    the open project's experiments (design experiments and calibration runs): the
//                  record as its report, a new experiment from the design (its prediction computed
//                  then), the making recorded as a new revision, the report exported;
//   Measurements   the files measured on the bench imported with their provenance, and analysed
//                  against the prediction: the measured picture, the predicted one and the error map
//                  side by side, the figures and the statements;
//   Compare        two experiments side by side;
//   Calibration    the eight steps of a calibration (prompt §17): choose the artifact, generate and
//                  export its job (in Fabrication Engineering), record the parameters as made and
//                  each step's measurement, analyse the deviations, apply them as the calibration's
//                  next revision, its earlier revisions kept and listed.
//
// Everything goes through the service's laboratory operations (LaboratoryOperations.h), the same JSON
// as the automation interface: the long ones (an experiment's prediction, an analysis, a calibration
// run) run in the background on a copy of the project and are applied through the controller only if
// the project has not changed meanwhile; the short ones go through the controller directly.
#pragma once

#include <QString>
#include <QWidget>

#include <nlohmann/json.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace Ui {
class LaboratoryWindow;
}

namespace lumaforge {

class BackgroundTask;
class CollapsibleSection;
class DemoViewWidget;
class LumaProjectController;
struct LaboratoryUpdate;

class LaboratoryWindow : public QWidget {
    Q_OBJECT

public:
    explicit LaboratoryWindow(LumaProjectController* controller, QWidget* parent = nullptr);
    ~LaboratoryWindow() override;

    Ui::LaboratoryWindow& ui() { return *ui_; }

    // Reads the project's experiments and the calibration choice again.
    void refresh();
    // The experiment shown ("" none) and choosing one.
    QString currentExperiment() const;
    bool selectExperiment(const QString& id);
    // The shown experiment as the service gives it (null when none).
    nlohmann::json experiment() const;

    // A design experiment of the open project, in the background; selected when it is recorded.
    bool createExperiment(const QString& name = {});
    // The record fields as the shown experiment's next revision.
    bool saveRecord();
    // A measurement file into the shown experiment, read with the import choices shown.
    bool importMeasurement(const QString& path);
    // The analysis chosen (kind and its settings as shown) of the shown experiment, in the background.
    bool analyze();
    bool setAnalysis(const QString& kind, const QString& measurement = {});
    // The shown experiment's report written into `directory` (the folder chooser's when empty).
    bool exportReport(const QString& directory = {});
    // Two experiments side by side in the Compare tab.
    bool compare(const QString& a, const QString& b);

    // Calibration: the artifact, a step's measurement in the unit shown (NaN: not measured),
    // whether it came out, the run recorded and analysed (in the background), its revision with new
    // measurements, and its application to the calibration.
    bool chooseArtifact(const QString& id);
    bool setStep(int row, bool cameOut, double shownValue, const QString& note = {});
    bool recordRun();
    // The selected run's own artifact and measurements into the table, then saved as its revision.
    bool loadRun();
    bool reviseRun();
    bool applyCalibration();

    bool running() const;
    // Processes events until the background work ends; false on timeout or failure.
    bool waitForResult(int milliseconds);
    QString lastError() const { return lastError_; }
    // The last result of the background work and of the short operations.
    const nlohmann::json& lastResult() const { return lastResult_; }
    // The measured, predicted and difference pictures of the shown analysis.
    std::vector<DemoViewWidget*> viewWidgets() const { return views_; }

signals:
    // Steps 2 and 3: the artifact's job, prepared and exported in Fabrication Engineering.
    void jobRequested(const QString& artifact);
    void fabricationRequested();

private:
    using Done = std::function<void(const nlohmann::json&)>;
    bool start(const std::string& operation, nlohmann::json arguments, Done done);
    nlohmann::json call(const std::string& operation, const nlohmann::json& arguments);
    void fail(const QString& message);
    void showExperiment();
    void showMeasurements(const nlohmann::json& e);
    void showAnalysis(const nlohmann::json& e, const nlohmann::json& analysis);
    void showCalibration();
    void showArtifactSteps();
    void fillSteps(const nlohmann::json& artifact, const nlohmann::json& steps);
    void showCalibrationHistory();
    nlohmann::json runSteps() const;
    void updateEnabled();

    LumaProjectController* controller_;
    std::unique_ptr<Ui::LaboratoryWindow> ui_;
    BackgroundTask* task_;
    CollapsibleSection* record_ = nullptr;
    CollapsibleSection* importMore_ = nullptr;
    std::vector<DemoViewWidget*> views_;  // measured, predicted, error
    nlohmann::json experiments_ = nlohmann::json::array();
    nlohmann::json artifacts_ = nlohmann::json::array();
    nlohmann::json resolved_ = nlohmann::json::object();
    nlohmann::json stepsArtifact_;  // the artifact whose steps the table shows
    QString stepsRun_;              // the run loaded into the table ("" a new run)
    nlohmann::json lastResult_;
    std::shared_ptr<LaboratoryUpdate> pendingUpdate_;
    std::shared_ptr<nlohmann::json> pendingOut_;
    std::uint64_t basedOn_ = 0;
    Done pendingDone_;
    QString lastError_;
    bool loading_ = false;
};

}  // namespace lumaforge
