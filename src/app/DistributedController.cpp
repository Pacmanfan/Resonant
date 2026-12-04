#include "DistributedController.h"

#include "DocumentController.h"
#include "VisualizationWorkspace.h"

#include "services/Services.h"
#include "visualization/DatasetJson.h"

using nlohmann::json;
using resonant::Result;
namespace vis = resonant::visualization;

DistributedController::DistributedController(DocumentController* document, QObject* parent) : QObject(parent), document_(document)
{
    connect(document_, &DocumentController::projectReplaced, this, &DistributedController::modelChanged);
    connect(document_, &DocumentController::documentStateChanged, this, &DistributedController::modelChanged);
}

json DistributedController::catalog() const
{
    auto c = document_->services().distributed.catalog(DocumentController::guiContext());
    return c ? c.value() : json::object();
}

json DistributedController::systems() const
{
    auto s = document_->services().distributed.systems(DocumentController::guiContext());
    return s ? s.value().value("systems", json::array()) : json::array();
}

Result<json> DistributedController::evaluate(const json& request) const
{
    auto r = document_->services().distributed.evaluate(DocumentController::guiContext(), request);
    if (!r)
        return Result<json>::failure(r.error().message);
    return r.value();
}

Result<QString> DistributedController::setSystem(const json& document)
{
    auto m = document_->services().distributed.setSystem(DocumentController::guiContext(), document);
    if (!m)
        return Result<QString>::failure(m.error().message);
    emit modelChanged();
    return QString::fromStdString(document.value("name", std::string()));
}

Result<QString> DistributedController::deleteSystem(const QString& id)
{
    auto m = document_->services().distributed.deleteSystem(DocumentController::guiContext(), id.toStdString());
    if (!m)
        return Result<QString>::failure(m.error().message);
    emit modelChanged();
    emit operationChanged();
    return id;
}

Result<QString> DistributedController::edit(const json& request)
{
    auto m = document_->services().distributed.edit(DocumentController::guiContext(), request);
    if (!m)
        return Result<QString>::failure(m.error().message);
    emit modelChanged();
    return QString::fromStdString(request.value("operation", std::string()));
}

Result<json> DistributedController::operate(const json& request)
{
    auto r = document_->services().distributed.operate(DocumentController::guiContext(), request);
    if (!r)
        return Result<json>::failure(r.error().message);
    emit operationChanged();
    return r.value();
}

Result<QStringList> DistributedController::showInViewport(const QString& system, const json& scene, const QString& show)
{
    if (!visualization_)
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
        const std::string id = "distributed/" + system.toStdString() + "/" + item.value("id", std::string());
        complex = complex || (QString::fromStdString(item.value("id", std::string())) == show && d.value().complex);
        visualization_->registerField(id, std::make_shared<const vis::FieldDataset>(d.take()));
        ids << QString::fromStdString(id);
        if (QString::fromStdString(item.value("id", std::string())) == show) {
            layerDataset = id;
            presentation = item.value("presentation", std::string());
        }
    }
    if (layerDataset.empty())
        return ids;
    if (presentation == "plot")
        return Result<QStringList>::failure("a series is plotted in the panel, not drawn in the viewport");
    vis::Layer layer;
    layer.name = show.toStdString();
    layer.dataset = layerDataset;
    layer.technique = presentation == "vectors" ? vis::Technique::Glyphs : vis::Technique::ColorMap;
    if (complex)
        layer.quantity.derivation = presentation == "vectors" ? "instantaneous" : "magnitude";
    auto added = visualization_->addLayer(layer);
    if (!added)
        return Result<QStringList>::failure(added.message());
    return ids;
}
