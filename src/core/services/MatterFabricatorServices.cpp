// The Matter Fabricator Studio as a service (REQ-CHAT-20261130-018, RES-VMF-052): the catalog, the experiments and
// target designs a project keeps, the plate's modes and a run by name. A run and the modes read the project and
// change nothing; storing and deleting are undoable changes.
#include "services/Services.h"

#include "coupling/MatterFabricator.h"
#include "project/ProjectSerializer.h"

namespace resonant::services {

using nlohmann::json;

namespace {

// The experiment a request names ("experiment": id) or states ("inline": definition).
Outcome<coupling::MatterExperiment> experimentOf(const json& request, const coupling::MatterFabricatorWorkspace& workspace)
{
    if (request.contains("inline")) {
        auto e = coupling::MatterExperiment::fromJson(request["inline"]);
        if (!e)
            return invalid(e.message(), "inline");
        return e.take();
    }
    const std::string id = request.value("experiment", std::string());
    if (id.empty())
        return invalid("name an experiment (\"experiment\") or state one (\"inline\")", "experiment");
    if (const coupling::MatterExperiment* e = workspace.experiment(id))
        return *e;
    return ServiceError::make(ErrorCode::NotFound, "the project has no matter-fabricator experiment '" + id + "'");
}

}  // namespace

Outcome<Mutation> MatterFabricatorService::change(const CallContext& c, const std::string& operation, const std::string& description,
                                                  const std::function<Outcome<bool>(coupling::MatterFabricatorWorkspace&)>& apply)
{
    if (auto a = s_.authorize(c, Permission::Modify); !a)
        return a.error();
    auto copy = deserializeProject(serializeProject(s_.project()));
    if (!copy)
        return ServiceError::make(ErrorCode::Internal, "the project could not be copied: " + copy.message());
    Project& changed = *copy.value().project;
    auto w = coupling::matterFabricatorWorkspaceOf(changed);
    if (!w)
        return invalid(w.message(), "project");
    coupling::MatterFabricatorWorkspace workspace = w.take();
    auto ok = apply(workspace);
    if (!ok)
        return ok.error();
    coupling::storeMatterFabricatorWorkspace(changed, workspace);
    return s_.applyCopy(c, operation, changed, description);
}

Outcome<json> MatterFabricatorService::catalog(const CallContext& c)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    return coupling::matterFabricatorCatalog(&s_.project());
}

Outcome<json> MatterFabricatorService::workspace(const CallContext& c)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto w = coupling::matterFabricatorWorkspaceOf(s_.project());
    if (!w)
        return invalid(w.message(), "project");
    const json j = w.value().toJson();
    return json{{"experiments", j["experiments"]}, {"targets", j["targets"]}};
}

Outcome<json> MatterFabricatorService::plateModes(const CallContext& c, const json& request)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto w = coupling::matterFabricatorWorkspaceOf(s_.project());
    if (!w)
        return invalid(w.message(), "project");
    auto e = experimentOf(request, w.value());
    if (!e)
        return e.error();
    auto modes = coupling::chladniPlateModes(e.value(), &s_.project(), request.value("count", 8));
    if (!modes)
        return invalid(modes.message(), "experiment");
    return json{{"experiment", e.value().id}, {"frequencies", modes.value()}, {"unit", "Hz"}};
}

Outcome<json> MatterFabricatorService::run(const CallContext& c, const json& request)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto w = coupling::matterFabricatorWorkspaceOf(s_.project());
    if (!w)
        return invalid(w.message(), "project");
    auto e = experimentOf(request, w.value());
    if (!e)
        return e.error();
    auto r = coupling::runMatterExperiment(e.value(), w.value(), &s_.project());
    if (!r)
        return invalid(r.message(), "experiment");
    const coupling::MatterRun& run = r.value();
    json datasets = json::array();
    for (const auto& [id, d] : run.fields)
        datasets.push_back({{"id", id}, {"kind", "field"}, {"name", d->name}, {"frames", d->frameCount()}, {"quantity", d->metadata.quantity.name},
                            {"unit", d->metadata.quantity.unit}});
    for (const auto& [id, d] : run.particles)
        datasets.push_back({{"id", id}, {"kind", "particles"}, {"name", d->name}, {"frames", d->frames.size()},
                            {"particles", d->frames.empty() ? 0 : d->frames.front().count}});
    json layers = json::array();
    for (const auto& l : run.layers)
        layers.push_back({{"id", l.id}, {"name", l.name}, {"technique", std::string(visualization::toString(l.technique))}, {"dataset", l.dataset}});
    json marks = json::array();
    for (const auto& [name, at] : run.marks)
        marks.push_back({{"phase", name}, {"start", at}});
    json out = run.summary;
    out["datasets"] = datasets;
    out["layers"] = layers;
    out["playback"] = {{"start", run.startTime}, {"end", run.endTime}, {"time", run.timeScale}, {"phases", marks}};
    return out;
}

Outcome<Mutation> MatterFabricatorService::setExperiment(const CallContext& c, const json& definition)
{
    auto e = coupling::MatterExperiment::fromJson(definition);
    if (!e)
        return invalid(e.message(), "experiment");
    if (e.value().id.empty())
        return invalid("an experiment in a project needs an id", "experiment.id");
    const coupling::MatterExperiment value = e.take();
    return change(c, "MatterFabricatorService.SetExperiment", "Set matter-fabricator experiment " + (value.name.empty() ? value.id : value.name),
                  [value](coupling::MatterFabricatorWorkspace& w) -> Outcome<bool> {
                      if (Status s = w.put(value); !s)
                          return invalid(s.message(), "experiment");
                      return true;
                  });
}

Outcome<Mutation> MatterFabricatorService::deleteExperiment(const CallContext& c, const std::string& id)
{
    if (id.empty())
        return invalid("name the experiment to delete", "experiment_id");
    return change(c, "MatterFabricatorService.DeleteExperiment", "Delete matter-fabricator experiment " + id,
                  [id](coupling::MatterFabricatorWorkspace& w) -> Outcome<bool> {
                      if (!w.removeExperiment(id))
                          return ServiceError::make(ErrorCode::NotFound, "the project has no matter-fabricator experiment '" + id + "'");
                      return true;
                  });
}

Outcome<Mutation> MatterFabricatorService::setTarget(const CallContext& c, const json& definition)
{
    auto t = coupling::TargetDesign::fromJson(definition);
    if (!t)
        return invalid(t.message(), "target");
    if (t.value().id.empty())
        return invalid("a target design in a project needs an id", "target.id");
    const coupling::TargetDesign value = t.take();
    return change(c, "MatterFabricatorService.SetTarget", "Set target design " + (value.name.empty() ? value.id : value.name),
                  [value](coupling::MatterFabricatorWorkspace& w) -> Outcome<bool> {
                      if (Status s = w.put(value); !s)
                          return invalid(s.message(), "target");
                      return true;
                  });
}

Outcome<Mutation> MatterFabricatorService::deleteTarget(const CallContext& c, const std::string& id)
{
    if (id.empty())
        return invalid("name the target design to delete", "target_id");
    return change(c, "MatterFabricatorService.DeleteTarget", "Delete target design " + id, [id](coupling::MatterFabricatorWorkspace& w) -> Outcome<bool> {
        if (!w.removeTarget(id))
            return ServiceError::make(ErrorCode::NotFound, "the project has no target design '" + id + "'");
        return true;
    });
}

}  // namespace resonant::services
