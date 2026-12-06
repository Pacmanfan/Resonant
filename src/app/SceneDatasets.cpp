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
    vis::Layer layer;
    layer.name = show.toStdString();
    layer.dataset = layerDataset;
    layer.technique = presentation == "vectors" ? vis::Technique::Glyphs : presentation == "tensors" ? vis::Technique::TensorGlyphs : vis::Technique::ColorMap;
    if (complex)
        layer.quantity.derivation = presentation == "vectors" ? "instantaneous" : "magnitude";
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
    // stack. Vectors and tensors are drawn over what is shown. A dataset shown again (a later scene's) replaces
    // its earlier layer, whatever it was drawn with.
    const auto box = boundsOf(workspace->registry().field(layerDataset));
    const std::string group = prefix.toStdString() + "/";
    for (const vis::Layer& other : workspace->stack().layers()) {
        if (!other.visible || other.dataset.rfind(group, 0) != 0)
            continue;
        bool hide = other.dataset == layerDataset;
        if (!hide && layer.technique == vis::Technique::ColorMap) {
            const auto under = boundsOf(workspace->registry().field(other.dataset));
            hide = box && under && covers(*box, *under);
        }
        if (hide)
            workspace->setLayerVisible(other.id, false);
    }
    auto added = workspace->addLayer(layer);
    if (!added)
        return Result<QStringList>::failure(added.message());
    return ids;
}
