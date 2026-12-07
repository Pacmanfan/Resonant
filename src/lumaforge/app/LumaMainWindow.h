// LumaForge's main window (REQ-CHAT-20261206-013, RES-LUMA-002, RES-LUMA-007, RES-LUMA-008):
// the home screen, the example library and the design workspace as pages, the menus, the
// project management (new, open, save, save as, duplicate, close, recent projects), the
// preferences and the guide.
#pragma once

#include "DocumentationWindow.h"
#include "LumaPreferences.h"

#include <QMainWindow>
#include <QMessageBox>
#include <QPointer>

#include <functional>
#include <memory>

namespace Ui {
class LumaMainWindow;
}

namespace lumaforge {

class DesignWorkspace;
class ExampleGallery;
class HomeScreen;
class LumaProjectController;
class SceneWindow;
class ExperimentWorkspace;
class DemoStudioWindow;

class LumaMainWindow : public QMainWindow {
    Q_OBJECT
public:
    enum class Page { Home, Examples, Workspace };

    explicit LumaMainWindow(QWidget* parent = nullptr);
    ~LumaMainWindow() override;

    LumaProjectController& controller() { return *controller_; }
    HomeScreen* home() const { return home_; }
    ExampleGallery* gallery() const { return gallery_; }
    DesignWorkspace* workspace() const { return workspace_; }
    Page page() const;
    void showPage(Page page);

    // The user actions, also reachable from the menus and the pages.
    bool newDesign();
    bool openProject(const QString& path);   // asks to save the open project's changes first
    bool openExample(const QString& id);
    bool save();
    bool saveAs(bool folder = false);
    bool closeDesign();                      // false when the user cancels
    void showPreferences();
    void showGuide(const QString& document = {});
    void showAbout();

    const LumaPreferences& preferences() const { return preferences_; }
    void applyPreferences(const LumaPreferences& preferences);
    DocumentationWindow* guideWindow() const { return guide_; }
    // The optical setup in 3D (Design > Optical Setup in 3D).
    void showScene();
    SceneWindow* sceneWindow() const;
    // The experiment workspace (Design > Experiment Workspace): studies of the designed optic.
    void showExperiments();
    ExperimentWorkspace* experimentWorkspace() const;
    // The Demo Studio (Help > Demo Studio, the home screen): the demonstrations of computational
    // optical design (REQ-CHAT-20261206-022).
    void showDemoStudio();
    DemoStudioWindow* demoStudio() const;

    // Dialog answers, replaced by the tests (interactive dialogs otherwise).
    std::function<QString()> chooseOpenPath;
    std::function<QString(bool folder)> chooseSavePath;
    std::function<QMessageBox::StandardButton()> askToSave;
    std::function<QString(const QString& current)> askName;
    // false: failures go to the status bar and lastError only, never a modal box (tests, automation).
    void setInteractive(bool interactive) { interactive_ = interactive; }
    QString lastError() const { return lastError_; }

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    bool maybeSave();
    void reportError(const QString& message);
    void refreshTitle();
    void refreshRecent();
    void refreshActions();
    void rememberPath(const QString& path);

    std::unique_ptr<Ui::LumaMainWindow> ui_;
    LumaProjectController* controller_;
    HomeScreen* home_;
    ExampleGallery* gallery_;
    DesignWorkspace* workspace_;
    QPointer<DocumentationWindow> guide_;
    QPointer<SceneWindow> scene_;
    QPointer<ExperimentWorkspace> experiments_;
    QPointer<DemoStudioWindow> demoStudio_;
    LumaPreferences preferences_;
    bool interactive_ = true;
    QString lastError_;
};

}  // namespace lumaforge
