#include "EnergyHarvesterController.h"

#include "DocumentController.h"

#include "coupling/HarvesterLaboratory.h"
#include "coupling/HarvesterOptimization.h"
#include "optimization/Persistence.h"
#include "services/Services.h"

using nlohmann::json;
using resonant::Result;
using resonant::Status;

EnergyHarvesterController::EnergyHarvesterController(DocumentController* document, QObject* parent) : QObject(parent), document_(document)
{
    connect(document_, &DocumentController::projectReplaced, this, &EnergyHarvesterController::modelChanged);
    connect(document_, &DocumentController::documentStateChanged, this, &EnergyHarvesterController::modelChanged);
}

json EnergyHarvesterController::catalog() const
{
    auto c = document_->services().energyHarvester.catalog(DocumentController::guiContext());
    return c ? c.value() : json::object();
}

json EnergyHarvesterController::devices() const
{
    auto w = document_->services().energyHarvester.devices(DocumentController::guiContext());
    return w ? w.value().value("devices", json::array()) : json::array();
}

json EnergyHarvesterController::revisions() const
{
    auto w = document_->services().energyHarvester.devices(DocumentController::guiContext());
    return w ? w.value().value("revisions", json::array()) : json::array();
}

Result<json> EnergyHarvesterController::evaluate(const json& request) const
{
    auto r = document_->services().energyHarvester.evaluate(DocumentController::guiContext(), request);
    if (!r)
        return Result<json>::failure(r.error().message);
    return r.value();
}

Status EnergyHarvesterController::setDevice(const json& definition)
{
    auto m = document_->services().energyHarvester.setDevice(DocumentController::guiContext(), definition);
    if (!m)
        return Status::failure(m.error().message);
    return Status::success();
}

Status EnergyHarvesterController::addReference()
{
    const json catalog = this->catalog();
    if (!catalog.contains("reference"))
        return Status::failure("the catalog carries no reference device");
    return setDevice(catalog["reference"]);
}

Status EnergyHarvesterController::keepRevision(const json& request)
{
    auto m = document_->services().energyHarvester.keepRevision(DocumentController::guiContext(), request);
    if (!m)
        return Status::failure(m.error().message);
    return Status::success();
}

json EnergyHarvesterController::optimizationProblems() const
{
    json out = json::array();
    for (const auto& p : resonant::optimization::workspaceOf(document_->project()).problems)
        if (p.adapterId == resonant::coupling::kHarvesterAdapterId)
            out.push_back({{"id", p.id}, {"name", p.name}, {"algorithm", p.algorithm.algorithm}, {"variables", p.space.variables.size()},
                           {"objectives", p.objectives.size()}, {"constraints", p.constraints.size()}});
    return out;
}

json EnergyHarvesterController::optimizationRuns() const
{
    // Each run of a harvester problem: its candidates in the order evaluated (the history), the best, why it ended.
    json out = json::array();
    for (const auto& r : resonant::optimization::workspaceOf(document_->project()).runs) {
        if (r.problem.value("adapter", std::string()) != resonant::coupling::kHarvesterAdapterId)
            continue;
        json history = json::array();
        for (const auto& c : r.candidates)
            history.push_back({{"id", c.id}, {"feasible", c.feasible}, {"objectives", c.objectiveValues}});
        json j = {{"id", r.runId},
                  {"problem", r.problem.value("id", std::string())},
                  {"algorithm", r.algorithm},
                  {"candidates", r.candidates.size()},
                  {"termination", r.termination.reason},
                  {"history", history}};
        if (r.best) {
            j["best"] = r.candidates[*r.best].id;
            j["bestValues"] = r.candidates[*r.best].objectiveValues;
        }
        out.push_back(j);
    }
    return out;
}

json EnergyHarvesterController::validationStatus(const std::string& deviceId) const
{
    return resonant::coupling::harvesterValidationStatus(document_->project(), deviceId).toJson();
}
