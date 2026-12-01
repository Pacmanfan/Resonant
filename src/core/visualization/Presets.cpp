#include "visualization/Presets.h"

#include <array>

namespace resonant::visualization {

using nlohmann::json;

namespace {

constexpr std::array<std::pair<Channel, std::string_view>, 10> kChannels{{{Channel::Hue, "hue"},
                                                                         {Channel::Brightness, "brightness"},
                                                                         {Channel::Opacity, "opacity"},
                                                                         {Channel::Size, "size"},
                                                                         {Channel::Orientation, "orientation"},
                                                                         {Channel::Length, "length"},
                                                                         {Channel::Texture, "texture"},
                                                                         {Channel::AnimationSpeed, "animation-speed"},
                                                                         {Channel::TrailPersistence, "trail-persistence"},
                                                                         {Channel::Deformation, "deformation"}}};

enum class Kind { Scalar, Vector, Tensor, Complex, Particles, Unknown };

Kind kindOf(const DatasetRegistry& r, const std::string& id)
{
    if (r.particles(id))
        return Kind::Particles;
    auto f = r.field(id);
    if (!f)
        return Kind::Unknown;
    if (f->complex)
        return Kind::Complex;
    return f->layout.rank == 0 ? Kind::Scalar : f->layout.rank == 1 ? Kind::Vector : Kind::Tensor;
}

int dimensionOf(const DatasetRegistry& r, const std::string& id)
{
    auto f = r.field(id);
    return f ? f->geometry->domainDimension() : 0;
}

Layer layerOf(Technique t, const std::string& dataset, const std::string& name)
{
    Layer l;
    l.technique = t;
    l.dataset = dataset;
    l.name = name;
    return l;
}

}  // namespace

std::string_view toString(Channel c)
{
    for (const auto& [k, n] : kChannels)
        if (k == c)
            return n;
    return "hue";
}

std::optional<Channel> channelFromString(std::string_view text)
{
    for (const auto& [k, n] : kChannels)
        if (n == text)
            return k;
    return std::nullopt;
}

bool supports(Technique t, Channel c)
{
    switch (c) {
    case Channel::Hue:
    case Channel::Brightness:
    case Channel::Opacity: return t != Technique::Geometry;
    case Channel::Size: return t == Technique::Particles || t == Technique::Glyphs || t == Technique::TensorGlyphs;
    case Channel::Orientation:
    case Channel::Length: return t == Technique::Glyphs || t == Technique::Particles;
    case Channel::Texture: return t == Technique::Lic;
    case Channel::AnimationSpeed: return t == Technique::Streamlines || t == Technique::Particles;
    case Channel::TrailPersistence: return t == Technique::Particles;
    case Channel::Deformation: return t == Technique::ColorMap || t == Technique::Geometry;
    }
    return false;
}

Status checkEncoding(const Layer& layer, const Encoding& e, const DatasetRegistry& registry, const LayerStack& stack)
{
    if (!supports(layer.technique, e.channel))
        return Status::failure("a " + std::string(toString(layer.technique)) + " layer has no " + std::string(toString(e.channel)) + " channel");
    if (Status s = e.scale.validate(); !s)
        return s;
    if (e.channel == Channel::TrailPersistence)
        return registry.particles(e.dataset) ? Status::success() : Status::failure("trail persistence is set from a particle population");
    Layer probe = layer;
    probe.dataset = e.dataset;
    probe.quantity = e.quantity;
    auto shown = stack.resolve(probe, registry);
    if (!shown)
        return Status::failure(shown.message());
    const FieldDataset& d = *shown.value();
    const bool vectorChannel = e.channel == Channel::Orientation || e.channel == Channel::Deformation;
    if (vectorChannel && (d.layout.rank != 1 || d.complex))
        return Status::failure("the " + std::string(toString(e.channel)) + " channel needs a real vector (a direction or a displacement)");
    if (!vectorChannel && (d.layout.rank != 0 || d.complex))
        return Status::failure("the " + std::string(toString(e.channel)) + " channel shows a real scalar: choose a quantity of '" + e.dataset + "'");
    if (e.channel == Channel::Hue && e.quantity.derivation == "phase" && findColorMap(e.scale.colorMap) &&
        findColorMap(e.scale.colorMap)->kind != ColorMapKind::Cyclic)
        return Status::failure("a phase is shown by hue only with a cyclic map (a sequential map would put -pi and pi far apart)");
    return Status::success();
}

Result<std::vector<EncodingLegend>> legendsOf(const Layer& layer, const std::vector<Encoding>& encodings, const DatasetRegistry& registry,
                                              const LayerStack& stack)
{
    std::vector<EncodingLegend> out;
    for (const Encoding& e : encodings) {
        if (Status s = checkEncoding(layer, e, registry, stack); !s)
            return Result<std::vector<EncodingLegend>>::failure(s.message());
        EncodingLegend l;
        l.channel = e.channel;
        if (e.channel == Channel::TrailPersistence) {
            l.quantity = "the recorded frames of " + e.dataset;
            l.statement = "trail persistence: how many recorded frames a trail shows";
        } else {
            Layer probe = layer;
            probe.dataset = e.dataset;
            probe.quantity = e.quantity;
            const auto d = stack.resolve(probe, registry).value();
            l.quantity = d->metadata.quantity.name;
            l.unit = d->metadata.quantity.unit;
            const ColorMap* map = findColorMap(e.scale.colorMap);
            l.statement = std::string(toString(e.channel)) + ": " + l.quantity + " (" + l.unit + ")" +
                          (e.channel == Channel::Hue && map ? ", " + std::string(toString(map->kind)) + " map " + map->name : std::string()) +
                          (e.scale.scaling != Scaling::Linear ? ", " + std::string(toString(e.scale.scaling)) + " scale" : std::string());
        }
        out.push_back(std::move(l));
    }
    return out;
}

const std::vector<PresetInfo>& builtInPresets()
{
    static const std::vector<PresetInfo> p = {
        {"engineering", "Engineering", "colour maps with contour lines and numeric labels, arrows at true scale statements, the geometry and its outlines"},
        {"cinematic", "Cinematic", "volumes with a luminous transfer function, streamlines with moving tracers, smooth camera moves, perceptual colour maps"},
        {"analytical", "Analytical", "dense vector glyphs, cross-sections, probes and linked plots, residual and uncertainty layers"},
        {"material-science", "Material science", "region and layer maps, interfaces, anisotropy (tensor) glyphs, material property fields"},
    };
    return p;
}

Result<PresetResult> applyPreset(std::string_view preset, const DatasetRegistry& registry, const std::vector<std::string>& datasets)
{
    using R = Result<PresetResult>;
    bool known = false;
    for (const PresetInfo& p : builtInPresets())
        known = known || p.id == preset;
    if (!known)
        return R::failure("unknown preset '" + std::string(preset) + "'");
    PresetResult out;
    const auto add = [&](Layer l, std::vector<Encoding> enc = {}) {
        if (Status s = out.stack.check(l, registry); !s) {
            out.notes.push_back("not shown: " + l.name + " (" + s.message() + ")");
            return;
        }
        const std::string id = out.stack.add(std::move(l)).value();
        if (!enc.empty())
            out.encodings[id] = std::move(enc);
    };
    for (const std::string& id : datasets) {
        const Kind kind = kindOf(registry, id);
        const int dim = dimensionOf(registry, id);
        if (kind == Kind::Unknown) {
            out.notes.push_back("no dataset '" + id + "' in the registry");
            continue;
        }
        if (preset == "engineering") {
            if (kind == Kind::Scalar || kind == Kind::Complex) {
                Layer c = layerOf(Technique::ColorMap, id, id + " (colour map)");
                if (kind == Kind::Complex)
                    c.quantity.derivation = "magnitude";
                c.scale.colorMap = "viridis";
                add(c);
                Layer k = c;
                k.technique = Technique::Contours;
                k.name = id + " (contours with labels)";
                add(k);
            } else if (kind == Kind::Vector) {
                add(layerOf(Technique::Glyphs, id, id + " (arrows)"));
            } else if (kind == Kind::Tensor) {
                Layer v = layerOf(Technique::ColorMap, id, id + " (von Mises)");
                v.quantity.derivation = "von-mises";
                add(v);
            }
        } else if (preset == "cinematic") {
            if ((kind == Kind::Scalar || kind == Kind::Complex) && dim == 3) {
                Layer v = layerOf(Technique::Volume, id, id + " (luminous volume)");
                if (kind == Kind::Complex)
                    v.quantity.derivation = "magnitude";
                v.scale.colorMap = "viridis";
                v.quality = "high";
                add(v);
            } else if (kind == Kind::Scalar || kind == Kind::Complex) {
                Layer c = layerOf(Technique::ColorMap, id, id + " (colour map)");
                if (kind == Kind::Complex)
                    c.quantity.derivation = "magnitude";
                add(c);
            } else if (kind == Kind::Vector) {
                Layer s = layerOf(Technique::Streamlines, id, id + " (luminous field lines)");
                add(s, {Encoding{Channel::AnimationSpeed, id, {"magnitude", "", 0, 0.0, 1.0, false}, ColorScale{}}});
            } else if (kind == Kind::Particles) {
                add(layerOf(Technique::Particles, id, id + " (animated particles)"));
            }
            out.display["camera"] = "smooth";
            out.display["transparency"] = "high quality";
        } else if (preset == "analytical") {
            if (kind == Kind::Vector) {
                Layer g = layerOf(Technique::Glyphs, id, id + " (dense glyphs)");
                g.stride = 1;
                add(g);
            } else if (kind == Kind::Scalar || kind == Kind::Complex) {
                Layer c = layerOf(dim == 3 ? Technique::Volume : Technique::ColorMap, id, id + (dim == 3 ? " (volume with slices)" : " (map)"));
                if (kind == Kind::Complex)
                    c.quantity.derivation = "magnitude";
                c.scale.colorMap = "gray";
                add(c);
            } else if (kind == Kind::Tensor) {
                add(layerOf(Technique::TensorGlyphs, id, id + " (principal axes)"));
            }
            out.display["probe"] = "on";
            out.display["linked plots"] = "on";
        } else {  // material science
            if (kind == Kind::Tensor) {
                add(layerOf(Technique::TensorGlyphs, id, id + " (anisotropy)"));
            } else if (kind == Kind::Scalar) {
                Layer c = layerOf(Technique::ColorMap, id, id + " (property field)");
                auto f = registry.field(id);
                if (f && !f->categories.empty())
                    c.scale.colorMap = "categories";
                add(c);
            } else if (kind == Kind::Particles) {
                add(layerOf(Technique::Particles, id, id + " (atoms: an atomistic representation)"));
            }
            out.display["regions"] = "outlined";
            out.display["interfaces"] = "drawn";
        }
    }
    if (preset == "engineering") {
        out.display["labels"] = "numeric";
        out.display["legend"] = "units and ranges";
        out.display["geometry"] = "outlines";
    }
    if (out.stack.layers().empty())
        out.notes.push_back("the preset found nothing it can show in the datasets given");
    return out;
}

json toJson(const QuantitySelection& q)
{
    return {{"derivation", q.derivation}, {"component", q.component}, {"index", q.index}, {"phase", q.phase}, {"reference", q.reference}, {"power", q.power}};
}

QuantitySelection quantitySelectionFromJson(const json& q)
{
    return {q.value("derivation", std::string("as-is")), q.value("component", std::string()), q.value("index", 0), q.value("phase", 0.0),
            q.value("reference", 1.0), q.value("power", false)};
}

json toJson(const Encoding& e)
{
    return {{"channel", std::string(toString(e.channel))}, {"dataset", e.dataset}, {"quantity", toJson(e.quantity)}, {"scale", toJson(e.scale)}};
}

Result<Encoding> encodingFromJson(const json& e)
{
    try {
        Encoding x;
        const auto c = channelFromString(e.at("channel").get<std::string>());
        if (!c)
            return Result<Encoding>::failure("unknown channel '" + e.at("channel").get<std::string>() + "'");
        x.channel = *c;
        x.dataset = e.at("dataset").get<std::string>();
        x.quantity = quantitySelectionFromJson(e.at("quantity"));
        auto s = colorScaleFromJson(e.at("scale"));
        if (!s)
            return Result<Encoding>::failure(s.message());
        x.scale = s.value();
        return x;
    } catch (const std::exception& ex) {
        return Result<Encoding>::failure(std::string("not an encoding: ") + ex.what());
    }
}

json savePreset(const std::string& name, const PresetResult& p)
{
    json enc = json::object();
    for (const auto& [layer, list] : p.encodings) {
        json a = json::array();
        for (const Encoding& e : list)
            a.push_back(toJson(e));
        enc[layer] = a;
    }
    return {{"format", "resonant.vis-preset"}, {"version", 1}, {"name", name}, {"layers", p.stack.toJson()}, {"encodings", enc}, {"display", p.display}};
}

Result<PresetResult> loadPreset(const json& v)
{
    using R = Result<PresetResult>;
    if (v.value("format", std::string()) != "resonant.vis-preset" || v.value("version", 0) != 1)
        return R::failure("not a resonant.vis-preset document of version 1");
    PresetResult p;
    auto stack = LayerStack::fromJson(v.at("layers"));
    if (!stack)
        return R::failure(stack.message());
    p.stack = stack.take();
    try {
        for (const auto& [layer, list] : v.at("encodings").items()) {
            if (!p.stack.find(layer))
                return R::failure("an encoding names the layer '" + layer + "', which the preset does not have");
            for (const json& e : list) {
                auto x = encodingFromJson(e);
                if (!x)
                    return R::failure(x.message());
                p.encodings[layer].push_back(x.take());
            }
        }
        p.display = v.value("display", std::map<std::string, std::string>{});
    } catch (const std::exception& e) {
        return R::failure(std::string("not a preset: ") + e.what());
    }
    return p;
}

}  // namespace resonant::visualization
