// The guided workflow's six stage pages (REQ-CHAT-20261206-013, RES-LUMA-005, RES-LUMA-006):
// each asks one plain question, offers presets, explains its choices and keeps the details in a
// closed Advanced section. A page changes the project only through the controller
// (workflow.update), and shows the project again when it changes.
#pragma once

#include "ChoiceCatalog.h"
#include "TargetAssessment.h"

#include <QString>
#include <QWidget>

#include <nlohmann/json.hpp>

#include <functional>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <string>
#include <vector>

class QButtonGroup;
class QDoubleSpinBox;
class QListWidget;
class QToolButton;

namespace Ui {
class TargetStagePage;
class LightStagePage;
class ProjectionStagePage;
class DesignStagePage;
class CalculateStagePage;
class FabricateStagePage;
}  // namespace Ui

namespace lumaforge {

class CollapsibleSection;
class LumaProjectController;
struct LumaProject;

class StagePage : public QWidget {
    Q_OBJECT
public:
    StagePage(int stage, LumaProjectController* controller, QWidget* parent = nullptr);
    int stage() const { return stage_; }
    // Shows the project's settings; `units` is the preferred length unit (mm, cm or m).
    virtual void load(const LumaProject& project, const QString& units) = 0;
    // Opens or closes the Advanced section (Advanced Mode); a page without one ignores it.
    virtual void setAdvancedOpen(bool open);
    CollapsibleSection* advancedSection() const { return advanced_; }

protected:
    // Frames the page: the step line, the question and the help, from the workflow's stage table.
    void initFrame(QWidget* stepLabel, QWidget* questionLabel, QWidget* helpLabel);
    void initAdvanced(QToolButton* toggle, QWidget* body, const QString& title);
    // Applies settings to this page's stage (workflow.update).
    void applySettings(const nlohmann::json& settings);
    LumaProjectController* controller() const { return controller_; }
    bool loading_ = false;

private:
    int stage_;
    LumaProjectController* controller_;
    CollapsibleSection* advanced_ = nullptr;
};

class TargetStagePage : public StagePage {
    Q_OBJECT
public:
    explicit TargetStagePage(LumaProjectController* controller, QWidget* parent = nullptr);
    ~TargetStagePage() override;
    void load(const LumaProject& project, const QString& units) override;
    Ui::TargetStagePage& ui() { return *ui_; }
    // The import dialog's choice, replaced by the tests.
    std::function<QString()> chooseImage;
    // Advanced Mode opens "Adjust the picture" too.
    void setAdvancedOpen(bool open) override;
    // "Adjust the picture": the processing controls, closed by default (RES-LUMA-004).
    CollapsibleSection* adjustSection() const { return adjust_; }
    // The achievable-target assessment shown, or null (tests).
    const TargetAssessment* assessment() const { return assessment_.get(); }

private:
    void applyAdjustments();   // the controls -> the recorded processing (workflow.update)
    void loadAdjustments(const TargetSettings& target);
    void showAssessment(const LumaProject& project);
    void applyDefinition();

    std::unique_ptr<Ui::TargetStagePage> ui_;
    QButtonGroup* kinds_ = nullptr;
    double unitScale_ = 1000.0;
    CollapsibleSection* adjust_ = nullptr;
    int sourceWidth_ = 0, sourceHeight_ = 0;  // the picture before processing (for the resize step)
    std::unique_ptr<TargetAssessment> assessment_;
    std::vector<TargetAdjustment> adjustments_;  // behind the assessment's buttons
};

class LightStagePage : public StagePage {
    Q_OBJECT
public:
    explicit LightStagePage(LumaProjectController* controller, QWidget* parent = nullptr);
    ~LightStagePage() override;
    void load(const LumaProject& project, const QString& units) override;
    Ui::LightStagePage& ui() { return *ui_; }
    // The spin box of a preset parameter (null when the shown preset has none of that id).
    QDoubleSpinBox* parameterSpin(const QString& id) const;

private:
    void buildParameters(const std::string& preset);
    void applyCustomSource();

