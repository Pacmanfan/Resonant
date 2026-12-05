// The Matter Fabricator Studio panel (REQ-CHAT-20261130-018, Prompt 40 stage 8; RES-VMF-053..054): the four
// experiments - Chladni plate, spouting bowl, acoustic matter sculptor, three-dimensional assembly - with their
// geometry, material and excitation controls; the experiments the project keeps; the target-design (object-design)
// view of the arrangements the assembly builds; a run in the background shown in the main viewport (the layer
// stack's colour maps, glyphs, particles and outlines) with its playback; and the summary of every quantity the
// run computed, its model, fidelity and validity, and what is not calculated. The form is a .ui form.
#pragma once

#include "coupling/MatterFabricator.h"

#include <QWidget>

#include <nlohmann/json.hpp>

#include <memory>

class MatterFabricatorController;
namespace Ui {
class MatterFabricatorPanel;
}
class QPushButton;
class TargetPreviewWidget;

class MatterFabricatorPanel : public QWidget {
    Q_OBJECT
public:
    explicit MatterFabricatorPanel(QWidget* parent = nullptr);
    ~MatterFabricatorPanel() override;

    void setController(MatterFabricatorController* controller);

    // The experiment the form states (kind, name, parameters).
    resonant::coupling::MatterExperiment experiment() const;
    // The target design the target-design view states.
    resonant::Result<resonant::coupling::TargetDesign> targetDesign() const;

    // For tests and demonstrations.
    void setKind(resonant::coupling::MatterExperimentKind kind);
    resonant::coupling::MatterExperimentKind kind() const;
    int savedCount() const;
    bool selectSaved(const QString& id);
    void setExperimentName(const QString& name);
    void setTargetDesignKind(const QString& kind);
    bool selectTargetDesign(const QString& id);
    void setDesignName(const QString& name);
    void setDesignCount(int count);
    void setDesignSize(double millimetres);
    void setDesignGrid(int columns, int rows, int layers);
    int positionRows() const;
    void addPosition(double xMm, double yMm, double zMm);
    void setAssemblyTarget(const QString& id);
    void setChladniMode(int mode);
    void setGrainCount(int count);
    void setDuration(double seconds);
    void setArrayAmplitude(double pascal);
    void setMoveTime(double milliseconds);
    QPushButton* runButton() const;
    QPushButton* saveButton() const;
    QPushButton* designSaveButton() const;
    QPushButton* playButton() const;
    QPushButton* modesButton() const;
    QString summaryText() const;
    QString modesText() const;
    QString statusText() const;
    QString designStatusText() const;
    QStringList shownQuantities() const;  // the colour map's choices
    bool selectQuantity(const QString& datasetId);
    bool setStyle(const QString& style);  // "studio", "engineering", "cinematic", "analytical" (as the Style box does)
    const TargetPreviewWidget* preview() const;
    void setPlaybackLength(double seconds);
    void seekFraction(double fraction);  // as the time slider does

public slots:
    void refresh();
    void run();
    void save();
    void saveDesign();
    void computeModes();

private:
    void fillCombos();
    void fill(const resonant::coupling::MatterExperiment& e);
    void fillDesign(const resonant::coupling::TargetDesign& t);
    void updateKindPage();
    void updateDesignForm();
    void updatePreview();
    void showSummary(const nlohmann::json& summary);
    void onRunFinished(bool ok, const QString& message);
    void onTime(double time);
    void status(const QString& text);

    std::unique_ptr<Ui::MatterFabricatorPanel> ui_;
    MatterFabricatorController* controller_ = nullptr;
    resonant::coupling::MatterExperiment current_;  // the experiment loaded (keeps the parameters the form does not show)
    resonant::coupling::TargetDesign design_;       // the target design loaded
    bool filling_ = false;
};
