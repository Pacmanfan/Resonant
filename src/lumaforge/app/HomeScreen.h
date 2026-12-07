// LumaForge's welcome screen (REQ-CHAT-20261206-013, RES-LUMA-007): start a new design, open an
// example, open a project, learn how it works, and the recent projects.
#pragma once

#include <QStringList>
#include <QWidget>

#include <memory>

namespace Ui {
class HomeScreen;
}

namespace lumaforge {

class HomeScreen : public QWidget {
    Q_OBJECT
public:
    explicit HomeScreen(QWidget* parent = nullptr);
    ~HomeScreen() override;

    // Lists the recent projects; a project whose file no longer exists is shown as missing.
    void setRecentProjects(const QStringList& paths);
    Ui::HomeScreen& ui() { return *ui_; }

    // The experiment choice opens the Laboratory (REQ-CHAT-20261206-028): always offered; its
    // tooltip says whether a project is open to keep the experiments in.
    void setDesignOpen(bool projectOpen);

signals:
    void newDesignRequested();
    void diffractiveRequested();
    void hologramRequested();
    void hybridRequested();
    void experimentRequested();
    void playgroundRequested();
    void examplesRequested();
    void openRequested();
    void learnRequested();
    void demoStudioRequested();
    void recentRequested(const QString& path);
    void clearRecentRequested();

private:
    std::unique_ptr<Ui::HomeScreen> ui_;
};

}  // namespace lumaforge
