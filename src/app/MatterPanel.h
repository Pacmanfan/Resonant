// The "Matter" panel (REQ-CHAT-20261127-001, RES-FAM-019): an architecture's regions (role,
// place, material source, process), its layer stacks drawn as an idealized model with their
// interfaces, the analyses with their results and assumptions, the manufacturability check,
// the exploration (findings apart from hypotheses) and the mechanisms between domains, a
// side-by-side comparison of the alternatives, and a stack sent to the coupled engine.
#pragma once

#include <QWidget>

#include <nlohmann/json.hpp>

#include <memory>

class MatterController;
class MatterEditorDialog;
class StackView;
class QPushButton;
namespace Ui {
class MatterPanel;
}

class MatterPanel : public QWidget {
    Q_OBJECT
public:
    explicit MatterPanel(QWidget* parent = nullptr);
    ~MatterPanel() override;

    void setController(MatterController* controller);

    // For tests.
    int architectureCount() const;
    void selectArchitecture(const QString& id);
    void selectAnalysis(const QString& id);
    void setOptions(const QString& options);
    int regionRows() const;
    int interfaceRows() const;
    StackView* stackView() const;
    QPushButton* runButton() const;
    QPushButton* manufactureButton() const;
    QPushButton* exploreButton() const;
    QPushButton* mechanismsButton() const;
    QPushButton* duplicateButton() const;
    QPushButton* compareButton() const;
    QPushButton* systemButton() const;
    QString resultText() const;
    int plottedPoints() const;
    QString manufactureStatus() const;
    int manufactureRows() const;
    QString manufactureCell(int row, int column) const;
    QString exploreText() const;
    int compareRows() const;
    int compareColumns() const;
    QString statusText() const;
    void setMechanismDomains(const QString& from, const QString& to);
    // The 3D view (REQ-CHAT-20261128-008).
    void selectViewField(const QString& key);  // empty: the geometry only
    void setViewOptions(const QString& options);
    void setViewLayers(bool regions, bool layerBoundaries, bool interfaces, bool directions, bool field);
    QPushButton* viewShowButton() const;
    QString viewLegend() const;
    // The architecture in the visualization workspace (REQ-CHAT-20261128-110).
    void setMicrostructureOptions(const QString& options);
    QPushButton* visualizeButton() const;
    QString visualizationText() const;
    QStringList lastRegistered() const { return lastRegistered_; }  // the dataset ids of the last registration
    // The last 3D view drawn, without its geometry: field (key, label, unit, sampling, source, range), regions,
    // interfaces with their models, the number of directions, elements, notes; empty after a refusal.
    const nlohmann::json& lastView() const { return lastView_; }
    // What was registered: the service's report (rows, levels, manufacturing, warnings) and the ids, or why nothing was.
    void setVisualizationResult(const nlohmann::json& report, const QStringList& registered);
    void setVisualizationError(const QString& message);
    // The workspace (REQ-CHAT-20261128-111): the guided workflow and the parts of the work, and the history.
    void showWorkspace();
    void showHistory();
    int workspaceSteps() const;           // rows under "Guided workflow"
    int workspaceItems() const;           // rows under "Workspace"
    QString workspaceStatus(int step) const;  // the status of step 1..14
    QString workspaceNext() const;
    void selectWorkspaceStep(int step);
    QPushButton* workspaceGoButton() const;
    int historyRows() const;
    QString historyDerived() const;
    QString currentTabTitle() const;
    // A tab by its title ("Regions", "Stack", "3D View", ...), a stack by its id; false when there is none.
    bool showTab(const QString& title);
    // Takes the stack's body out of the viewport, as the 3D View tab's Clear button does.
    void clearView();
    bool selectStack(const QString& id);
    // The architectures side by side with the stack analyses named (empty: the service's defaults), in the
    // Compare tab (REQ-CHAT-20261128-050); the result stays readable as lastComparison().
    bool compareArchitectures(const QStringList& ids, const nlohmann::json& analyses);
    const nlohmann::json& lastComparison() const { return lastComparison_; }
    // The last analysis the Analyze tab ran (empty after a refusal).
    const nlohmann::json& lastAnalysis() const { return lastAnalysis_; }
    // An evaluation of the architecture (scale separation, finite cells, ...) written out in the Explore
    // tab: each criterion with its status, value and message, then the notes (REQ-CHAT-20261128-050).
    void showEvaluation(const QString& operation, const nlohmann::json& result);
    // Writes the CAD file (as the Export button does, without its file dialog); returns an error or empty.
    QString exportCadTo(const QString& path, const QString& format);
    MatterEditorDialog* showEditor();

signals:
    // The architecture and the options (JSON) whose datasets are to be registered in the visualization workspace.
    void visualizationRequested(const QString& architecture, const QString& options);
    // A step is done in another dock: "Laboratory", "Optimization Studio", "Material Scales".
    void dockRequested(const QString& dock);

public slots:
    void refresh();

private:
    void showArchitecture();
    void showStack();
    QString currentId() const;
    void showView();
    void goToSelectedStep();
    nlohmann::json current_ = nlohmann::json::object();
    nlohmann::json workspace_ = nlohmann::json::object();
    nlohmann::json lastComparison_ = nlohmann::json::object();
    nlohmann::json lastAnalysis_ = nlohmann::json::object();
    nlohmann::json lastView_ = nlohmann::json::object();
    QStringList lastRegistered_;
    MatterEditorDialog* editor_ = nullptr;
    std::unique_ptr<Ui::MatterPanel> ui_;
    MatterController* controller_ = nullptr;
};
