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

    // The experiment choice studies the open refractive or reflective design (the studies of
    // REQ-CHAT-20261206-019): enabled only while one is open.
    void setDesignOpen(bool freeformDesignOpen);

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
