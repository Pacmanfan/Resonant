// The optical setup window: the 3D view of the project's scene and its parts, with the ray
// paths of the newest simulation while it is current (REQ-CHAT-20261206-014, RES-LUMA-013).
#pragma once

#include <QWidget>

#include <memory>

namespace Ui {
class SceneWindow;
}

namespace lumaforge {

class LumaProjectController;
class OpticalSceneView;

class SceneWindow : public QWidget {
    Q_OBJECT
public:
    explicit SceneWindow(LumaProjectController* controller, QWidget* parent = nullptr);
    ~SceneWindow() override;

    OpticalSceneView* view() const;
    Ui::SceneWindow& ui() { return *ui_; }
    // Rebuilds the view and the details from the project.
    void refresh(bool frame = false);

private:
    std::unique_ptr<Ui::SceneWindow> ui_;
    LumaProjectController* controller_;
    std::string shownProject_;
};

}  // namespace lumaforge
