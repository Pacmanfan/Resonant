#include "FpcmController.h"

#include "DocumentController.h"
#include "SceneDatasets.h"

#include "services/Services.h"

using nlohmann::json;
using resonant::Result;
using resonant::Status;

FpcmController::FpcmController(DocumentController* document, QObject* parent) : QObject(parent), document_(document)
{
    connect(document_, &DocumentController::projectReplaced, this, &FpcmController::modelChanged);
    connect(document_, &DocumentController::documentStateChanged, this, &FpcmController::modelChanged);
}

json FpcmController::catalog() const
{
    auto c = document_->services().fpcm.catalog(DocumentController::guiContext());
    return c ? c.value() : json::object();
}

json FpcmController::workspace() const
{
    auto w = document_->services().fpcm.workspace(DocumentController::guiContext());
    return w ? w.value() : json::object();
}

Result<json> FpcmController::evaluate(const json& request) const
{
    auto r = document_->services().fpcm.evaluate(DocumentController::guiContext(), request);
    if (!r)
        return Result<json>::failure(r.error().message);
    return r.value();
}

Result<QString> FpcmController::edit(const json& request)
{
    auto m = document_->services().fpcm.edit(DocumentController::guiContext(), request);
    if (!m)
        return Result<QString>::failure(m.error().message);
    emit modelChanged();
    return QString::fromStdString(request.value("operation", std::string()));
}

Result<QString> FpcmController::start(const json& request)
{
    auto j = document_->services().fpcm.start(DocumentController::guiContext(), request);
    if (!j)
        return Result<QString>::failure(j.error().message);
    return QString::fromStdString(j.value().id);
}

json FpcmController::job(const QString& id) const
{
    auto v = document_->services().jobs.get(DocumentController::guiContext(), id.toStdString());
    if (!v)
        return {{"state", "unknown"}, {"error", v.error().message}};
    json out{{"state", v.value().state}, {"progress", v.value().progress}, {"resultIds", v.value().resultIds}};
    if (v.value().error)
        out["error"] = v.value().error->message;
    return out;
}

Result<json> FpcmController::result(const QString& resultId) const
{
    auto r = document_->services().fpcm.result(DocumentController::guiContext(), resultId.toStdString());
    if (!r)
        return Result<json>::failure(r.error().message);
    return r.value();
}

Status FpcmController::cancel(const QString& id)
{
    auto v = document_->services().jobs.cancel(DocumentController::guiContext(), id.toStdString());
    return v ? Status::success() : Status::failure(v.error().message);
}

Result<QStringList> FpcmController::showInViewport(const json& scene, const QString& show)
{
    return showSceneInViewport(visualization_, QStringLiteral("fpcm"), scene, show);
}
