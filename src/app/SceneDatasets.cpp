#include "SceneDatasets.h"

#include "VisualizationWorkspace.h"

#include "foundation/Transform.h"
#include "visualization/DatasetJson.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <memory>
#include <optional>
#include <vector>

using nlohmann::json;
using resonant::Mat4;
using resonant::Result;
using resonant::Vec3;
namespace vis = resonant::visualization;

namespace {

std::shared_ptr<const std::vector<Vec3>> moved(const std::shared_ptr<const std::vector<Vec3>>& points, const Mat4& m)
{
    if (!points)
        return points;
    auto out = std::make_shared<std::vector<Vec3>>();
    out->reserve(points->size());
    for (const Vec3& p : *points)
        out->push_back(resonant::transformPoint(m, p));
    return out;
}

// The geometry with every position taken from its frame to the world. Values (vectors, tensors) keep
// their frame's components: a region's object turned in the scene turns where they are, not their directions.
void place(vis::Geometry& g, const Mat4& m)
{
    g.points = moved(g.points, m);
    g.grid.origin = resonant::transformPoint(m, g.grid.origin);
    g.grid.axisU = resonant::transformDirection(m, g.grid.axisU);
    g.grid.axisV = resonant::transformDirection(m, g.grid.axisV);
    g.grid.axisW = resonant::transformDirection(m, g.grid.axisW);
    g.mesh.points = moved(g.mesh.points, m);
    for (auto& f : g.features)
        for (auto& segment : f.segments)
            for (Vec3& p : segment)
                p = resonant::transformPoint(m, p);
}

// Values known only at their points - a node's, a port's - drawn as a small cube around each point, coloured by
// its value: the colour map draws surfaces, and refused the points, so Demonstration U's membranes showed nothing
// (REQ-AUTO-20261206-006). The cube's edge is a fifteenth of the points' spread (5 cm for one point); each face holds
// its point's value. Nothing is interpolated between the points.
std::optional<vis::FieldDataset> pointMarkers(const vis::FieldDataset& d, double& edge)
{
    if (!d.geometry || d.geometry->kind != vis::GeometryKind::Points || d.layout.rank != 0 || d.association != vis::Association::Point ||
        d.geometry->pointCount() == 0)
        return std::nullopt;
    const std::size_t n = d.geometry->pointCount();
    Vec3 lo = d.geometry->position(0), hi = lo;
    for (std::size_t i = 1; i < n; ++i)
        lo = lo.cwiseMin(d.geometry->position(i)), hi = hi.cwiseMax(d.geometry->position(i));
    edge = (hi - lo).norm() > 0.0 ? (hi - lo).norm() / 15.0 : 0.05;
    const double h = 0.5 * edge;
    static const int faces[6][4] = {{0, 3, 2, 1}, {4, 5, 6, 7}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}};
    auto points = std::make_shared<std::vector<Vec3>>();
    vis::CellMesh mesh;
    for (std::size_t i = 0; i < n; ++i) {
        const Vec3 c = d.geometry->position(i);
        const auto base = static_cast<std::uint32_t>(points->size());
        for (int k = 0; k < 8; ++k)
            points->push_back(c + Vec3((k == 1 || k == 2 || k == 5 || k == 6) ? h : -h, (k == 2 || k == 3 || k == 6 || k == 7) ? h : -h, k >= 4 ? h : -h));
        for (const auto& f : faces)
            mesh.addCell(vis::CellType::Quad, {base + f[0], base + f[1], base + f[2], base + f[3]});
    }
    mesh.points = points;
    vis::FieldDataset m;
    m.id = d.id + "/markers";
    m.name = d.name;
    m.metadata = d.metadata;
    m.metadata.interpolation = vis::Interpolation::CellConstant;
    m.metadata.frame += (m.metadata.frame.empty() ? "" : "; ") + std::string("each value on a cube around its point");
    m.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofMesh(std::move(mesh)));
    m.association = vis::Association::Cell;
    m.layout = d.layout;
    m.complex = d.complex;
    m.categories = d.categories;
    for (std::size_t f = 0; f < d.frameCount(); ++f) {
        vis::FieldFrame frame;
        frame.time = d.frames[f].time;
        if (d.complex) {
            std::vector<std::complex<double>> v;
            for (std::size_t i = 0; i < n; ++i)
                v.insert(v.end(), 6, d.value(f, i));
            frame.components.push_back(vis::ValueView::own(std::move(v)));
        } else {
            std::vector<double> v;
            for (std::size_t i = 0; i < n; ++i)
                v.insert(v.end(), 6, d.real(f, i));
            frame.components.push_back(vis::ValueView::own(std::move(v)));
        }
        m.frames.push_back(std::move(frame));
    }
    if (d.mask) {
        std::vector<double> v;
        for (std::size_t i = 0; i < n; ++i)
            v.insert(v.end(), 6, d.mask->values.real(i));
        m.mask = vis::Mask{vis::ValueView::own(std::move(v)), d.mask->nonzeroIsValid, d.mask->reason};
    }
    if (!m.validate())
        return std::nullopt;
    return m;
}

}  // namespace

