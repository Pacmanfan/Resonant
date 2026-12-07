// The Advanced Workspace (REQ-CHAT-20261206-029; prompt §25.2, RES-LUMA-026, RES-LUMA-038): a
// separate window for what the guided steps keep out of the way, on the open diffractive design.
// Tabs:
//   Parameters         every parameter of the design as it is kept, editable, applied through
//                      diffractive.set (refused with the reason);
//   Element            the element plane: the light arriving, the phase, the amplitude, the light
//                      leaving and the relief (diffractive.element);
//   Frequencies        the angular spectrum of the light leaving the element, its cut, the strongest
//                      directions (diffractive.spectrum);
//   Propagation        the propagation with the numerical controls chosen (method, padding, largest
//                      grid, accepting an unreliable result) or into a lens's focal plane, with the
//                      engine's checks (diffractive.propagate);
//   Focal region       the irradiance along the axis and in the x-z plane (diffractive.focalRegion);
//   Material           the material's n and k from the engine's catalogue (materials.dispersion);
//   Fabrication limits the relief against the chosen process (fabrication.feasibility);
//   Optimization       the inverse design's algorithm, iterations, cells, start and seed, designed
//                      again and validated (as the designer's step 5), with its convergence;
//   Measurements       the Laboratory's measured figures of this design's experiments.
//
// Every calculation is the model's operation on a copy of the design, in the background; the
// window draws what it returns. Nothing in it computes optics of its own.
#pragma once

#include <QString>
#include <QWidget>

#include <nlohmann/json.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace Ui {
class AdvancedWorkspace;
}
namespace resonant::compute {
class ThreadPool;
}
namespace resonant::fabrication {
struct MicroRelief;
}

class QLayout;
class QTextBrowser;

namespace lumaforge {

class BackgroundTask;
class DemoViewWidget;
class LumaProjectController;
class OpticalSceneView;

class AdvancedWorkspace : public QWidget {
    Q_OBJECT

public:
    explicit AdvancedWorkspace(LumaProjectController* controller, QWidget* parent = nullptr);
    ~AdvancedWorkspace() override;

    Ui::AdvancedWorkspace& ui() { return *ui_; }

    // Reads the open design again.
    void refresh();
    // The design shown (null when the project has none).
    const nlohmann::json& design() const { return design_; }

    // Parameters: a parameter's shown value (by its path, "conditions.wavelength"), and applying them.
    bool setParameter(const QString& path, const QString& value);
    bool applyParameters();

    // The analyses, each in the background.
    bool computeElement();
    bool computeSpectrum();
    bool propagate();
    bool computeFocalRegion();
    bool showMaterial(const QString& material = {});
    bool checkFeasibility();
    // The inverse design with the settings shown, then validated; applied to the design.
    bool designAgain();

    bool running() const;
    bool waitForResult(int milliseconds);
    QString lastError() const { return lastError_; }
    const nlohmann::json& lastResult() const { return lastResult_; }
    // The pictures a tab shows ("element", "spectrum", "propagation", "focal", "material", "optimization").
    std::vector<DemoViewWidget*> views(const QString& tab) const;
    // The relief in 3D (the Element tab), and the factor its heights are drawn with.
    OpticalSceneView* reliefView() const { return relief3d_; }
    double reliefExaggeration() const { return exaggeration_; }

signals:
    void fabricationRequested();
    void laboratoryRequested();

private:
    using Done = std::function<void(const nlohmann::json&)>;
    using Work = std::function<std::string(nlohmann::json& out, resonant::compute::ThreadPool* pool)>;
    bool start(const QString& name, Work work, Done done);
    bool analysis(const std::string& operation, nlohmann::json arguments, Done done);
    void fail(const QString& message);
    void fillParameters();
    void fillOptimization();
    void fillMeasured();
    void showViews(const QString& tab, QLayout* layout, const nlohmann::json& views, int columns = 0);
    void updateEnabled();

    LumaProjectController* controller_;
    std::unique_ptr<Ui::AdvancedWorkspace> ui_;
    BackgroundTask* task_;
    nlohmann::json design_;
    nlohmann::json lastResult_;
    std::shared_ptr<nlohmann::json> pendingOut_;
    Done pendingDone_;
    std::uint64_t basedOn_ = 0;
    std::vector<std::pair<QString, DemoViewWidget*>> views_;
    OpticalSceneView* relief3d_ = nullptr;
    double exaggeration_ = 0.0;
    QString lastError_;
    bool loading_ = false;
};

}  // namespace lumaforge
