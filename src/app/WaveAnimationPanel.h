// The panel of the animated wave experiment (RES-LWE-008): calculation with a
// plan, progress and cancel; playback (play, pause, restart, step, speed,
// time); the three presentation modes; the quantity shown; the configuration
// or both side by side; the material's opacity, the cut-away and the
// cross-section; the experiment's physical parameters (which make results
// stale); an inspection point; and what was measured.
#pragma once

#include <QWidget>

#include <memory>

namespace Ui {
class WaveAnimationPanel;
}
class WaveAnimationController;

class WaveAnimationPanel : public QWidget {
    Q_OBJECT
public:
    explicit WaveAnimationPanel(QWidget* parent = nullptr);
    ~WaveAnimationPanel() override;

    void setController(WaveAnimationController* controller);
    // The measured table as shown (for tests and the export).
    QString metricsText() const;
    QString statusText() const;

signals:
    // The user asked for the Demo Studio demonstration of this experiment.
    void demonstrationRequested();

private:
    void refresh();
    void refreshFrame();

    std::unique_ptr<Ui::WaveAnimationPanel> ui_;
    WaveAnimationController* controller_ = nullptr;
    bool updating_ = false;
};
