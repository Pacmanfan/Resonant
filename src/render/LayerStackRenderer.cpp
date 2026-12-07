#include "LayerStackRenderer.h"

#include "FlowLineItems.h"
#include "GlyphLayer.h"
#include "IsosurfaceMesh.h"
#include "Layers.h"
#include "ParticleLayer.h"
#include "ScalarFieldLayer.h"
#include "TensorGlyphLayer.h"
#include "VolumeLayer.h"

#include "visualization/ColorMap.h"
#include "visualization/Contours.h"
#include "visualization/FlowLines.h"
#include "visualization/Glyphs.h"
#include "visualization/Isosurfaces.h"
#include "visualization/ParticleEncoding.h"
#include "visualization/TensorGlyphs.h"
#include "visualization/TransferFunction.h"
#include "visualization/WaveAnalysis.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace resonant::render {

namespace vis = visualization;

struct LayerStackRenderer::Built {
    std::string description;  // the layer's JSON (without visibility): a change rebuilds
    const void* data = nullptr;
    std::size_t frame = 0;
    std::unique_ptr<RenderLayer> layer;
    bool initialized = false;
    std::vector<std::string> notes;
    std::vector<std::string> notices;  // what the layer leaves out to keep within the budget (also in notes)
};

namespace {

// The frame of a series at or before a time (the last frame before the first is the first).
std::size_t frameAt(const vis::FieldDataset& d, double t)
{
    if (d.metadata.time.kind != vis::TimeKind::Series || d.frames.size() <= 1)
        return 0;
    std::size_t f = 0;
    for (std::size_t i = 0; i < d.frames.size(); ++i)
        if (d.frames[i].time <= t)
            f = i;
    return f;
}

const vis::ColorMap& mapOf(const vis::Layer& layer, const vis::FieldDataset* d)
{
    if (const vis::ColorMap* m = vis::findColorMap(layer.scale.colorMap))
        return *m;
    return d ? vis::defaultColorMap(*d) : *vis::findColorMap("viridis");
}

Eigen::Vector4f rgba(const vis::Rgb& c, double alpha)
{
    return Eigen::Vector4f(static_cast<float>(c.r), static_cast<float>(c.g), static_cast<float>(c.b), static_cast<float>(alpha));
}

// The scale with the layer's opacity, resolved on a real scalar.
Result<vis::ColorScale> resolved(const vis::Layer& layer, const vis::FieldDataset& d, std::size_t frame)
{
    vis::ColorScale s = layer.scale;
    s.opacity = std::clamp(layer.opacity, 0.0, 1.0) * s.opacity;
    return vis::resolve(s, d, frame);
}

}  // namespace

LayerStackRenderer::LayerStackRenderer() = default;
LayerStackRenderer::~LayerStackRenderer() = default;

void LayerStackRenderer::setScene(const vis::LayerStack& stack, const vis::DatasetRegistry& registry)
{
    stack_ = stack;
    registry_ = registry;
    dirty_ = true;
}

void LayerStackRenderer::setTime(double seconds)
{
    if (seconds != time_) {
        time_ = seconds;
        dirty_ = true;
    }
}

std::vector<std::string> LayerStackRenderer::drawnLayers() const
{
    std::vector<std::string> out;
    for (const vis::Layer& l : stack_.layers())
        if (l.visible && built_.count(l.id) && built_.at(l.id)->layer)
            out.push_back(l.id);
    return out;
}

int LayerStackRenderer::builds(const std::string& id) const
{
    const auto it = builds_.find(id);
    return it == builds_.end() ? 0 : it->second;
}

std::vector<std::string> LayerStackRenderer::notes(const std::string& id) const
{
    const auto it = built_.find(id);
    return it == built_.end() ? std::vector<std::string>{} : it->second->notes;
}

