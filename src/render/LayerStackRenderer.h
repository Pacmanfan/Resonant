// The visualization layer stack drawn (REQ-CHAT-20261128-026, RES-VIS-073, ADR-000269): one render
// layer, added to the renderer once, that turns a visualization::LayerStack and its registry
// into the technique layers - colour maps and filled contours (ScalarFieldLayer), contour
// lines, streamlines and outlines (LineLayer), volumes (VolumeLayer), isosurfaces (MeshLayer),
// glyphs (GlyphLayer), LIC (ScalarFieldLayer over the LIC texture), particles (ParticleLayer)
// and tensor glyphs (TensorGlyphLayer) - and draws the visible ones in the stack's order.
//
// A layer is rebuilt only when its description, its dataset or the frame it shows changes; the
// datasets are the registry's (never copied); a layer that does not fit its data is not drawn
// and its reason is kept (problems()). The time is the scene's (setTime) for layers that follow
// it, the layer's own for layers fixed in time: the frame at or before that time. The layers are drawn
// a hair in front of what lies in the same place (a panel's own display of the same result), never in
// front of a real object.
#pragma once

#include "RenderLayer.h"

#include "foundation/Result.h"
#include "visualization/Performance.h"
#include "visualization/VisualizationScene.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace resonant::render {

class LayerStackRenderer final : public RenderLayer {
public:
    LayerStackRenderer();
    ~LayerStackRenderer() override;

    // The stack and the registry it reads (both copied by value: the registry holds pointers).
    void setScene(const visualization::LayerStack& stack, const visualization::DatasetRegistry& registry);
    void setTime(double seconds);
    double time() const { return time_; }

    // Why a layer is not drawn, by layer id (empty: every visible layer is drawn).
    const std::map<std::string, std::string>& problems() const { return problems_; }
    // The layers built (visible and fitting their data), in drawing order.
    std::vector<std::string> drawnLayers() const;
    // How many times each layer was (re)built - a scale or visibility change rebuilds nothing.
    int builds(const std::string& id) const;
    // The legend notes of a drawn layer (length scales, decimations, refusals) as built.
    std::vector<std::string> notes(const std::string& id) const;
    // What drawn layers leave out to keep within the budget (streamlines: the lines and points), by
    // layer id - the notices the diagnostics show (RES-VIS-079, REQ-CHAT-20261203-003).
    std::map<std::string, std::vector<std::string>> notices() const;
    // The view's budget (streamline lines and points); a change rebuilds the layers it bounds.
    void setBudget(const visualization::Budget& budget);
    const visualization::Budget& budget() const { return budget_; }
    // Called after the layers were (re)built (problems and notices are then current); on the render
    // thread, inside the frame: the receiver queues what it does.
    void setBuiltCallback(std::function<void()> callback) { builtCallback_ = std::move(callback); }

    bool initialize(QOpenGLFunctions_4_5_Core& gl, ShaderLibrary& shaders) override;
    void draw(const RenderContext& context) override;
    void shutdown() override;

private:
    struct Built;
    void sync();
    Status build(const visualization::Layer& layer, Built& built);

    QOpenGLFunctions_4_5_Core* gl_ = nullptr;
    ShaderLibrary* shaders_ = nullptr;
    visualization::LayerStack stack_;
    visualization::DatasetRegistry registry_;
    double time_ = 0.0;
    bool dirty_ = true;
    std::map<std::string, std::unique_ptr<Built>> built_;
    std::map<std::string, std::string> problems_;
    std::map<std::string, int> builds_;
    visualization::Budget budget_;
    std::function<void()> builtCallback_;
};

}  // namespace resonant::render