namespace {
// Where a dataset lies: its points' least and greatest coordinates, if it has points.
struct Bounds {
    resonant::Vec3 lo, hi;
    // The axis along which it is thinnest: a plane's normal.
    int thin() const
    {
        const resonant::Vec3 size = hi - lo;
        return size.x() <= size.y() && size.x() <= size.z() ? 0 : size.y() <= size.z() ? 1 : 2;
    }
};
std::optional<Bounds> boundsOf(const std::shared_ptr<const vis::FieldDataset>& d)
{
    if (!d || !d->geometry || d->geometry->kind == vis::GeometryKind::Axis || d->geometry->pointCount() == 0)
        return std::nullopt;
    Bounds b{d->geometry->position(0), d->geometry->position(0)};
    for (std::size_t i = 1; i < d->geometry->pointCount(); ++i) {
        const resonant::Vec3 p = d->geometry->position(i);
        b.lo = b.lo.cwiseMin(p), b.hi = b.hi.cwiseMax(p);
    }
    return b;
}
// Whether one dataset covers part of the other as seen across its plane: both thinnest along the same axis and
// overlapping with an area in the two others (S's region datasets on a horizontal plate, O's on a vertical plane).
// Touching edges and datasets without an area (a line, points) do not cover one another.
bool covers(const Bounds& a, const Bounds& b)
{
    const int k = a.thin();
    if (b.thin() != k)
        return false;
    for (int i = 0; i < 3; ++i)
        if (i != k && !(a.lo[i] < b.hi[i] && b.lo[i] < a.hi[i]))
            return false;
    return true;
}
}  // namespace

