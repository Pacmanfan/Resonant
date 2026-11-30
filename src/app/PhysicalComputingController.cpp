#include "PhysicalComputingController.h"

#include "DocumentController.h"

#include "services/Services.h"

using nlohmann::json;
using resonant::Result;

PhysicalComputingController::PhysicalComputingController(DocumentController* document, QObject* parent) : QObject(parent), document_(document)
{
    connect(document_, &DocumentController::projectReplaced, this, &PhysicalComputingController::modelChanged);
    connect(document_, &DocumentController::documentStateChanged, this, &PhysicalComputingController::modelChanged);
}

json PhysicalComputingController::catalog() const
{
    auto c = document_->services().computing.describe(DocumentController::guiContext());
    return c ? c.value() : json::object();
}

json PhysicalComputingController::designs() const
{
    auto d = document_->services().computing.designs(DocumentController::guiContext());
    return d ? d.value() : json::array();
}

Result<json> PhysicalComputingController::validate(const json& design)
{
    auto r = document_->services().computing.validate(DocumentController::guiContext(), design);
    if (!r)
        return Result<json>::failure(r.error().message);
    return r.value();
}

Result<json> PhysicalComputingController::run(const json& request)
{
    auto r = document_->services().computing.run(DocumentController::guiContext(), request);
    if (!r)
        return Result<json>::failure(r.error().message);
    return r.value();
}

Result<json> PhysicalComputingController::views(const json& result)
{
    auto r = document_->services().computing.views(DocumentController::guiContext(), result);
    if (!r)
        return Result<json>::failure(r.error().message);
    return r.value();
}

Result<QString> PhysicalComputingController::save(const json& design)
{
    auto m = document_->services().computing.setDesign(DocumentController::guiContext(), design);
    if (!m)
        return Result<QString>::failure(m.error().message);
    emit modelChanged();
    return QString::fromStdString(design.value("id", std::string()));
}

Result<QString> PhysicalComputingController::remove(const QString& id)
{
    auto m = document_->services().computing.deleteDesign(DocumentController::guiContext(), id.toStdString());
    if (!m)
        return Result<QString>::failure(m.error().message);
    emit modelChanged();
    return id;
}
