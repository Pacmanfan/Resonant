#include "ElectricBellController.h"

#include "DocumentController.h"

#include "services/Services.h"

using nlohmann::json;
using resonant::Result;
using resonant::Status;

ElectricBellController::ElectricBellController(DocumentController* document, QObject* parent) : QObject(parent), document_(document)
{
    connect(document_, &DocumentController::projectReplaced, this, &ElectricBellController::modelChanged);
    connect(document_, &DocumentController::documentStateChanged, this, &ElectricBellController::modelChanged);
}

json ElectricBellController::catalog() const
{
    auto c = document_->services().electricBell.catalog(DocumentController::guiContext());
    return c ? c.value() : json::object();
}

json ElectricBellController::systems() const
{
    auto w = document_->services().electricBell.systems(DocumentController::guiContext());
    return w ? w.value().value("systems", json::array()) : json::array();
}

json ElectricBellController::revisions() const
{
    auto w = document_->services().electricBell.systems(DocumentController::guiContext());
    return w ? w.value().value("revisions", json::array()) : json::array();
}

Result<json> ElectricBellController::evaluate(const json& request) const
{
    auto r = document_->services().electricBell.evaluate(DocumentController::guiContext(), request);
    if (!r)
        return Result<json>::failure(r.error().message);
    return r.value();
}

Status ElectricBellController::setSystem(const json& definition)
{
    auto m = document_->services().electricBell.setSystem(DocumentController::guiContext(), definition);
    if (!m)
        return Status::failure(m.error().message);
    return Status::success();
}

Status ElectricBellController::addReference()
{
    const json catalog = this->catalog();
    if (!catalog.contains("reference"))
        return Status::failure("the catalog carries no reference system");
    return setSystem(catalog["reference"]);
}

Status ElectricBellController::keepRevision(const json& request)
{
    auto m = document_->services().electricBell.keepRevision(DocumentController::guiContext(), request);
    if (!m)
        return Status::failure(m.error().message);
    return Status::success();
}