Result<QStringList> showSceneInViewport(VisualizationWorkspace* workspace, const QString& prefix, const json& scene, const QString& show,
                                        const SceneItemPlacer& placer)
{
    if (!workspace)
        return Result<QStringList>::failure("no viewport to show the datasets in");
    QStringList ids;
    std::string layerDataset, presentation;
    bool complex = false;
    double magnify = 0.0;
    json colorRange, unit;
    const json items = scene.value("items", json::array());
    for (const auto& item : items) {
        if (!item.contains("dataset"))
            continue;
        auto d = vis::fieldDatasetFromJson(item["dataset"]);
        if (!d)
            return Result<QStringList>::failure(item.value("id", std::string()) + ": " + d.message());
        const std::string itemId = item.value("id", std::string());
        const std::string id = prefix.toStdString() + "/" + itemId;
        if (QString::fromStdString(itemId) == show) {
            layerDataset = id;
            presentation = item.value("presentation", std::string());
            complex = d.value().complex;
            magnify = item.value("magnify", 0.0);
            colorRange = item.value("colorRange", json());
            unit = item.value("unit", json());
        }
        vis::FieldDataset dataset = d.take();
        if (placer && dataset.geometry && dataset.geometry->kind != vis::GeometryKind::Axis) {
            if (const auto where = placer(item)) {
                auto geometry = std::make_shared<vis::Geometry>(*dataset.geometry);
                place(*geometry, where->toWorld);
                dataset.geometry = std::move(geometry);
                dataset.metadata.frame += (dataset.metadata.frame.empty() ? "" : "; ") + std::string("shown ") + where->where;
            }
        }
        workspace->registerField(id, std::make_shared<const vis::FieldDataset>(std::move(dataset)));
        ids << QString::fromStdString(id);
    }
    if (layerDataset.empty())
        return ids;
    if (presentation == "plot")
        return Result<QStringList>::failure("a series is plotted in the panel, not drawn in the viewport");
    if (presentation == "table")
        return Result<QStringList>::failure("values at a few points are read in the panel's table, not drawn in the viewport");
    // The colour map draws surfaces: a dataset of lines coloured would be reported shown and draw nothing
    // (REQ-AUTO-20261206-006). Arrows and tensor glyphs along a line are drawn at its nodes.
    if (const auto d = workspace->registry().field(layerDataset); presentation != "vectors" && presentation != "tensors" && d && d->geometry &&
                                                                    d->geometry->kind == vis::GeometryKind::Mesh &&
                                                                    d->geometry->mesh.cellCount() > 0 &&
                                                                    std::all_of(d->geometry->mesh.types.begin(), d->geometry->mesh.types.end(),
                                                                                [](vis::CellType t) { return t == vis::CellType::Line; }))
        return Result<QStringList>::failure("lines (couplings, channels) are drawn on the studio's map, not in the viewport");
    vis::Layer layer;
    layer.name = show.toStdString();
    // Values at a few points (no vectors or tensors asked for) are drawn on a marker around each point.
    bool markers = false;
    if (presentation != "vectors" && presentation != "tensors")
        if (const auto points = workspace->registry().field(layerDataset)) {
            double edge = 0.0;
            if (auto cubes = pointMarkers(*points, edge)) {
                const std::string id = layerDataset + "/markers";  // the registry's id, under the studio's prefix
                workspace->registerField(id, std::make_shared<const vis::FieldDataset>(std::move(*cubes)));
                layerDataset = id;
                markers = true;
                layer.name += " (each value on a cube of " + QString::number(edge, 'g', 2).toStdString() + " m around its point)";
            }
        }
    layer.dataset = layerDataset;
    layer.technique = presentation == "vectors" ? vis::Technique::Glyphs : presentation == "tensors" ? vis::Technique::TensorGlyphs : vis::Technique::ColorMap;
    if (complex)
        layer.quantity.derivation = presentation == "vectors" ? "instantaneous" : "magnitude";
    // A colour scale the studio fixed by what the values mean (the same for every drive), said in the layer's name.
    if (layer.technique == vis::Technique::ColorMap && !markers && colorRange.is_object() && colorRange.value("maximum", 0.0) > colorRange.value("minimum", 0.0)) {
        layer.scale.automaticRange = false;
        layer.scale.minimum = colorRange.value("minimum", 0.0);
        layer.scale.maximum = colorRange.value("maximum", 1.0);
        const std::string u = unit.is_string() ? " " + unit.get<std::string>() : std::string();
        layer.name += " (colour scale " + QString::number(layer.scale.minimum, 'g', 3).toStdString() + " to " +
                      QString::number(layer.scale.maximum, 'g', 3).toStdString() + u + ": " + colorRange.value("meaning", std::string()) + ")";
    }
    // Arrows of a small displacement asked to be magnified: the longest is that fraction of the dataset's size, and
    // the layer's name says by how much they are magnified.
    if (layer.technique == vis::Technique::Glyphs && magnify > 0.0) {
        const auto d = workspace->registry().field(layerDataset);
        const auto box = boundsOf(d);
        double longest = 0.0;
        std::complex<double> largest;  // the longest tuple's largest component
        for (std::size_t f = 0; d && f < d->frameCount(); ++f)
            for (std::size_t i = 0; i < d->tupleCount(); ++i) {
                double sum = 0.0;
                std::complex<double> big;
                for (int c = 0; c < d->layout.components(); ++c) {
                    sum += std::norm(d->value(f, i, c));
                    if (std::abs(d->value(f, i, c)) > std::abs(big))
                        big = d->value(f, i, c);
                }
                if (std::sqrt(sum) > longest)
                    longest = std::sqrt(sum), largest = big;
            }
        if (box && longest > 0.0 && (box->hi - box->lo).norm() > 0.0) {
            layer.glyphScale = magnify * (box->hi - box->lo).norm() / longest;
            std::string at;
            if (complex) {
                // A phasor's arrows at the instant it is largest (at another its instant may be near zero).
                const double twoPi = 2.0 * std::acos(-1.0);
                layer.quantity.phase = std::fmod(twoPi - std::arg(largest), twoPi);
                at = ", at the instant of the largest, omega t = " + QString::number(layer.quantity.phase * 360.0 / twoPi, 'f', 0).toStdString() + " deg";
            }
            layer.name += " (arrows magnified " + QString::number(layer.glyphScale, 'g', 3).toStdString() + " times" + at + ")";
        }
    }
    // A colour map covers what lies under it: the studio's earlier layers on the same place would show
    // through it in stripes (its region datasets lie on one surface), so they are hidden. They stay in the
    // stack. Vectors, tensors and point markers are drawn over what is shown; under markers the studio's colour
    // maps are dimmed. A dataset shown again (a later scene's) replaces its earlier layer, whatever it was drawn with.
    const auto box = boundsOf(workspace->registry().field(layerDataset));
    const std::string group = prefix.toStdString() + "/";
    for (const vis::Layer& other : workspace->stack().layers()) {
        if (!other.visible || other.dataset.rfind(group, 0) != 0)
            continue;
        bool hide = other.dataset == layerDataset;
        if (!hide && layer.technique == vis::Technique::ColorMap && !markers) {
            const auto under = boundsOf(workspace->registry().field(other.dataset));
            hide = box && under && covers(*box, *under);
        }
        if (hide) {
            workspace->setLayerVisible(other.id, false);
        } else if (markers && other.technique == vis::Technique::ColorMap && other.dataset.find("/markers") == std::string::npos &&
                   other.scale.opacity > 0.35) {
            // Markers share the colour maps' colours: the studio's field under them is dimmed, so a cube's colour is not
            // read as the field's (REQ-AUTO-20261206-006). Shown again, the field is drawn whole.
            vis::Layer dimmed = other;
            dimmed.scale.opacity = 0.35;
            (void)workspace->updateLayer(dimmed);
        }
    }
    auto added = workspace->addLayer(layer);
    if (!added)
        return Result<QStringList>::failure(added.message());
    return ids;
}
