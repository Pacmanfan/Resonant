#include "SceneDatasets.h"

#include "VisualizationWorkspace.h"

#include "foundation/Transform.h"
#include "visualization/DatasetJson.h"

#include <algorithm>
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
struct Footprint {
    double x0, x1, y0, y1;
};
// Where a dataset lies seen from above (its points' least and greatest x and y), if it has points.
std::optional<Footprint> footprint(const std::shared_ptr<const vis::FieldDataset>& d)
{
    if (!d || !d->geometry || d->geometry->kind == vis::GeometryKind::Axis || d->geometry->pointCount() == 0)
        return std::nullopt;
    Footprint f{1e300, -1e300, 1e300, -1e300};
    for (std::size_t i = 0; i < d->geometry->pointCount(); ++i) {
        const resonant::Vec3 p = d->geometry->position(i);
        f.x0 = std::min(f.x0, p.x()), f.x1 = std::max(f.x1, p.x()), f.y0 = std::min(f.y0, p.y()), f.y1 = std::max(f.y1, p.y());
    }
    return f;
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
    vis::Layer layer;
    layer.name = show.toStdString();
    layer.dataset = layerDataset;
    layer.technique = presentation == "vectors" ? vis::Technique::Glyphs : presentation == "tensors" ? vis::Technique::TensorGlyphs : vis::Technique::ColorMap;
    if (complex)
        layer.quantity.derivation = presentation == "vectors" ? "instantaneous" : "magnitude";
    // A colour map covers what lies under it: the studio's earlier layers on the same place would show
    // through it in stripes (its region datasets lie on one surface), so they are hidden. They stay in the
    // stack. Vectors and tensors are drawn over what is shown.
    if (layer.technique == vis::Technique::ColorMap) {
        const auto box = footprint(workspace->registry().field(layerDataset));
        const std::string group = prefix.toStdString() + "/";
        for (const vis::Layer& other : workspace->stack().layers())
            if (other.visible && other.dataset.rfind(group, 0) == 0) {
                const auto under = footprint(workspace->registry().field(other.dataset));
                if (box && under && box->x0 < under->x1 && under->x0 < box->x1 && box->y0 < under->y1 && under->y0 < box->y1)
                    workspace->setLayerVisible(other.id, false);
            }
    }
    auto added = workspace->addLayer(layer);
    if (!added)
        return Result<QStringList>::failure(added.message());
    return ids;
}
