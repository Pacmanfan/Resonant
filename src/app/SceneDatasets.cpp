#include "SceneDatasets.h"

#include "VisualizationWorkspace.h"

#include "visualization/DatasetJson.h"

using nlohmann::json;
using resonant::Result;
namespace vis = resonant::visualization;

Result<QStringList> showSceneInViewport(VisualizationWorkspace* workspace, const QString& prefix, const json& scene, const QString& show)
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
        workspace->registerField(id, std::make_shared<const vis::FieldDataset>(d.take()));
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
    auto added = workspace->addLayer(layer);
    if (!added)
        return Result<QStringList>::failure(added.message());
    return ids;
}
