// The "Electric Bell" panel (REQ-CHAT-20261128-069, RES-BELL-031): the bell systems the project
// keeps, a guided setup of the main parameters with the advanced ones folded away, the solver
// controls, the results with their fidelity, the energy pathways and balance, the validation
// report and the visualization scene by domain. Every number comes from ElectricBellService.
#pragma once

#include <QWidget>

#include <nlohmann/json.hpp>

#include <memory>

class ElectricBellController;
namespace Ui {
class ElectricBellPanel;
}
class QPushButton;

class ElectricBellPanel : public QWidget {
    Q_OBJECT
public:
    explicit ElectricBellPanel(QWidget* parent = nullptr);
    ~ElectricBellPanel() override;

    void setController(ElectricBellController* controller);

    // For tests and demonstrations.
    int systemCount() const;
    QString currentSystem() const;
    QPushButton* referenceButton() const;
    QPushButton* applyButton() const;
    QPushButton* runButton() const;
    QPushButton* validateButton() const;
    QPushButton* sceneButton() const;
    void setLoadResistance(double ohm);
    void setSourceFrequency(double hz);
    void setAnalysis(const QString& analysis);  // harmonic, transient
    QString resultsText() const;
    int pathwayRows() const;
    QString pathwayCell(int row, int column) const;
    int validationRows() const;
    QString validationSummary() const;
    int sceneRows() const;
    void showDomain(const QString& domain, bool shown);
    QString statusText() const;
    const nlohmann::json& lastResult() const { return result_; }

public slots:
    void refresh();
    void run();
    void validate();
    void computeScene();
    void apply();

private:
    nlohmann::json system() const;  // the selected system's definition
    void fillSetup();
    nlohmann::json changes() const;  // the setup's values that differ from the definition, by parameter path
    nlohmann::json request(const char* operation) const;
    void showResult(const nlohmann::json& result);
    void showScene();
    void status(const QString& text);

    std::unique_ptr<Ui::ElectricBellPanel> ui_;
    ElectricBellController* controller_ = nullptr;
    nlohmann::json catalog_ = nlohmann::json::object();
    nlohmann::json systems_ = nlohmann::json::array();
    nlohmann::json result_ = nlohmann::json::object();
    nlohmann::json scene_ = nlohmann::json::object();
    bool filling_ = false;
};
