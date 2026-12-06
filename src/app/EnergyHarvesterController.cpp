#include "EnergyHarvesterController.h"

#include "DocumentController.h"
#include "SceneDatasets.h"
#include "VisualizationWorkspace.h"

#include "coupling/HarvesterLaboratory.h"
#include "coupling/HarvesterOptimization.h"
#include "optimization/Persistence.h"
#include "services/Services.h"

#include <map>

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

Result<QStringList> EnergyHarvesterController::showInViewport(const json& scene, const QString& show)
{
    // The style's encoding says how each dataset is drawn.
    std::map<std::string, std::string> kinds;
    for (const json& e : scene.value("encodings", json::array()))
        kinds[e.value("id", std::string())] = e.value("kind", std::string());
    json drawn = scene;
    if (drawn.contains("items"))
        for (json& item : drawn["items"]) {
            const std::string kind = kinds[item.value("id", std::string())];
            const std::string where =
                item.contains("dataset") ? item["dataset"].value("geometry", json::object()).value("kind", std::string()) : std::string();
            // A series along an axis (a position or a frequency) is a curve, whatever its colour encoding; values at a
            // few points are read in the table; a displacement on the device is drawn as arrows (the viewport draws no
            // deformed geometry).
            item["presentation"] = where == "axis" || kind == "line" || kind == "bars" || kind == "flow" ? "plot"
                                   : where == "points"                                                   ? "table"
                                   : kind == "arrows" || kind == "deformation"                           ? "vectors"
                                                                                                         : "colours";
            // The beam's displacement is tens of micrometres on a 30 mm beam: its arrows are magnified to a quarter of
            // the beam, and the layer says by how much.
            if (kind == "deformation" && where != "axis")
                item["magnify"] = 0.25;
        }
    return showSceneInViewport(visualization_, QStringLiteral("harvester"), drawn, show);
}

QString EnergyHarvesterController::shownLayerName(const QString& show) const
{
    QString name = show;
    if (visualization_)
        for (const auto& layer : visualization_->stack().layers())
            if (layer.dataset == "harvester/" + show.toStdString())
                name = QString::fromStdString(layer.name);
    return name;
}
