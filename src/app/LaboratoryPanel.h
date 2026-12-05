// The "Laboratory" panel (REQ-CHAT-20261126-023, RES-LAB-017): a study with its objective,
// models (and their staleness), deviations and datasets; the study's files imported with an
// import report; datasets plotted with their metadata; a comparison with a model, overlaid
// and with its residual; a calibration of physical parameters (a job) with estimates,
// intervals and identifiability, kept, validated on the study's validation data and applied
// only on request; the study's report and an evidence summary.
//
// Demonstration L (REQ-CHAT-20261128-051, RES-LAB-021) drives the same operations one at a time:
// one file imported with its full report, the data with their uncertainty band, a comparison
// with the nominal or the calibrated model and the residual's band, the identifiability in
// numbers, a validation's performance, the new material revision beside the original, and the
// original record checked without changing it.
#pragma once

#include "foundation/Result.h"

#include <QStringList>
#include <QWidget>

#include <nlohmann/json.hpp>

#include <memory>

class LaboratoryController;
namespace Ui {
class LaboratoryPanel;
}
class QPushButton;

class LaboratoryPanel : public QWidget {
    Q_OBJECT
public:
    explicit LaboratoryPanel(QWidget* parent = nullptr);
    ~LaboratoryPanel() override;

    void setController(LaboratoryController* controller);

    // The operations one at a time (Demo Studio, RES-LAB-021), each shown as its button shows it.
    bool showTab(const QString& name);  // study, data, compare, calibrate, report; false when there is no such tab
    // One file for the current study and a role (a path relative to the project, or absolute): its import report.
    resonant::Result<nlohmann::json> importFile(const QString& path, const QString& role);
    bool selectDatasetId(const QString& id);
    QString datasetWithRole(const QString& role) const;  // the current study's newest dataset of the role; empty: none
    // A comparison of a dataset with the study's model: its nominal parameters, or the kept calibration's estimates.
    // With the study's model: nominal, with the kept calibration's estimates, or (stated, an object
    // of parameter ids and values) at stated values (REQ-CHAT-20261204-007).
    resonant::Result<nlohmann::json> compareStudy(const QString& kind, const QString& measured, bool calibrated,
                                                  const nlohmann::json& stated = nlohmann::json());
    // Only these parameters ticked, and the calibration started as a job (calibrationReady follows).
    bool calibrateParameters(const QStringList& ids, QString* why = nullptr);
    resonant::Result<nlohmann::json> keepCalibration();
    resonant::Result<nlohmann::json> validateKept();
    resonant::Result<nlohmann::json> applyKept();
    resonant::Result<nlohmann::json> checkOriginalRecord();
    resonant::Result<QString> generateReport();
    QString keptCalibration() const { return calibrationId_; }
    const nlohmann::json& lastCalibration() const { return lastCalibration_; }

    // For tests.
    int studyCount() const;
    void selectStudy(const QString& id);
    QPushButton* importStudyButton() const;
    QPushButton* compareButton() const;
    QPushButton* calibrateButton() const;
    QPushButton* keepButton() const;
    QPushButton* validateButton() const;
    QPushButton* reportButton() const;
    QPushButton* explainButton() const;
    QPushButton* checkRecordButton() const;
    int datasetCount() const;
    void selectDataset(int row);
    int plottedPoints() const;
    int dataCurves() const;
    int issueRows() const;
    QString importReportText() const;
    QString datasetText() const;
    QString studyText() const;
    QString verdictText() const;
    int comparisonCurves() const;
    void selectComparisonKind(const QString& kind);  // response, transient, sweep, resonance
    QString comparisonAxis() const;                  // the overlay's axis label
    int residualPoints() const;
    int residualCurves() const;
    void setParameterEnabled(const QString& id, bool enabled);
    int estimateRows() const;
    QString estimate(const QString& id) const;  // "<estimate> [<lower>, <upper>] <identifiability>" by full or short id
    QString calibrationText() const;
    QString reportText() const;
    QString statusText() const;
    QString currentTab() const;  // the object name of the tab shown (studyTab, dataTab ...)

public slots:
    void refresh();

private:
    void showStudy();
    void showDataset();
    void fillParameters();
    void showImportReport(const nlohmann::json& report);
    void showEstimates(const nlohmann::json& parameters);
    QStringList describeCalibration(const nlohmann::json& record) const;
    resonant::Result<nlohmann::json> compareWith(const nlohmann::json& spec);
    bool startCalibration(QString* why);
    nlohmann::json currentStudy() const;
    nlohmann::json modelSpec() const;  // the study's {"id", "configuration"}
    nlohmann::json keptRecord() const;  // the kept calibration's record (empty: none)
    std::vector<std::string> datasetsWithRole(const std::string& role) const;

    std::unique_ptr<Ui::LaboratoryPanel> ui_;
    LaboratoryController* controller_ = nullptr;
    QString resultId_, calibrationId_, lastRecord_;
    nlohmann::json lastCalibration_ = nlohmann::json::object();
};
