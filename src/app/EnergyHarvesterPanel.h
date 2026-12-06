// The "Energy Harvester" workspace (Prompt 33 stage 6, REQ-CHAT-20261128-119, RES-REH-038): one workflow in nine
// sections - device architecture, acoustic environment, structure and materials, transducer and circuit, simulation,
// results, optimization, validation, comparison - over the devices and revisions the project keeps. Every number
// comes from EnergyHarvesterService and every result shows the device, its revision, the fidelity and the settings
// that computed it. Optimization runs in the Optimization panel (the workspace adds its problem and shows its history).
#pragma once

#include <QWidget>

#include <nlohmann/json.hpp>

#include <memory>

class EnergyHarvesterController;
namespace Ui {
class EnergyHarvesterPanel;
}
class QPushButton;
class QTableWidget;

class EnergyHarvesterPanel : public QWidget {
    Q_OBJECT
public:
    explicit EnergyHarvesterPanel(QWidget* parent = nullptr);
    ~EnergyHarvesterPanel() override;

    void setController(EnergyHarvesterController* controller);

    // For tests and demonstrations.
    int deviceCount() const;
    QString currentDevice() const;
    QStringList sectionTitles() const;
    void showSection(int index);
    bool showSection(const QString& title);  // a section whose title contains it
    bool selectDevice(const QString& id);
    int designRow(const QString& id) const;  // the comparison list's row of a device or revision (-1: none)
    QPushButton* referenceButton() const;
    QPushButton* applyButton() const;
    QPushButton* runButton() const;
    QPushButton* sceneButton() const;
    QPushButton* keepRevisionButton() const;
    QPushButton* compareButton() const;
    QPushButton* checkButton() const;
    QPushButton* templateButton() const;
    // Sets the value of a parameter by path in its section's table (an edit the user makes).
    bool setParameter(const QString& path, double value);
    void setAnalysis(const QString& analysis);  // harmonic, frequency-response, band, transient, load-sweep, natural-frequencies
    void setFrequency(double hz);
    void setRange(double startHz, double endHz, int points);
    void setStyle(const QString& style);
    void setPhase(int degrees);
    void setRevisionLabel(const QString& label);
    void setStageForm(const QString& stage, const QString& form);
    bool replaceStage();
    void checkDesign(int row, bool checked);
    int designRows() const;
    QString resultsText() const;
    int rows(const QString& table) const;  // stage, environment, structure, circuit, chain, scene, instant, run, check, comparison, revision, lab
    QString cell(const QString& table, int row, int column) const;
    QString statusText() const;
    QString validationSummary() const;
    QString experimentStatus() const;
    const nlohmann::json& lastResult() const { return result_; }
    // Draws a dataset of the computed scene in the viewport (RES-REH-038); false, with why, if it cannot.
    bool showDataset(const QString& id, QString* why = nullptr);

signals:
    void optimizationTemplateRequested(const QString& templateId);
    void optimizationPanelRequested();
    void laboratoryPanelRequested();

public slots:
    void refresh();
    void apply();
    void run();
    void computeScene();
    void keepRevision();
    void compare();
    void check();

private:
    nlohmann::json device() const;  // the selected device's definition
    void fillSections();
    void fillParameters(const nlohmann::json& parameters);
    void fillStageForm();
    void fillDesigns();
    void fillOptimization();
    void fillValidation();
    nlohmann::json request(const char* operation) const;
    void showResult(const nlohmann::json& out);
    void showScene();
    void showInstant();
    void status(const QString& text);
    QTableWidget* table(const QString& name) const;
    QString provenance(const nlohmann::json& out) const;

    std::unique_ptr<Ui::EnergyHarvesterPanel> ui_;
    EnergyHarvesterController* controller_ = nullptr;
    nlohmann::json catalog_ = nlohmann::json::object();
    nlohmann::json devices_ = nlohmann::json::array();
    nlohmann::json revisions_ = nlohmann::json::array();
    nlohmann::json stages_ = nlohmann::json::object();
    nlohmann::json result_ = nlohmann::json::object();
    nlohmann::json scene_ = nlohmann::json::object();
    double sceneFrequency_ = 0.0;
    bool filling_ = false;
};
