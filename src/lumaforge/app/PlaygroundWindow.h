// The Optical Playground window (REQ-CHAT-20261206-023, RES-LUMA-035): an interactive bench,
// opened from the home screen, Help > Optical Playground and the diffractive workspace. Left, the
// controls: a beginner preset, the light model (wave, geometric or hybrid: rays and waves coupled),
// the structure (element, period, orientation, the zone plate's focal distance, phase depth,
// material), the light (a laser's wavelength, or a broadband light and its size; illumination
// angle; coherence), where you look (screen
// distance, observation angle) and, folded, the design wavelength and the lit area. Right, what
// the engine computed: the views with their method and scale, the summary and the model.
//
// Every change recomputes through the model's computePlayground (Playground.h), the same as the
// automation operation playground.compute: a preview on a coarser grid first, then the full
// calculation, both in the background; a change while computing restarts from the preview.
#pragma once

#include "Playground.h"

#include <QString>
#include <QWidget>

#include <memory>
#include <optional>
#include <vector>

class QLabel;
class QTimer;

namespace Ui {
class PlaygroundWindow;
}

namespace lumaforge {

class BackgroundTask;
class CollapsibleSection;
class DemoViewWidget;
class OpticalSceneView;

class PlaygroundWindow : public QWidget {
    Q_OBJECT
public:
    explicit PlaygroundWindow(QWidget* parent = nullptr);
    ~PlaygroundWindow() override;

    Ui::PlaygroundWindow& ui() { return *ui_; }
    const PlaygroundSettings& settings() const { return settings_; }
    // Shows these settings in the controls and recomputes.
    void setSettings(const PlaygroundSettings& settings);
    bool applyPreset(const QString& id);
    // Recomputes now (a preview, then the full calculation).
    void recompute();
    bool computing() const;
    // Waits until the full calculation of the current settings is shown (false on timeout).
    bool waitForResult(int milliseconds);
    // The shown result (a preview until the full one arrives); null before one or after a failure.
    const PlaygroundResult* result() const { return result_ ? &*result_ : nullptr; }
    QString lastError() const { return lastError_; }
    std::vector<DemoViewWidget*> viewWidgets() const { return views_; }
    // The structure's surface in 3D (REQ-CHAT-20261206-029): drawn from the relief view the
    // result shows, its heights scaled as its caption states; empty without a relief.
    OpticalSceneView* surfaceView() const { return surface_; }
    double surfaceExaggeration() const { return exaggeration_; }

private:
    void showSettings();
    void readControls();
    void start(bool preview);
    void showResult();
    void onFinished(bool ok, const QString& message);

    std::unique_ptr<Ui::PlaygroundWindow> ui_;
    BackgroundTask* task_;
    QTimer* debounce_;
    CollapsibleSection* advanced_;
    CollapsibleSection* model_;
    QWidget* surfacePanel_ = nullptr;
    OpticalSceneView* surface_ = nullptr;
    QLabel* surfaceCaption_ = nullptr;
    double exaggeration_ = 0.0;
    PlaygroundSettings settings_;
    std::uint64_t generation_ = 0;   // the settings' version
    std::uint64_t running_ = 0;      // the version being computed
    bool runningPreview_ = false;
    bool fullShown_ = false;
    bool loading_ = false;
    std::shared_ptr<std::optional<resonant::Result<PlaygroundResult>>> pending_;
    std::optional<PlaygroundResult> result_;
    std::vector<DemoViewWidget*> views_;
    QString lastError_;
};

}  // namespace lumaforge
