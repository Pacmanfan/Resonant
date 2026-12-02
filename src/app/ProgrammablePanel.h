// The "Programmable Structures" panel (REQ-CHAT-20261128-140, RES-PGM-039): the workspace of
// programmable structures - the structure, its connections, its configurations (restore,
// compare by physical differences), transitions (planned from the actuators' limits, simulated,
// played back on their own sampled motion, performed only when feasible, sequences), wave
// responses compared across configurations, load paths, the energy of a transition and the
// manufacturing check with the export. Every action goes through ProgrammableStructureService;
// nothing is shown that the service did not compute, and every change is one undoable step.
#pragma once

#include <QWidget>

#include <nlohmann/json.hpp>

#include <memory>

class PlotWidget;
class ProgrammableController;
class QPushButton;
class QSlider;
namespace Ui {
class ProgrammablePanel;
}

class ProgrammablePanel : public QWidget {
    Q_OBJECT
public:
    explicit ProgrammablePanel(QWidget* parent = nullptr);
    ~ProgrammablePanel() override;

    void setController(ProgrammableController* controller);

    // For tests.
    QStringList structureChoices() const;
    void selectStructure(const QString& id);
    QString currentStructure() const;
    QStringList configurationChoices() const;
    void selectConfiguration(const QString& id);
    void selectComparison(const QString& id);
    void selectTransition(const QString& from, const QString& to);
    QPushButton* restoreButton() const;
    QPushButton* compareButton() const;
    QPushButton* simulateButton() const;
    QPushButton* sequenceButton() const;
    QPushButton* performButton() const;
    QPushButton* sceneButton() const;
    QPushButton* waveButton() const;
    QPushButton* mechanicsButton() const;
    QPushButton* energyButton() const;
    QPushButton* manufacturingButton() const;
    QPushButton* exportButton() const;
    QPushButton* editButton() const;
    QPushButton* saveButton() const;
    void setEditText(const QString& json);
    void setSaveId(const QString& id, const QString& intent);
    QSlider* playbackSlider() const;
    int componentRows() const;
    int connectionRows() const;
    QString compareText() const;
    QString transitionText() const;
    QString playbackText() const;
    QString waveText() const;
    QString mechanicsText() const;
    QString energyText() const;
    QString manufacturingText() const;
    QString statusText() const;
    void setLoadText(const QString& json);
    void setManufacturingText(const QString& json);
    const PlotWidget& plot() const;
    const nlohmann::json& lastExport() const { return export_; }
    QPushButton* studyButton() const;
    QString studyText() const;
    const nlohmann::json& study() const { return study_; }

    // For Demo Studio (REQ-CHAT-20261128-141): PWS-1's reference study run within the call, and
    // the views of the panel by name, each computed by the service when it is shown.
    bool runReferenceStudy(QString* error = nullptr);
    QStringList viewChoices() const;
    bool showView(const QString& view, const nlohmann::json& params, QString* error = nullptr);

public slots:
    void refresh();

private:
    nlohmann::json structure() const;
    nlohmann::json request(const std::string& operation) const;
    void showStructure();
    void restore();
    void compare();
    void simulate();
    void sequence();
    void perform();
    void showPlayback();
    void showInScene();
    void compareWaves();
    void plotPort();
    void compareLoadPaths();
    void ledger();
    void manufacturing();
    void exportStep();
    void applyEdit();
    void saveConfiguration();
    void showStudy();
    void showCell(const nlohmann::json& params);
    void showStudyMechanics();
    void status(const QString& text);

    std::unique_ptr<Ui::ProgrammablePanel> ui_;
    ProgrammableController* controller_ = nullptr;
    nlohmann::json structures_ = nlohmann::json::array();
    nlohmann::json transition_ = nlohmann::json::object();
    nlohmann::json waves_ = nlohmann::json::object();
    nlohmann::json export_ = nlohmann::json::object();
    nlohmann::json study_ = nlohmann::json::object();
    bool filling_ = false;
};
