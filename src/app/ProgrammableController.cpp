#include "ProgrammableController.h"

#include "DocumentController.h"

#include "services/Services.h"

using nlohmann::json;
using resonant::Result;

ProgrammableController::ProgrammableController(DocumentController* document, QObject* parent) : QObject(parent), document_(document)
{
    connect(document_, &DocumentController::projectReplaced, this, &ProgrammableController::modelChanged);
    connect(document_, &DocumentController::documentStateChanged, this, &ProgrammableController::modelChanged);
}

json ProgrammableController::catalog() const
{
    auto c = document_->services().programmable.catalog(DocumentController::guiContext());
    return c ? c.value() : json::object();
}

json ProgrammableController::structures() const
{
    auto s = document_->services().programmable.structures(DocumentController::guiContext());
    return s ? s.value().value("structures", json::array()) : json::array();
}

Result<json> ProgrammableController::evaluate(const json& request) const
{
    auto r = document_->services().programmable.evaluate(DocumentController::guiContext(), request);
    if (!r)
        return Result<json>::failure(r.error().message);
    return r.value();
}

Result<QString> ProgrammableController::configure(const json& request)
{
    auto m = document_->services().programmable.configure(DocumentController::guiContext(), request);
    if (!m)
        return Result<QString>::failure(m.error().message);
    emit modelChanged();
    return QString::fromStdString(request.value("operation", std::string()));
}

Result<QString> ProgrammableController::edit(const json& request)
{
    auto m = document_->services().programmable.edit(DocumentController::guiContext(), request);
    if (!m)
        return Result<QString>::failure(m.error().message);
    emit modelChanged();
    return QString::fromStdString(request.value("operation", std::string()));
}

Result<json> ProgrammableController::perform(const json& request)
{
    auto r = document_->services().programmable.transition(DocumentController::guiContext(), request);
    if (!r)
        return Result<json>::failure(r.error().message);
    emit modelChanged();
    return r.value();
}
