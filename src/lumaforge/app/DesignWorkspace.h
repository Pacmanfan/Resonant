// The guided design workspace (REQ-CHAT-20261206-013, RES-LUMA-005, RES-LUMA-006, RES-LUMA-012):
// the six steps on the left with their state, the current step's page in the centre with Back and
// Continue, and on the right the target and its simulated projection (REQ-CHAT-20261206-014),
// the setup schematic, the explanations and the notes.
#pragma once

#include <QWidget>

#include <array>
#include <memory>
#include <string>

namespace Ui {
class DesignWorkspace;
}

namespace lumaforge {

class CollapsibleSection;
struct LumaProject;
class LumaProjectController;
class StagePage;

class IrradianceView;

class DesignWorkspace : public QWidget {
    Q_OBJECT
public:
    DesignWorkspace(LumaProjectController* controller, QWidget* parent = nullptr);
    ~DesignWorkspace() override;

    // Shows the project again (after any change).
    void refresh();
    // Shows a stage (1..6) if it is available.
    bool showStage(int stage);
    int shownStage() const;
    StagePage* page(int stage) const { return pages_[std::size_t(stage - 1)]; }
    void setUnits(const QString& units);
    void setAdvancedMode(bool on);
    Ui::DesignWorkspace& ui() { return *ui_; }
    IrradianceView* irradianceView() const;

signals:
    void homeRequested();
    void saveRequested();
    void renameRequested();
    void showSceneRequested();

private:
    void continueFromStage();
    void showGeometry();
    void refreshSimulation(const LumaProject& project);
    void refreshComparison(const LumaProject& project);

    std::unique_ptr<Ui::DesignWorkspace> ui_;
    LumaProjectController* controller_;
    std::array<StagePage*, 6> pages_{};
    CollapsibleSection* notes_ = nullptr;
    QString units_ = QStringLiteral("mm");
    bool refreshing_ = false;
    std::string shownRun_;
    bool shownRunCurrent_ = false;
    std::string shownDesign_;
    bool shownDesignCurrent_ = false;
    int shownCondition_ = 0;
};

}  // namespace lumaforge
