#pragma once

// The visualization layer stack (REQ-CHAT-20261128-026, RES-VIS-071..073, ADR-000269): what a
// viewport shows, as data - an ordered list of layers, each one technique applied to one
// dataset of a shared registry, with its own visibility, quantity (a named derivation of the
// dataset, never an implicit one), colour scale, opacity, scale, sampling density, thresholds,
// time source and quality. Several layers may reference the same dataset: they show the same
// simulation state, never a copy of it.
//
// The stack is Qt- and OpenGL-free; render::LayerStackRenderer turns it into render layers, and
// it saves and restores as JSON ("resonant.vis-layers", version 1).

#include "foundation/Result.h"
#include "visualization/ColorMap.h"
#include "visualization/FieldDataset.h"
#include "visualization/ParticleDataset.h"

#include <nlohmann/json.hpp>

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace resonant::visualization {

enum class Technique { ColorMap, Contours, FilledContours, Volume, Isosurface, Glyphs, Streamlines, Lic, Particles, TensorGlyphs, Geometry };
std::string_view toString(Technique t);
std::optional<Technique> techniqueFromString(std::string_view text);

// The quantity a layer shows: the dataset itself or one named derivation of it.
struct QuantitySelection {
    std::string derivation = "as-is";  // as-is, magnitude, real, imaginary, phase, instantaneous, component, von-mises, principal, trace, level
    std::string component;             // component: its label
    int index = 0;                     // principal: 0 largest .. 2 smallest
    double phase = 0.0;                // instantaneous: omega t (rad)
    double reference = 1.0;            // level: the reference in the quantity's unit
    bool power = false;                // level: 10 log10 (a power quantity) instead of 20 log10
};

struct Layer {
    std::string id, name;
    bool visible = true;
    Technique technique = Technique::ColorMap;
    std::string dataset;          // the registry id
    QuantitySelection quantity;
    ColorScale scale;
    double opacity = 1.0;
    double glyphScale = 0.0;      // glyph techniques: m per unit; particles: the radius drawn, m (0: automatic)
    int stride = 1;               // sampling density: every stride-th sample
    std::vector<double> levels;   // contours and isosurfaces (empty: automatic)
    std::string timeSource = "shared";  // "shared" (the scene's time) or "fixed"
    double fixedTime = 0.0;
    std::string quality = "normal";     // draft, normal, high: steps, resolution, tessellation
};

// Datasets by id: what every layer reads. The registry holds shared pointers: registering a
// dataset never copies it.
class DatasetRegistry {
public:
    void add(const std::string& id, std::shared_ptr<const FieldDataset> field);
    void add(const std::string& id, std::shared_ptr<const ParticleDataset> particles);
    void remove(const std::string& id);
    std::shared_ptr<const FieldDataset> field(const std::string& id) const;
    std::shared_ptr<const ParticleDataset> particles(const std::string& id) const;
    std::vector<std::string> ids() const;

private:
    std::map<std::string, std::shared_ptr<const FieldDataset>> fields_;
    std::map<std::string, std::shared_ptr<const ParticleDataset>> particles_;
};

// Whether the volume layer (render::VolumeLayer) can draw a dataset, with the reason when it cannot:
// a real scalar at the samples (point association) of a three-dimensional grid. The layer check
// and the volume layer ask this one rule (REQ-CHAT-20261203-002).
Status volumeSource(const FieldDataset& dataset);

class LayerStack {
public:
    // Layers draw in this order (first below).
    const std::vector<Layer>& layers() const { return layers_; }
    Result<std::string> add(Layer layer);  // returns the id (made unique)
    Status update(const Layer& layer);
    Status remove(const std::string& id);
    Status move(const std::string& id, int newIndex);
    Status setVisible(const std::string& id, bool visible);
    const Layer* find(const std::string& id) const;

    // A layer checked against the registry: the dataset exists, the technique fits its kind,
    // rank and geometry, the quantity selection is defined for it. A volume or an isosurface asks
    // the same rule as what draws it (volumeSource, isosurfaceSource), so what the check accepts
    // is drawn and what it refuses is refused for the reason the drawing would give.
    Status check(const Layer& layer, const DatasetRegistry& registry) const;
    // The dataset a layer shows: the registry's, or the named derivation of it.
    Result<std::shared_ptr<const FieldDataset>> resolve(const Layer& layer, const DatasetRegistry& registry) const;

    nlohmann::json toJson() const;
    static Result<LayerStack> fromJson(const nlohmann::json& value);

private:
    std::vector<Layer> layers_;
};

nlohmann::json toJson(const Layer& layer);
Result<Layer> layerFromJson(const nlohmann::json& value);
nlohmann::json toJson(const ColorScale& scale);
Result<ColorScale> colorScaleFromJson(const nlohmann::json& value);

}  // namespace resonant::visualization
