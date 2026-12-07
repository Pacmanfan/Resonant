// The diffractive surface workspace (REQ-CHAT-20261206-023, RES-LUMA-026 steps 1 to 8,
// RES-LUMA-027, RES-OFAB-004): the main window's page for a project of kind "diffractive",
// a guided sequence of steps with the advanced settings folded away:
//   1 Goal         what the light should do (the goals of later phases listed with their phase)
//   2 Light        a source preset or the wavelength, the beam, the angle of incidence
//   3 Conditions   the goal's numbers and the element's size; mode, material, levels folded
//   4 Structure    the recommended structure and why, scalar theory's expected efficiency
//   5 Simulate     the engine's wave optics: a preview, then the full calculation, the views,
//                  the orders against scalar theory, the model and its limits
//   6 Process      the process profiles (the generic family templates) with every limit's basis
//   7 Feasibility  the relief checked against the process and simulated as it would be made
//   8 Geometry     the relief inspected and written (height map, CSV, level masks, solid)
// Every edit is written to the project through the service (diffractive.set), so the automation
// API and this page change the same design. The calculations run in the background
// (BackgroundTask) with the model's own functions, the same as the automation operations
// diffractive.simulate and fabrication.feasibility.
#pragma once

#include "DiffractiveDesign.h"

#include <QString>
#include <QStringList>
#include <QWidget>

#include <memory>
#include <optional>
#include <vector>

namespace Ui {
class DiffractiveWorkspace;
}

namespace lumaforge {

class BackgroundTask;
class CollapsibleSection;
class DemoViewWidget;
class LumaProjectController;

class DiffractiveWorkspace : public QWidget {
    Q_OBJECT
public:
    enum Step { Goal = 0, Light, Conditions, Structure, Simulate, Process, Feasibility, Geometry, StepCount };

    explicit DiffractiveWorkspace(LumaProjectController* controller, QWidget* parent = nullptr);
    ~DiffractiveWorkspace() override;

    Ui::DiffractiveWorkspace& ui() { return *ui_; }
    // Shows the open project's diffractive design (a new project: the first step).
    void refresh();
    void showStep(int step);
    int currentStep() const;
    const DiffractiveDesign& design() const { return design_; }
    // Chooses a goal of the first step (false: unknown, or one of a later phase).
    bool setGoal(const QString& id);
    // image and hologram (REQ-CHAT-20261206-025): read a picture file into the design (its grey
    // levels; the design keeps the picture, not the file); false with lastError() when unreadable.
    bool setPictureFile(const QString& path);

    // 5. Starts the calculation: the preview, then the full grid (false with lastError()).
    bool calculate();
    bool calculating() const;
    bool waitForCalculation(int milliseconds);
    // The latest shown simulation (the preview until the full one arrives); null before one.
    const DiffractiveSimulation* simulation() const { return simulation_ ? &*simulation_ : nullptr; }

    // 6. and 7.
    bool selectProcess(const QString& id);
    bool assess();
    bool assessing() const;
    bool waitForAssessment(int milliseconds);
    const FabricationAssessment* assessment() const { return assessment_ ? &*assessment_ : nullptr; }

    // 8. Writes the chosen formats of the relief into `directory`; the files written.
    QStringList exportGeometry(const QString& directory);

    std::vector<DemoViewWidget*> viewWidgets() const { return views_; }
    QString lastError() const { return lastError_; }

signals:
    void homeRequested();
    void saveRequested();
    void playgroundRequested();
    void fabricationRequested();  // Fabrication Engineering (REQ-CHAT-20261206-027)
    void laboratoryRequested();   // the Laboratory, step 9 (REQ-CHAT-20261206-028)
    void advancedRequested();     // the Advanced Workspace (REQ-CHAT-20261206-029)

private:
    void populate();
    void showDesign();
    void applyControls();
    void store();
    void showStructure();
    void invalidate(const QString& why);
    void startCalculation(bool preview);
    void showSimulation();
    void showProcess();
    void showAssessment();
    void showRelief();
    void chooseExport();
    void refreshStepList();

    std::unique_ptr<Ui::DiffractiveWorkspace> ui_;
    LumaProjectController* controller_;
    BackgroundTask* simulateTask_;
    BackgroundTask* assessTask_;
    CollapsibleSection* advanced_;
    CollapsibleSection* notes_;
    CollapsibleSection* model_;
    DiffractiveDesign design_;
    std::string shownProject_;
    bool loading_ = false;
    bool fullPending_ = false;
    std::optional<DiffractiveSimulation> simulation_;
    std::optional<FabricationAssessment> assessment_;
    std::shared_ptr<std::optional<resonant::Result<DiffractiveSimulation>>> simulateResult_;
    std::shared_ptr<std::optional<resonant::Result<FabricationAssessment>>> assessResult_;
    std::vector<DemoViewWidget*> views_;
    QString lastError_;
    QString lightIntro_;  // the light step's explanation (the colour goal replaces it)
};

}  // namespace lumaforge
