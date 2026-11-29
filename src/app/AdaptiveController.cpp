#include "AdaptiveController.h"

#include "DocumentController.h"

#include "services/Services.h"

using nlohmann::json;
using resonant::Result;

AdaptiveController::AdaptiveController(DocumentController* document, QObject* parent) : QObject(parent), document_(document)
{
    connect(document_, &DocumentController::projectReplaced, this, &AdaptiveController::modelChanged);
    connect(document_, &DocumentController::documentStateChanged, this, &AdaptiveController::modelChanged);
}

json AdaptiveController::catalog() const
{
    auto c = document_->services().adaptive.describe(DocumentController::guiContext());
    return c ? c.value() : json::object();
}

json AdaptiveController::studies() const
{
    auto s = document_->services().adaptive.studies(DocumentController::guiContext());
    return s ? s.value() : json::array();
}

Result<json> AdaptiveController::run(const json& study)
{
    auto r = document_->services().adaptive.run(DocumentController::guiContext(), study);
    if (!r)
        return Result<json>::failure(r.error().message);
    return r.value();
}

Result<QString> AdaptiveController::save(const json& study)
{
    auto m = document_->services().adaptive.setStudy(DocumentController::guiContext(), study);
    if (!m)
        return Result<QString>::failure(m.error().message);
    emit modelChanged();
    return QString::fromStdString(study.value("id", std::string()));
}

Result<QString> AdaptiveController::remove(const QString& id)
{
    auto m = document_->services().adaptive.deleteStudy(DocumentController::guiContext(), id.toStdString());
    if (!m)
        return Result<QString>::failure(m.error().message);
    emit modelChanged();
    return id;
}
