#pragma once

// The visualization workspace of the application (REQ-CHAT-20261128-030, RES-VIS-084..086,
// ADR-000273): one dataset registry, one layer stack, the scene's time and timeline, probes,
// saved presentation states and transitions between them, attached to the main viewport through
// one render::LayerStackRenderer. The Demo Studio drives it through its "layers" action and the
// visualization dock (Part XIX) edits it; both see the same state.
//
// It knows the application's results only through the adapters (coupling/VisualizationAdapters):
// importResults() registers the datasets of the results the application holds - the displayed
// acoustic field, the full-wave run's snapshots, statistics, harmonic field and materials, the
// electromagnetic fields, each wave experiment configuration's three-dimensional statistics,
// snapshots and materials - wrapping their memory.

#include "foundation/Result.h"
#include "render/CameraPath.h"
#include "visualization/Configuration.h"
#include "visualization/Exploration.h"
#include "visualization/VisualizationScene.h"

#include <nlohmann/json.hpp>

#include <QImage>
#include <QObject>
#include <QString>

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class MainWindow;
class ViewportWidget;

namespace resonant::render {
class LayerStackRenderer;
}
namespace resonant::fdtd {
struct FocusResult;
}

class VisualizationWorkspace : public QObject {
    Q_OBJECT
public:
    explicit VisualizationWorkspace(QObject* parent = nullptr);
    ~VisualizationWorkspace() override;

    // Adds the stack renderer to the viewport's renderer (once).
    void attach(ViewportWidget* viewport);
    ViewportWidget* viewport() const { return viewport_; }

    const resonant::visualization::DatasetRegistry& registry() const { return registry_; }
    const resonant::visualization::LayerStack& stack() const { return stack_; }
    void registerField(const std::string& id, std::shared_ptr<const resonant::visualization::FieldDataset> dataset);
    void registerParticles(const std::string& id, std::shared_ptr<const resonant::visualization::ParticleDataset> dataset);
    // The datasets of the application's current results, registered under stable ids
    // ("acoustics/pressure", "full-wave/snapshots", ...); returns the ids registered.
    std::vector<std::string> importResults(MainWindow& window);
    // The datasets of a two-dimensional focusing experiment (RES-META-033) under "<prefix>/": pressure, energy,
    // intensity, material, propagation, gain and tracers, the run without the structure's pressure, energy and
    // intensity ("<prefix>/without/..."), and the intensity downstream of flowFromX ("<prefix>/flow", for streamlines),
    // wrapping the result's memory where it can; returns the ids registered.
    std::vector<std::string> registerFocusing(const std::string& prefix, std::shared_ptr<const resonant::fdtd::FocusResult> result, double flowFromX);

    resonant::Result<std::string> addLayer(resonant::visualization::Layer layer);
    resonant::Status updateLayer(const resonant::visualization::Layer& layer);
    resonant::Status removeLayer(const std::string& id);
    resonant::Status setLayerVisible(const std::string& id, bool visible);
    resonant::Status moveLayer(const std::string& id, int index);
    resonant::Status setTechnique(const std::string& id, resonant::visualization::Technique technique);
    // Replaces the stack with a preset's layers for the datasets given (what it could not show is returned).
    resonant::Result<std::vector<std::string>> applyPreset(const std::string& preset, const std::vector<std::string>& datasets);
    void clearLayers();
    // Why each layer that is not drawn is not drawn (after the last frame).
    std::map<std::string, std::string> problems() const;
    std::vector<std::string> drawnLayers() const;
    // What each drawn layer leaves out to keep within the view's budget (after the last frame): the
    // streamlines' lines and points (REQ-CHAT-20261203-003).
    std::map<std::string, std::vector<std::string>> notices() const;

    // The scene's time (the layers that follow it show the frame at or before it).
    void setTime(double seconds);
    double time() const { return time_; }

    // Every field a visible layer shows, read at a position at the scene's time.
    resonant::visualization::Probe probe(const resonant::Vec3& position) const;
    const std::vector<resonant::Vec3>& probes() const { return probes_; }
    void addProbe(const resonant::Vec3& position);
    void clearProbes();

    // Presentation states: everything a view needs (layers, camera, time, probes) by name.
    resonant::visualization::VisualizationConfiguration capture(const std::string& name) const;
    resonant::Status restore(const resonant::visualization::VisualizationConfiguration& configuration);
    void saveState(const std::string& name);
    resonant::Status restoreState(const std::string& name);
    std::vector<std::string> states() const;
    const resonant::visualization::VisualizationConfiguration* state(const std::string& name) const;
    // A state as a resonant.vis-configuration file, and a file read back as a state (its name, or why not).
    resonant::Status exportState(const std::string& name, const QString& path) const;
    resonant::Result<std::string> importState(const QString& path);
    // What the last restore showed from another result of the same simulation (a rerun).
    const std::vector<std::string>& restoreNotes() const { return restoreNotes_; }
    // Transitions: the layers of the target state at once, the camera along an eased path over
    // `seconds` of playback, advanced deterministically by advanceTransition().
    resonant::Status beginTransition(const std::string& state, double seconds);
    bool transitioning() const { return transition_.has_value(); }
    void advanceTransition(double seconds);
    void finishTransition();

    // The viewport's frame now, and a digest of its pixels (equal frames, equal digests).
    resonant::Result<QImage> screenshot();
    static QString digest(const QImage& image);

    // The Demo Studio's "layers" action: {"op": "import" | "add" | "update" | "remove" |
    // "visible" | "technique" | "move" | "preset" | "clear" | "time" | "probe" | "save-state" |
    // "restore-state" | "transition" | "screenshot", ...}; what it did goes into `result`.
    resonant::Status demoAction(const nlohmann::json& params, nlohmann::json& result, MainWindow& window);

signals:
    void changed();
    // The layers were (re)built for a frame: problems() and notices() are current (queued after the frame).
    void layersBuilt();

private:
    void push();

    ViewportWidget* viewport_ = nullptr;
    resonant::render::LayerStackRenderer* renderer_ = nullptr;
    resonant::visualization::DatasetRegistry registry_;
    resonant::visualization::LayerStack stack_;
    double time_ = 0.0;
    std::vector<resonant::Vec3> probes_;
    std::map<std::string, resonant::visualization::VisualizationConfiguration> states_;
    std::vector<std::string> restoreNotes_;
    struct Transition {
        resonant::render::CameraPath path;
        double at = 0.0;
    };
    std::optional<Transition> transition_;
};