    std::unique_ptr<Ui::LightStagePage> ui_;
    std::string shownPreset_;
    std::vector<std::pair<std::string, QDoubleSpinBox*>> parameters_;
    std::vector<QWidget*> parameterRows_;
};

class ProjectionStagePage : public StagePage {
    Q_OBJECT
public:
    explicit ProjectionStagePage(LumaProjectController* controller, QWidget* parent = nullptr);
    ~ProjectionStagePage() override;
    void load(const LumaProject& project, const QString& units) override;
    Ui::ProjectionStagePage& ui() { return *ui_; }

private:
    std::unique_ptr<Ui::ProjectionStagePage> ui_;
    double unitScale_ = 1000.0;
};

class DesignStagePage : public StagePage {
    Q_OBJECT
public:
    explicit DesignStagePage(LumaProjectController* controller, QWidget* parent = nullptr);
    ~DesignStagePage() override;
    void load(const LumaProject& project, const QString& units) override;
    Ui::DesignStagePage& ui() { return *ui_; }

private:
    void applyGeometry(const char* key, double metres);
    void applyCondition();

    std::unique_ptr<Ui::DesignStagePage> ui_;
    CollapsibleSection* why_ = nullptr;
};

// Step 5 (REQ-CHAT-20261206-016): the feasibility before the calculation, the calculation with
// its progress, stage and remaining time, the calculated optic with its quality, tolerance,
// limitations and suggestions, the objectives in Advanced, and the forward simulation.
class CalculateStagePage : public StagePage {
    Q_OBJECT
public:
    explicit CalculateStagePage(LumaProjectController* controller, QWidget* parent = nullptr);
    ~CalculateStagePage() override;
    void load(const LumaProject& project, const QString& units) override;
    Ui::CalculateStagePage& ui() { return *ui_; }

signals:
    void showSceneRequested();
    void comparisonRequested();
    void stageRequested(int stage);

private:
    void showSimulationState();
    void showDesignState();
    void showFeasibility(const LumaProject& project);
    void showDesign(const LumaProject& project);
    void loadObjectives(const LumaProject& project);
    // A fix or a suggestion: {"action": "refine"}, {"stage", "settings"} (applied), or {"stage"} (shown).
    void applyChange(const nlohmann::json& change);
    void applyObjective(const char* key, const nlohmann::json& value);

    std::unique_ptr<Ui::CalculateStagePage> ui_;
    QString lastMessage_;
    QString lastDesignMessage_;
    std::vector<nlohmann::json> fixes_, suggestions_;
    std::string feasibilityKey_;
    bool feasible_ = false;
    CollapsibleSection* limitations_ = nullptr;
    class QTimer* clock_ = nullptr;
};

class FabricateStagePage : public StagePage {
    Q_OBJECT
public:
    explicit FabricateStagePage(LumaProjectController* controller, QWidget* parent = nullptr);
    ~FabricateStagePage() override;
    void load(const LumaProject& project, const QString& units) override;
    Ui::FabricateStagePage& ui() { return *ui_; }
    // The format ids ticked in the export list.
    QStringList chosenFormats() const;
    // Asks for the export folder (a folder dialog unless replaced, as the tests do).
    void setFolderChooser(std::function<QString()> chooser) { chooseFolder_ = std::move(chooser); }

signals:
    void geometryShown();  // generated geometry is ready to be looked at

private:
    void showGeometryState();
    void applyAdvanced(const char* key, const nlohmann::json& value);
    void exportGeometry();

    std::unique_ptr<Ui::FabricateStagePage> ui_;
    std::function<QString()> chooseFolder_;
    QString lastMessage_, lastExport_;
};

// Fills a list with choices (label, description below it; the id in Qt::UserRole).
void fillChoiceList(QListWidget* list, const std::vector<Choice>& choices);
// Selects the list's row of `id` without emitting signals.
void selectChoice(QListWidget* list, const std::string& id);

}  // namespace lumaforge
