#include "visualization/VisualizationScene.h"

#include "visualization/DerivedQuantities.h"
#include "visualization/Isosurfaces.h"

#include <algorithm>
#include <array>

namespace resonant::visualization {

using nlohmann::json;

namespace {

constexpr std::array<std::pair<Technique, std::string_view>, 11> kTechniques{{{Technique::ColorMap, "color-map"},
                                                                             {Technique::Contours, "contours"},
                                                                             {Technique::FilledContours, "filled-contours"},
                                                                             {Technique::Volume, "volume"},
                                                                             {Technique::Isosurface, "isosurface"},
                                                                             {Technique::Glyphs, "glyphs"},
                                                                             {Technique::Streamlines, "streamlines"},
                                                                             {Technique::Lic, "lic"},
                                                                             {Technique::Particles, "particles"},
                                                                             {Technique::TensorGlyphs, "tensor-glyphs"},
                                                                             {Technique::Geometry, "geometry"}}};

}  // namespace

std::string_view toString(Technique t)
{
    for (const auto& [k, name] : kTechniques)
        if (k == t)
            return name;
    return "color-map";
}

std::optional<Technique> techniqueFromString(std::string_view text)
{
    for (const auto& [k, name] : kTechniques)
        if (name == text)
            return k;
    return std::nullopt;
}

// --- registry ------------------------------------------------------------------------------------

void DatasetRegistry::add(const std::string& id, std::shared_ptr<const FieldDataset> field)
{
    particles_.erase(id);
    fields_[id] = std::move(field);
}

void DatasetRegistry::add(const std::string& id, std::shared_ptr<const ParticleDataset> particles)
{
    fields_.erase(id);
    particles_[id] = std::move(particles);
}

void DatasetRegistry::remove(const std::string& id)
{
    fields_.erase(id);
    particles_.erase(id);
}

std::shared_ptr<const FieldDataset> DatasetRegistry::field(const std::string& id) const
{
    auto it = fields_.find(id);
    return it == fields_.end() ? nullptr : it->second;
}

std::shared_ptr<const ParticleDataset> DatasetRegistry::particles(const std::string& id) const
{
    auto it = particles_.find(id);
    return it == particles_.end() ? nullptr : it->second;
}

std::vector<std::string> DatasetRegistry::ids() const
{
    std::vector<std::string> out;
    for (const auto& [id, d] : fields_)
        out.push_back(id);
    for (const auto& [id, d] : particles_)
        out.push_back(id);
    return out;
}

// --- stack -----------------------------------------------------------------------------------------

Result<std::string> LayerStack::add(Layer layer)
{
    if (layer.dataset.empty() && layer.technique != Technique::Geometry)
        return Result<std::string>::failure("a layer names the dataset it shows");
    std::string base = layer.id.empty() ? std::string(toString(layer.technique)) : layer.id;
    std::string id = base;
    for (int k = 2; find(id); ++k)
        id = base + "-" + std::to_string(k);
    layer.id = id;
    if (layer.name.empty())
        layer.name = std::string(toString(layer.technique)) + " of " + layer.dataset;
    layers_.push_back(std::move(layer));
    return id;
}

Status LayerStack::update(const Layer& layer)
{
    for (Layer& l : layers_)
        if (l.id == layer.id) {
            l = layer;
            return Status::success();
        }
    return Status::failure("no layer '" + layer.id + "'");
}

Status LayerStack::remove(const std::string& id)
{
    const auto it = std::find_if(layers_.begin(), layers_.end(), [&](const Layer& l) { return l.id == id; });
    if (it == layers_.end())
        return Status::failure("no layer '" + id + "'");
    layers_.erase(it);
    return Status::success();
}

Status LayerStack::move(const std::string& id, int newIndex)
{
    const auto it = std::find_if(layers_.begin(), layers_.end(), [&](const Layer& l) { return l.id == id; });
    if (it == layers_.end())
        return Status::failure("no layer '" + id + "'");
    if (newIndex < 0 || newIndex >= static_cast<int>(layers_.size()))
        return Status::failure("index " + std::to_string(newIndex) + " is outside the stack");
    Layer l = *it;
    layers_.erase(it);
    layers_.insert(layers_.begin() + newIndex, std::move(l));
    return Status::success();
}

Status LayerStack::setVisible(const std::string& id, bool visible)
{
    for (Layer& l : layers_)
        if (l.id == id) {
            l.visible = visible;
            return Status::success();
        }
    return Status::failure("no layer '" + id + "'");
}

const Layer* LayerStack::find(const std::string& id) const
{
    for (const Layer& l : layers_)
        if (l.id == id)
            return &l;
    return nullptr;
}

Result<std::shared_ptr<const FieldDataset>> LayerStack::resolve(const Layer& layer, const DatasetRegistry& registry) const
{
    using R = Result<std::shared_ptr<const FieldDataset>>;
    auto d = registry.field(layer.dataset);
    if (!d)
        return R::failure("the registry has no field '" + layer.dataset + "'");
    const QuantitySelection& q = layer.quantity;
    Result<FieldDataset> derived = FieldDataset();
    if (q.derivation == "as-is")
        return d;
    if (q.derivation == "magnitude")
        derived = magnitude(*d);
    else if (q.derivation == "real")
        derived = realPart(*d);
    else if (q.derivation == "imaginary")
        derived = imaginaryPart(*d);
    else if (q.derivation == "phase")
        derived = phase(*d);
    else if (q.derivation == "instantaneous")
        derived = instantaneous(*d, q.phase);
    else if (q.derivation == "component")
        derived = component(*d, q.component);
    else if (q.derivation == "von-mises")
        derived = vonMises(*d);
    else if (q.derivation == "principal")
        derived = principalValue(*d, q.index);
    else if (q.derivation == "trace")
        derived = trace(*d);
    else if (q.derivation == "level")
        derived = decibels(*d, q.reference, q.power ? LevelKind::Power : LevelKind::RootPower);
    else
        return R::failure("unknown quantity selection '" + q.derivation + "'");
    if (!derived)
        return R::failure(derived.message());
    return std::shared_ptr<const FieldDataset>(std::make_shared<const FieldDataset>(derived.take()));
}

Status volumeSource(const FieldDataset& d)
{
    if (!d.geometry)
        return Status::failure("the dataset has no geometry");
    if (d.layout.rank != 0 || d.complex)
        return Status::failure("a volume shows a real scalar: derive one first (a magnitude, a component, a level)");
    if (d.geometry->kind != GeometryKind::Grid || d.geometry->grid.dimension() != 3)
        return Status::failure("a volume needs a three-dimensional grid");
    if (d.association != Association::Point)
        return Status::failure("the volume layer draws values at the grid's samples (point association)");
    return Status::success();
}

Status LayerStack::check(const Layer& layer, const DatasetRegistry& registry) const
{
    if (layer.technique == Technique::Geometry)
        return Status::success();
    if (layer.technique == Technique::Particles)
        return registry.particles(layer.dataset) ? Status::success() : Status::failure("the registry has no particles '" + layer.dataset + "'");
    auto shown = resolve(layer, registry);
    if (!shown)
        return Status::failure(shown.message());
    const FieldDataset& d = *shown.value();
    const int rank = d.layout.rank;
    const bool grid = d.geometry->kind == GeometryKind::Grid;
    const int dim = d.geometry->domainDimension();
    switch (layer.technique) {
    case Technique::ColorMap:
    case Technique::Contours:
    case Technique::FilledContours:
        // A colour map of complex phasors as they are draws phase and magnitude together (RES-VIS-042).
        if (rank != 0 || (d.complex && !(layer.technique == Technique::ColorMap && layer.quantity.derivation == "as-is")))
            return Status::failure("a colour map or contours show a real scalar (or, a colour map, complex phasors as phase and magnitude): choose a "
                                   "quantity (magnitude, a component, a phase, a level)");
        if (grid && dim != 2)
            return Status::failure("on a grid, colour maps and contours are drawn on a plane (a slice of a volume)");
        break;
    case Technique::Volume:
        // The rule the volume layer itself applies (REQ-CHAT-20261203-002).
        if (Status s = volumeSource(d); !s)
            return s;
        break;
    case Technique::Isosurface:
        // The extraction's own rule: a per-cell statistic (nearest-sample) has no level set to draw,
        // and the check says so instead of accepting a layer that then draws nothing (REQ-CHAT-20261203-002).
        if (Status s = isosurfaceSource(d); !s)
            return s;
        break;
    case Technique::Glyphs:
    case Technique::Streamlines:
    case Technique::Lic:
        if (rank != 1 || d.complex)
            return Status::failure("glyphs, streamlines and LIC show a real vector field (choose an instant of phasors)");
        if (layer.technique == Technique::Lic && (!grid || dim != 2))
            return Status::failure("LIC is drawn on a planar grid");
        break;
    case Technique::TensorGlyphs:
        if (rank != 2 || !d.layout.symmetric || d.complex)
            return Status::failure("tensor glyphs show a real symmetric tensor");
        break;
    case Technique::Particles:
    case Technique::Geometry: break;
    }
    if (layer.stride < 1 || !(layer.opacity >= 0.0 && layer.opacity <= 1.0))
        return Status::failure("a stride of at least 1 and an opacity of 0 to 1");
    if (layer.timeSource != "shared" && layer.timeSource != "fixed")
        return Status::failure("the time source is 'shared' or 'fixed'");
    if (layer.quality != "draft" && layer.quality != "normal" && layer.quality != "high")
        return Status::failure("the quality is draft, normal or high");
    return layer.scale.validate();
}

json toJson(const ColorScale& s)
{
    json j = {{"colorMap", s.colorMap}, {"scaling", std::string(toString(s.scaling))}, {"automaticRange", s.automaticRange}, {"minimum", s.minimum},
              {"maximum", s.maximum},   {"bands", s.bands},                            {"opacity", s.opacity}};
    if (s.below)
        j["below"] = *s.below;
    if (s.above)
        j["above"] = *s.above;
    return j;
}

Result<ColorScale> colorScaleFromJson(const json& v)
{
    try {
        ColorScale s;
        s.colorMap = v.value("colorMap", std::string("viridis"));
        const auto scaling = scalingFromString(v.value("scaling", std::string("linear")));
        if (!scaling)
            return Result<ColorScale>::failure("unknown scaling");
        s.scaling = *scaling;
        s.automaticRange = v.value("automaticRange", true);
        s.minimum = v.value("minimum", 0.0);
        s.maximum = v.value("maximum", 1.0);
        s.bands = v.value("bands", 0);
        s.opacity = v.value("opacity", 1.0);
        if (v.contains("below"))
            s.below = v.at("below").get<double>();
        if (v.contains("above"))
            s.above = v.at("above").get<double>();
        if (Status st = s.validate(); !st)
            return Result<ColorScale>::failure(st.message());
        return s;
    } catch (const std::exception& e) {
        return Result<ColorScale>::failure(std::string("not a colour scale: ") + e.what());
    }
}

json toJson(const Layer& l)
{
    return {{"id", l.id},
            {"name", l.name},
            {"visible", l.visible},
            {"technique", std::string(toString(l.technique))},
            {"dataset", l.dataset},
            {"quantity",
             {{"derivation", l.quantity.derivation},
              {"component", l.quantity.component},
              {"index", l.quantity.index},
              {"phase", l.quantity.phase},
              {"reference", l.quantity.reference},
              {"power", l.quantity.power}}},
            {"scale", toJson(l.scale)},
            {"opacity", l.opacity},
            {"glyphScale", l.glyphScale},
            {"stride", l.stride},
            {"levels", l.levels},
            {"timeSource", l.timeSource},
            {"fixedTime", l.fixedTime},
            {"quality", l.quality}};
}

Result<Layer> layerFromJson(const json& v)
{
    try {
        Layer l;
        l.id = v.at("id").get<std::string>();
        l.name = v.value("name", l.id);
        l.visible = v.value("visible", true);
        const auto t = techniqueFromString(v.at("technique").get<std::string>());
        if (!t)
            return Result<Layer>::failure("unknown technique '" + v.at("technique").get<std::string>() + "'");
        l.technique = *t;
        l.dataset = v.value("dataset", std::string());
        if (v.contains("quantity")) {
            const json q = v.at("quantity");
            l.quantity.derivation = q.value("derivation", std::string("as-is"));
            l.quantity.component = q.value("component", std::string());
            l.quantity.index = q.value("index", 0);
            l.quantity.phase = q.value("phase", 0.0);
            l.quantity.reference = q.value("reference", 1.0);
            l.quantity.power = q.value("power", false);
        }
        if (v.contains("scale")) {
            auto s = colorScaleFromJson(v.at("scale"));
            if (!s)
                return Result<Layer>::failure(s.message());
            l.scale = s.value();
        }
        l.opacity = v.value("opacity", 1.0);
        l.glyphScale = v.value("glyphScale", 0.0);
        l.stride = v.value("stride", 1);
        l.levels = v.value("levels", std::vector<double>{});
        l.timeSource = v.value("timeSource", std::string("shared"));
        l.fixedTime = v.value("fixedTime", 0.0);
        l.quality = v.value("quality", std::string("normal"));
        return l;
    } catch (const std::exception& e) {
        return Result<Layer>::failure(std::string("not a layer: ") + e.what());
    }
}

json LayerStack::toJson() const
{
    json layers = json::array();
    for (const Layer& l : layers_)
        layers.push_back(visualization::toJson(l));
    return {{"format", "resonant.vis-layers"}, {"version", 1}, {"layers", layers}};
}

Result<LayerStack> LayerStack::fromJson(const json& v)
{
    if (v.value("format", std::string()) != "resonant.vis-layers")
        return Result<LayerStack>::failure("not a resonant.vis-layers document");
    if (v.value("version", 0) != 1)
        return Result<LayerStack>::failure("layer stack version " + std::to_string(v.value("version", 0)) + " is not supported");
    LayerStack s;
    for (const json& l : v.value("layers", json::array())) {
        auto layer = layerFromJson(l);
        if (!layer)
            return Result<LayerStack>::failure(layer.message());
        if (s.find(layer.value().id))
            return Result<LayerStack>::failure("two layers have the id '" + layer.value().id + "'");
        s.layers_.push_back(layer.take());
    }
    return s;
}

}  // namespace resonant::visualization
