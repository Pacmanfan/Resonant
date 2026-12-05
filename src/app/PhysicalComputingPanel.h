// The "Physical Computing Studio" (REQ-CHAT-20261128-149, RES-PHC-039; its modules REQ-CHAT-20261128-170,
// RES-PHC-072..077): one design (the task, the physical network, the material programming, encodings,
// excitations, readouts, references, benchmarks, validations) started from the catalog's example or
// a stored one, validated against the catalog and the project's field-programmable materials, kept
// in the project, run by request kind, and looked at through the views of its result in the order of
// the computation's stages, with the computation records and the provenance of every run.
//
// The Studio's modules A..K (coupling::computingStudioModules) are views of that one design: each
// shows the objects of its sections as a table, edits its sections as JSON (the whole design is
// checked when they are applied), prepares the request kinds it runs, opens the existing editors it
// works with (geometry, materials, resonators, metamaterial cells, programmable structures, the
// laboratory) and offers its other actions (import a network or a configuration, plan a laboratory
// experiment, a synthetic acquisition, the experimental workflow, export a result).
#pragma once

#include "coupling/AdaptiveViews.h"

#include <QWidget>

#include <nlohmann/json.hpp>

#include <memory>
#include <vector>

class PhysicalComputingController;
class PlotWidget;
class QPushButton;
namespace Ui {
class PhysicalComputingPanel;
}

class PhysicalComputingPanel : public QWidget {
    Q_OBJECT
public:
    explicit PhysicalComputingPanel(QWidget* parent = nullptr);
    ~PhysicalComputingPanel() override;

    void setController(PhysicalComputingController* controller);

    // For tests and Demo Studio.
    void loadExample();
    QString designText() const;
    void setDesignText(const QString& text);
    bool validateDesign();               // true when valid; issues listed
    int issueCount() const;
    bool saveDesign();
    int storedCount() const;
    void selectStored(const QString& id);
    QStringList kindChoices() const;
    void selectKind(const QString& kind);
    QString requestText() const;
    void setRequestText(const QString& text);
    bool runRequest();                   // false with statusText() when it did not run
    QStringList viewChoices() const;
    void selectView(const QString& id);
    const PlotWidget& plot() const;
    QString statusText() const;
    QString noteText() const;
    QString provenance() const;
    const nlohmann::json& result() const { return result_; }
    // A full-wave result's field in the viewport, in step with the plot's time marker (REQ-CHAT-20261128-152).
    QStringList fieldPlanes() const;
    bool selectFieldPlane(const QString& id);
    int fieldFrameCount() const;
    void showFieldFrame(int index);
    void playField(bool playing);
    double fieldTime() const;  // s

    // The modules (REQ-CHAT-20261128-170).
    QStringList moduleIds() const;
    bool selectModule(const QString& id);
    QString currentModule() const;
    int moduleRowCount() const;
    QStringList moduleColumns() const;
    QString moduleCell(int row, int column) const;
    QString sectionText() const;
    void setSectionText(const QString& text);
    bool applySection();                 // the module's sections into the design, then validated
    QStringList moduleKinds() const;
    bool prepareRequest(const QString& kind);  // the kind selected with a template for the design, on the Run page
    QStringList editorChoices() const;
    bool openEditor(const QString& id);  // emits editorRequested
    QStringList actionChoices() const;
    bool selectAction(const QString& id);
    QString actionText() const;
    void setActionText(const QString& text);
    bool runAction();                    // false with statusText() when it did not run
    const nlohmann::json& actionResult() const { return actionResult_; }
    // The stages of the result (input, control, material, constitutive, field, network, measured, decoded, reference, error).
    QStringList stageChoices() const;
    bool selectStage(const QString& stage);  // shows the stage's first view
    QStringList stageViews(const QString& stage) const;
    int historyCount() const;
    void selectHistory(int index);
    QString exportResult(const QString& format);  // the current result as JSON or CSV (empty with statusText() when refused)

signals:
    // An existing editor of the application asked for: geometry, materials, material-state,
    // resonators, metamaterials, programmable-structures, laboratory.
    void editorRequested(const QString& editor);

private:
    void refreshStored();
    void showView(int index);
    void fillRequestTemplate(const QString& kind);
    void markTime(double simulatedSeconds);
    void refreshModule();
    void fillActionTemplate(const QString& action);
    void showProvenance(int index);
    nlohmann::json currentDesign() const;  // the design text as JSON (discarded when it is not)

    std::unique_ptr<Ui::PhysicalComputingPanel> ui_;
    PhysicalComputingController* controller_ = nullptr;
    nlohmann::json result_ = nlohmann::json::object();
    nlohmann::json actionResult_ = nlohmann::json::object();
    nlohmann::json pipeline_ = nlohmann::json::array();
    std::vector<resonant::coupling::AdaptiveView> views_;
    std::vector<nlohmann::json> history_;  // {"result", "provenance"} of every run of the session
};
