#include "DistributedController.h"

#include "DocumentController.h"
#include "SceneDatasets.h"

#include "services/Services.h"

using nlohmann::json;
using resonant::Result;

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
    return showSceneInViewport(visualization_, QStringLiteral("distributed/") + system, scene, show);
}
