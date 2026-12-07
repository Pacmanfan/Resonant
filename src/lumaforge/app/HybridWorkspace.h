// The Hybrid Optical Assembly workspace (REQ-CHAT-20261206-026, RES-LUMA-029, prompt §9): the page of a
// hybrid project. Left, the assembly: the light (a laser or a broadband source), its components in
// order along the axis (one diffractive plate and conventional lenses, each with its geometry,
// material, position, orientation and optical properties), the screen, and how it is simulated
// (the route the engine's hybrid coordinator takes, or why it cannot). Right, what the engine
// computed (HybridBench.h's simulateHybrid, the same as the automation operation hybrid.simulate):
// the screen and the plate's light, each order's spot against the paraxial prediction, each
// component's model and fabrication requirements, and the couplings' statements and limits.
//
// Every change is written to the open project (hybrid.set); the simulation runs in the background.
#pragma once

#include "HybridBench.h"

#include <QString>
#include <QWidget>

#include <memory>
#include <optional>
#include <vector>

namespace Ui {
class HybridWorkspace;
}

namespace lumaforge {

class BackgroundTask;
class CollapsibleSection;
class DemoViewWidget;
class LumaProjectController;

class HybridWorkspace : public QWidget {
    Q_OBJECT
public:
    explicit HybridWorkspace(LumaProjectController* controller, QWidget* parent = nullptr);
    ~HybridWorkspace() override;

    Ui::HybridWorkspace& ui() { return *ui_; }
    const HybridAssembly& assembly() const { return assembly_; }
    // Reads the open project's assembly (when it changed elsewhere, or another project opened).
    void refresh();
    // Replaces the assembly (validated; written to the project) and shows it.
    bool setAssembly(const HybridAssembly& assembly);
    bool selectComponent(int index);
    bool addLens();
    bool removeSelected();
    // Simulates the shown assembly in the background (false when it cannot start).
    bool simulate();
    bool simulating() const;
    bool waitForSimulation(int milliseconds);
    const HybridSimulation* result() const { return result_ ? &*result_ : nullptr; }
    QString lastError() const { return lastError_; }
    std::vector<DemoViewWidget*> viewWidgets() const { return views_; }

signals:
    void homeRequested();
    void saveRequested();

private:
    void populate();
    void showAssembly();
    void showComponent();
    void readControls();
    void showRoute();
    void showResult();
    void store();

    LumaProjectController* controller_;
    std::unique_ptr<Ui::HybridWorkspace> ui_;
    BackgroundTask* task_;
    CollapsibleSection* model_;
    HybridAssembly assembly_;
    int selected_ = 0;
    bool loading_ = false;
    std::string shownProject_;
    std::shared_ptr<std::optional<resonant::Result<HybridSimulation>>> pending_;
    std::optional<HybridSimulation> result_;
    std::vector<DemoViewWidget*> views_;
    QString lastError_;
};

}  // namespace lumaforge