std::map<std::string, std::vector<std::string>> LayerStackRenderer::notices() const
{
    std::map<std::string, std::vector<std::string>> out;
    for (const vis::Layer& l : stack_.layers())
        if (l.visible && built_.count(l.id) && built_.at(l.id)->layer && !built_.at(l.id)->notices.empty())
            out[l.id] = built_.at(l.id)->notices;
    return out;
}

void LayerStackRenderer::setBudget(const vis::Budget& budget)
{
    budget_ = budget;
    for (auto& [id, b] : built_)
        if (b)
            b->description.clear();  // rebuilt at the next frame, within the new budget
    dirty_ = true;
}

bool LayerStackRenderer::initialize(QOpenGLFunctions_4_5_Core& gl, ShaderLibrary& shaders)
{
    gl_ = &gl;
    shaders_ = &shaders;
    for (auto& [id, b] : built_)
        if (b->layer && !b->initialized)
            b->initialized = b->layer->initialize(gl, shaders);
    return true;
}

Status LayerStackRenderer::build(const vis::Layer& layer, Built& b)
{
    b.notes.clear();
    if (layer.technique == vis::Technique::Particles) {
        const auto particles = registry_.particles(layer.dataset);
        if (!particles)
            return Status::failure("the registry has no particles '" + layer.dataset + "'");
        vis::ParticleEncoding encoding;
        encoding.color = layer.quantity.derivation == "as-is" ? layer.quantity.component : std::string();
        encoding.radius = std::max(layer.glyphScale, 0.0);  // the radius drawn (0: a hundredth of the population's extent)
        auto view = vis::particleView(*particles, layer.timeSource == "fixed" ? layer.fixedTime : time_, encoding);
        if (!view)
            return Status::failure(view.message());
        auto p = std::make_unique<ParticleLayer>();
        if (Status s = p->setParticles(view.value()); !s)
            return s;
        p->setColor(rgba(mapOf(layer, nullptr).at(0.7), std::clamp(layer.opacity, 0.0, 1.0)));
        b.notes = view.value().notes;
        b.data = particles.get();
        b.layer = std::move(p);
        return Status::success();
    }
    if (Status s = stack_.check(layer, registry_); !s)
        return s;
    auto resolvedData = stack_.resolve(layer, registry_);
    if (!resolvedData)
        return Status::failure(resolvedData.message());
    const std::shared_ptr<const vis::FieldDataset> d = resolvedData.value();
    const std::size_t frame = frameAt(*d, layer.timeSource == "fixed" ? layer.fixedTime : time_);
    b.data = d.get();
    b.frame = frame;
    const vis::ColorMap& map = mapOf(layer, d.get());
    switch (layer.technique) {
    case vis::Technique::ColorMap:
    case vis::Technique::FilledContours: {
        if (d->complex) {
            // Phase by hue, magnitude by brightness (RES-VIS-042).
            PhaseView view;
            view.magnitude = layer.scale;
            view.magnitude.opacity = std::clamp(layer.opacity, 0.0, 1.0) * layer.scale.opacity;
            if (view.magnitude.automaticRange) {
                double largest = 0.0;
                for (std::size_t t = 0; t < d->tupleCount(); ++t)
                    if (d->valid(t) && std::isfinite(std::abs(d->value(frame, t))))
                        largest = std::max(largest, std::abs(d->value(frame, t)));
                view.magnitude.minimum = 0.0;
                view.magnitude.maximum = largest > 0.0 ? largest : 1.0;
            }
            if (view.magnitude.scaling == vis::Scaling::Symmetric)
                view.magnitude.scaling = vis::Scaling::Linear;
            const vis::ColorMap* cyclic = vis::findColorMap(layer.scale.colorMap);
            if (!cyclic || cyclic->kind != vis::ColorMapKind::Cyclic)
                cyclic = vis::findColorMap("phase-circle");
            auto f = std::make_unique<ScalarFieldLayer>();
            if (Status st = f->setDataset(d, frame); !st)
                return st;
            if (Status st = f->setPhaseView(view, *cyclic); !st)
                return st;
            if (auto legend = vis::phaseMagnitudeLegend(*d, view.magnitude, *cyclic, view.phaseOffset, view.opacityFromAmplitude))
                b.notes = legend.value().notes;
            b.layer = std::move(f);
            return Status::success();
        }
        auto s = resolved(layer, *d, frame);
        if (!s)
            return Status::failure(s.message());
        vis::ColorScale scale = s.value();
        if (const vis::Geometry& g = *d->geometry; g.kind == vis::GeometryKind::Mesh && g.mesh.cellCount() > 0 &&
                                                   std::all_of(g.mesh.types.begin(), g.mesh.types.end(), [](vis::CellType t) { return t == vis::CellType::Line; })) {
            // Lines (ray paths, REQ-CHAT-20261206-007) coloured through the scale: a line by its cell's value, or by the mean of its
            // ends' values; a value the scale does not draw (a threshold) or a masked one leaves its line out.
            std::vector<LineItem> lines;
            lines.reserve(g.mesh.cellCount());
            const float alpha = static_cast<float>(std::clamp(layer.opacity, 0.0, 1.0));
            for (std::size_t c = 0; c < g.mesh.cellCount(); ++c) {
                const std::uint32_t a = g.mesh.node(c, 0), e = g.mesh.node(c, 1);
                double value = 0.0;
                if (d->association == vis::Association::Cell) {
                    if (!d->valid(c))
                        continue;
                    value = d->real(frame, c);
                } else {
                    if (!d->valid(a) || !d->valid(e))
                        continue;
                    value = 0.5 * (d->real(frame, a) + d->real(frame, e));
                }
                const auto colour = vis::colorOf(scale, map, value);
                if (!colour)
                    continue;
                lines.push_back({(*g.mesh.points)[a], (*g.mesh.points)[e],
                                 Eigen::Vector4f(static_cast<float>((*colour)[0]), static_cast<float>((*colour)[1]), static_cast<float>((*colour)[2]),
                                                 static_cast<float>((*colour)[3]) * alpha)});
            }
            auto l = std::make_unique<LineLayer>();
            l->setLines(std::move(lines));
            b.notes = vis::makeLegend(scale, map, *d).notes;
            b.layer = std::move(l);
            return Status::success();
        }
        if (layer.technique == vis::Technique::FilledContours && scale.bands < 2)
            scale.bands = layer.levels.empty() ? 10 : static_cast<int>(layer.levels.size()) + 1;
        auto f = std::make_unique<ScalarFieldLayer>();
        if (Status st = f->setDataset(d, frame); !st)
            return st;
        if (Status st = f->setScale(scale, map); !st)
            return st;
        b.notes = vis::makeLegend(scale, map, *d).notes;
        b.layer = std::move(f);
        return Status::success();
    }
    case vis::Technique::Contours: {
        auto s = resolved(layer, *d, frame);
        if (!s)
            return Status::failure(s.message());
        const std::vector<double> levels = layer.levels.empty() ? vis::automaticLevels(s.value().minimum, s.value().maximum, 10, s.value().scaling) : layer.levels;
        auto c = vis::contourLines(*d, frame, levels);
        if (!c)
            return Status::failure(c.message());
        std::vector<LineItem> lines;
        for (const vis::ContourLine& line : c.value().lines) {
            const auto colour = vis::colorOf(s.value(), map, line.level);
            const Eigen::Vector4f rgbaColour =
                colour ? Eigen::Vector4f(static_cast<float>((*colour)[0]), static_cast<float>((*colour)[1]), static_cast<float>((*colour)[2]),
                                         static_cast<float>((*colour)[3]))
                       : Eigen::Vector4f(0.05f, 0.05f, 0.05f, 1.0f);
            for (const auto& seg : line.segments)
                lines.push_back({seg[0], seg[1], rgbaColour});
        }
        auto l = std::make_unique<LineLayer>();
        l->setLines(std::move(lines));
        b.notes = c.value().notes;
        b.layer = std::move(l);
        return Status::success();
    }
    case vis::Technique::Volume: {
        auto s = resolved(layer, *d, frame);
        if (!s)
            return Status::failure(s.message());
        auto v = std::make_unique<VolumeLayer>();
        if (Status st = v->setDataset(d, frame); !st)
            return st;
        auto tf = vis::transferPreset("transparent-density", s.value());
        VolumeDisplay display;
        display.showField = true;
        // The preset's extinction is per metre of a metre-sized scene; a volume of another size gets the
        // same optical depth across its diagonal (said in the notes), so a 3 cm box is not nearly empty.
        const vis::StructuredGrid& grid = d->geometry->grid;
        const double diagonal = (grid.axisU + grid.axisV + grid.axisW).norm();
        if (tf && diagonal > 0.0) {
            tf.value().density /= diagonal;
            display.transfer = displayTransfer(tf.value(), map);
        }
        display.fieldOpacity = std::clamp(layer.opacity, 0.0, 1.0);
        v->setDisplay(display);
        b.notes = v->notes();
        if (tf)
            b.notes.push_back("extinction " + std::to_string(static_cast<long long>(std::lround(tf.value().density))) + " per metre at full opacity (" +
                              tf.value().preset + ", scaled to the volume's diagonal)");
        b.layer = std::move(v);
        return Status::success();
    }
    case vis::Technique::Isosurface: {
        auto s = resolved(layer, *d, frame);
        if (!s)
            return Status::failure(s.message());
        const std::vector<double> levels = layer.levels.empty() ? vis::automaticLevels(s.value().minimum, s.value().maximum, 3, s.value().scaling) : layer.levels;
        auto set = vis::isosurfaces(*d, frame, levels);
        if (!set)
            return Status::failure(set.message());
        auto m = std::make_unique<MeshLayer>();
        m->setItems(isosurfaceItems(set.value(), s.value(), map, static_cast<float>(std::clamp(layer.opacity, 0.0, 1.0))));
        b.notes = set.value().notes;
        b.layer = std::move(m);
        return Status::success();
    }
    case vis::Technique::Glyphs: {
        vis::GlyphOptions o;
        o.stride = std::max(layer.stride, 1);
        o.scale = layer.glyphScale;
        o.opacity = std::clamp(layer.opacity, 0.0, 1.0);
        auto set = vis::vectorGlyphs(*d, frame, o);
        if (!set)
            return Status::failure(set.message());
        auto g = std::make_unique<GlyphLayer>();
        if (Status st = g->setGlyphs(set.value()); !st)
            return st;
        vis::ColorScale s = layer.scale;
        if (s.automaticRange) {
            s.minimum = 0.0;
            s.maximum = set.value().largest > 0.0 ? set.value().largest : 1.0;
        }
        if (Status st = g->setScale(s, map); !st)
            return st;
        b.notes = set.value().notes;
        b.layer = std::move(g);
        return Status::success();
    }
    case vis::Technique::Streamlines: {
        // Seeded over the whole dataset (every stride-th sample, at least every 4th) within the view's
        // line and point budgets, so a field of any size is drawn in bounded time and what is left out
        // is stated (REQ-CHAT-20261203-003).
        const vis::Seeding seeding = vis::seedsAcross(*d->geometry, std::max(layer.stride, 4), budget_.streamlines);
        vis::FlowOptions o;
        o.maximumPoints = budget_.streamlinePoints;
        auto lines = vis::streamlines(*d, frame, seeding.seeds, o);
        if (!lines)
            return Status::failure(lines.message());
        double fastest = 0.0;
        for (const vis::FlowLine& l : lines.value().lines)
            for (double v : l.speed)
                fastest = std::max(fastest, v);
        vis::ColorScale s = layer.scale;
        if (s.automaticRange) {
            s.minimum = 0.0;
            s.maximum = fastest > 0.0 ? fastest : 1.0;
        }
        auto l = std::make_unique<LineLayer>();
        l->setLines(flowLineItems(lines.value(), s, map));
        b.notes = lines.value().notes;
        for (const std::string& notice : {seeding.notice, lines.value().budgetNotice})
            if (!notice.empty())
                b.notices.push_back("streamlines: " + notice);
        if (!seeding.notice.empty())
            b.notes.push_back(seeding.notice);
        b.layer = std::move(l);
        return Status::success();
    }
    case vis::Technique::Lic: {
        vis::LicOptions o;
        o.width = o.height = layer.quality == "draft" ? 128 : layer.quality == "high" ? 512 : 256;
        auto lic = vis::lineIntegralConvolution(*d, frame, o);
        if (!lic)
            return Status::failure(lic.message());
        auto texture = std::make_shared<const vis::FieldDataset>(lic.take());
        vis::ColorScale s;
        s.colorMap = "gray";
        s.automaticRange = false;
        s.minimum = 0.0;
        s.maximum = 1.0;
        s.opacity = std::clamp(layer.opacity, 0.0, 1.0);
        auto f = std::make_unique<ScalarFieldLayer>();
        if (Status st = f->setDataset(texture, 0); !st)
            return st;
        if (Status st = f->setScale(s, *vis::findColorMap("gray")); !st)
            return st;
        b.notes = texture->metadata.assumptions;
        b.data = d.get();
        b.layer = std::move(f);
        return Status::success();
    }
    case vis::Technique::TensorGlyphs: {
        vis::TensorGlyphOptions o;
        o.stride = std::max(layer.stride, 1);
        o.scale = layer.glyphScale;
        auto set = vis::tensorGlyphs(*d, frame, o);
        if (!set)
            return Status::failure(set.message());
        auto t = std::make_unique<TensorGlyphLayer>();
        if (Status st = t->setGlyphs(set.value()); !st)
            return st;
        if (Status st = t->setScale(0.0, *vis::findColorMap(layer.scale.colorMap == "viridis" ? "blue-white-red" : layer.scale.colorMap)); !st)
            return st;
        b.notes = set.value().notes;
        b.layer = std::move(t);
        return Status::success();
    }
    case vis::Technique::Geometry: {
        // The cells' edges as lines (a mesh) or the grid's outline.
        const vis::Geometry& g = *d->geometry;
        std::vector<LineItem> lines;
        const Eigen::Vector4f colour = rgba(vis::Rgb{0.75, 0.77, 0.8}, std::clamp(layer.opacity, 0.0, 1.0));
        if (g.kind == vis::GeometryKind::Mesh) {
            static const std::vector<std::array<int, 2>> none, line{{0, 1}}, triangle{{0, 1}, {1, 2}, {2, 0}}, quad{{0, 1}, {1, 2}, {2, 3}, {3, 0}},
                tetra{{0, 1}, {1, 2}, {2, 0}, {0, 3}, {1, 3}, {2, 3}},
                hexa{{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6}, {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
            for (std::size_t c = 0; c < g.mesh.cellCount(); ++c) {
                const vis::CellType t = g.mesh.types[c];
                const auto& edges = t == vis::CellType::Line       ? line
                                    : t == vis::CellType::Triangle ? triangle
                                    : t == vis::CellType::Quad     ? quad
                                    : t == vis::CellType::Tetra    ? tetra
                                    : t == vis::CellType::Vertex   ? none
                                                                   : hexa;
                for (const auto& e : edges)
                    lines.push_back({(*g.mesh.points)[g.mesh.node(c, e[0])], (*g.mesh.points)[g.mesh.node(c, e[1])], colour});
            }
        } else if (g.kind == vis::GeometryKind::Grid) {
            const vis::StructuredGrid& s = g.grid;
            const Vec3 o = s.origin;
            const Vec3 e[3] = {s.axisU, s.axisV, s.axisW};
            for (int a = 0; a < 3; ++a)
                for (int i = 0; i < 2; ++i)
                    for (int j = 0; j < 2; ++j) {
                        const Vec3 base = o + i * e[(a + 1) % 3] + j * e[(a + 2) % 3];
                        if (e[a].squaredNorm() > 0.0)
                            lines.push_back({base, base + e[a], colour});
                    }
        }
        for (const vis::Feature& f : g.features)
            for (const auto& seg : f.segments)
                lines.push_back({seg[0], seg[1], colour});
        auto l = std::make_unique<LineLayer>();
        l->setLines(std::move(lines));
        b.layer = std::move(l);
        return Status::success();
    }
    case vis::Technique::Particles: break;
    }
    return Status::failure("the technique is not drawn by the stack");
}

void LayerStackRenderer::sync()
{
    dirty_ = false;
    problems_.clear();
    std::map<std::string, std::unique_ptr<Built>> kept;
    for (const vis::Layer& layer : stack_.layers()) {
        if (!layer.visible) {
            // Hidden layers keep what they built (showing them again rebuilds nothing).
            if (auto it = built_.find(layer.id); it != built_.end())
                kept[layer.id] = std::move(it->second);
            continue;
        }
        vis::Layer described = layer;
        described.visible = true;
        const std::string description = vis::toJson(described).dump();
        // What the layer would show now: the registry's dataset (a derivation is rebuilt from it) and its frame.
        const void* data = nullptr;
        std::size_t frame = 0;
        if (layer.technique == vis::Technique::Particles) {
            data = registry_.particles(layer.dataset).get();
        } else if (const auto field = registry_.field(layer.dataset)) {
            data = field.get();
            frame = frameAt(*field, layer.timeSource == "fixed" ? layer.fixedTime : time_);
        }
        auto it = built_.find(layer.id);
        const bool particlesFollowTime = layer.technique == vis::Technique::Particles && layer.timeSource != "fixed";
        if (it != built_.end() && it->second->description == description && it->second->frame == frame && it->second->data == data &&
            !particlesFollowTime) {
            kept[layer.id] = std::move(it->second);
            continue;
        }
        auto b = std::make_unique<Built>();
        if (Status s = build(layer, *b); !s) {
            problems_[layer.id] = s.message();
            continue;
        }
        b->data = data;
        b->description = description;
        b->frame = frame;
        if (it != built_.end() && it->second->layer && it->second->initialized)
            it->second->layer->shutdown();
        ++builds_[layer.id];
        kept[layer.id] = std::move(b);
    }
    for (auto& [id, b] : built_)
        if (b && b->layer && b->initialized && !kept.count(id))
            b->layer->shutdown();
    built_ = std::move(kept);
    if (builtCallback_)
        builtCallback_();
}

void LayerStackRenderer::draw(const RenderContext& context)
{
    if (!gl_)
        return;
    if (dirty_)
        sync();
    // The stack's layers are drawn a hair in front of what lies in the same place: a panel's own
    // display of the same result (the acoustic field plane, a deformed structure) would otherwise hide
    // a layer drawn over it. A depth range of [0, 0.99999] moves every depth by at most 1e-5 of the
    // range - far below anything a real object in front could hide behind - and keeps the order of
    // the layers among themselves (a colour map's contours stay on it).
    gl_->glDepthRangef(0.0f, 0.99999f);
    for (const vis::Layer& layer : stack_.layers()) {
        if (!layer.visible)
            continue;
        auto it = built_.find(layer.id);
        if (it == built_.end() || !it->second->layer)
            continue;
        Built& b = *it->second;
        if (!b.initialized)
            b.initialized = b.layer->initialize(*gl_, *shaders_);
        if (b.initialized)
            b.layer->draw(context);
    }
    gl_->glDepthRangef(0.0f, 1.0f);
}

void LayerStackRenderer::shutdown()
{
    for (auto& [id, b] : built_)
        if (b->layer && b->initialized) {
            b->layer->shutdown();
            b->initialized = false;
        }
    gl_ = nullptr;
    shaders_ = nullptr;
}

}  // namespace resonant::render
