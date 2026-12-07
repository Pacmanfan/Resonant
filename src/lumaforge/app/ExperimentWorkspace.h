// The experiment workspace (REQ-CHAT-20261206-019, RES-LUMA-020): a secondary window for the
// advanced user, opened from Design > Experiment Workspace. It runs the studies of the designed
// optic (LumaStudies) in the background through the project controller and shows them:
//   Sweep          one parameter over a range, a table and the pictures side by side
//   Robustness     every small change of the light, placement, manufacture and material
//   Colour         the picture at three wavelengths and under white light
//   Light models   the propagation models (geometric now, wave optics declared) and the
//                  diffraction estimate for the project
//   Kept studies   the studies kept in the project's history
// Nothing here changes the design; "Keep in the project" saves a study's numbers with it.
#pragma once

#include <QString>
#include <QWidget>

#include <memory>

namespace Ui {
class ExperimentWorkspace;
}

namespace lumaforge {

class LumaProjectController;

class ExperimentWorkspace : public QWidget {
    Q_OBJECT
public:
    explicit ExperimentWorkspace(LumaProjectController* controller, QWidget* parent = nullptr);
    ~ExperimentWorkspace() override;

    Ui::ExperimentWorkspace& ui() { return *ui_; }
    // Shows the project's parameters, designs and kept studies.
    void refresh();
    // Starts the tab's study (sweep | robustness | colour) with the window's settings.
    bool runStudy(const QString& kind);

private:
    void showSweep();
    void showRobustness();
    void showColour();
    void showModels();
    void showHistory();
    void refreshParameter();
    QString currentKind() const;

    std::unique_ptr<Ui::ExperimentWorkspace> ui_;
    LumaProjectController* controller_;
    std::string shownProject_;
};

}  // namespace lumaforge
