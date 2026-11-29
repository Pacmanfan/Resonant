// The Electric Bell as a service (REQ-CHAT-20261128-069, RES-BELL-031): the catalog, the bell systems
// and revisions a project keeps, and every evaluation by name. Evaluations read the project and
// change nothing; storing a system or keeping a revision is an undoable change.
#include "services/Services.h"

#include "coupling/ElectricBellOperations.h"
#include "coupling/ElectricBellStudies.h"
#include "coupling/ElectricBellWorkspace.h"
#include "project/ProjectSerializer.h"

#include <algorithm>

namespace resonant::services {

using nlohmann::json;

// An undoable change: the edit is made on a copy of the project, which then replaces it.
Outcome<Mutation> ElectricBellService::change(const CallContext& c, const std::string& operation, const std::string& description,
                                              const std::function<Outcome<bool>(Project&)>& apply)
{
    if (auto a = s_.authorize(c, Permission::Modify); !a)
        return a.error();
    auto copy = deserializeProject(serializeProject(s_.project()));
    if (!copy)
        return ServiceError::make(ErrorCode::Internal, "the project could not be copied: " + copy.message());
    Project& changed = *copy.value().project;
    auto ok = apply(changed);
    if (!ok)
        return ok.error();
    return s_.applyCopy(c, operation, changed, description);
}

Outcome<json> ElectricBellService::catalog(const CallContext& c)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    return coupling::bellCatalog();
}

Outcome<json> ElectricBellService::systems(const CallContext& c)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto w = coupling::bellWorkspaceOf(s_.project());
    if (!w)
        return invalid(w.message(), "project");
    json systems = json::array(), revisions = json::array();
    for (const auto& s : w.value().systems)
        systems.push_back(s.toJson());
    for (const auto& r : w.value().revisions)
        revisions.push_back(r.toJson());
    return json{{"systems", systems}, {"revisions", revisions}};
}

Outcome<json> ElectricBellService::evaluate(const CallContext& c, const json& request)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto r = coupling::evaluateBell(request, &s_.project());
    if (!r)
        return invalid(r.message(), "request");
    return r.take();
}

Outcome<Mutation> ElectricBellService::setSystem(const CallContext& c, const json& definition)
{
    auto system = coupling::ElectricBellSystem::fromJson(definition);
    if (!system)
        return invalid(system.message(), "system");
    if (system.value().id.empty())
        return invalid("an electric-bell system in a project needs an id", "system.id");
    const coupling::ElectricBellSystem value = system.take();
    return change(c, "ElectricBellService.SetSystem", "Set electric-bell system " + (value.name.empty() ? value.id : value.name),
                     [value](Project& p) -> Outcome<bool> {
                         auto w = coupling::bellWorkspaceOf(p);
                         if (!w)
                             return invalid(w.message(), "project");
                         coupling::BellWorkspace workspace = w.take();
                         if (Status s = workspace.put(value); !s)
                             return invalid(s.message(), "system");
                         coupling::storeBellWorkspace(p, workspace);
                         return true;
                     });
}

Outcome<Mutation> ElectricBellService::deleteSystem(const CallContext& c, const std::string& id)
{
    if (id.empty())
        return invalid("name the system to delete", "system_id");
    return change(c, "ElectricBellService.DeleteSystem", "Delete electric-bell system " + id, [id](Project& p) -> Outcome<bool> {
        auto w = coupling::bellWorkspaceOf(p);
        if (!w)
            return invalid(w.message(), "project");
        coupling::BellWorkspace workspace = w.take();
        const auto before = workspace.systems.size();
        workspace.systems.erase(std::remove_if(workspace.systems.begin(), workspace.systems.end(), [&](const auto& s) { return s.id == id; }),
                                workspace.systems.end());
        if (workspace.systems.size() == before)
            return ServiceError::make(ErrorCode::NotFound, "the project has no electric-bell system '" + id + "'");
        coupling::storeBellWorkspace(p, workspace);
        return true;
    });
}

Outcome<Mutation> ElectricBellService::keepRevision(const CallContext& c, const json& request)
{
    // {"id", "label", "system": "<id>" | "inline": {...}, "changes": {...}, "parent", "provenance", "fidelity", "modes"}
    const std::string id = request.value("id", std::string());
    if (id.empty())
        return invalid("a revision needs an id", "id");
    json evaluation = request;
    evaluation["operation"] = "describe";
    auto described = coupling::evaluateBell(evaluation, &s_.project());
    if (!described)
        return invalid(described.message(), "request");
    auto system = coupling::ElectricBellSystem::fromJson(described.value()["definition"]);
    if (!system)
        return invalid(system.message(), "system");
    coupling::BellSolveOptions options;
    options.fidelity = request.value("fidelity", std::string("reduced-order")) == "modal" ? coupling::BellFidelity::Modal : coupling::BellFidelity::ReducedOrder;
    options.modes = request.value("modes", 3);
    auto revision = coupling::makeRevision(id, request.value("label", id), system.value(), request.value("parent", std::string()),
                                           request.value("provenance", std::string("manual edit")), options);
    if (!revision)
        return invalid(revision.message(), "revision");
    const coupling::BellRevision value = revision.take();
    return change(c, "ElectricBellService.KeepRevision", "Keep electric-bell revision " + value.id, [value](Project& p) -> Outcome<bool> {
        auto w = coupling::bellWorkspaceOf(p);
        if (!w)
            return invalid(w.message(), "project");
        coupling::BellWorkspace workspace = w.take();
        if (Status s = workspace.keep(value); !s)
            return invalid(s.message(), "revision");
        coupling::storeBellWorkspace(p, workspace);
        return true;
    });
}

}  // namespace resonant::services
