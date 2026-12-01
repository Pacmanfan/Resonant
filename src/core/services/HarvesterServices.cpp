// The energy harvester as a service (Prompt 33 stage 6, REQ-CHAT-20261128-119, RES-REH-034): the catalog, the devices and
// revisions a project keeps, and every evaluation by name. Evaluations read the project and change nothing; storing a
// device or keeping a revision is an undoable change.
#include "services/Services.h"

#include "coupling/EnergyHarvesterWorkspace.h"
#include "coupling/HarvesterOperations.h"
#include "project/ProjectSerializer.h"

#include <algorithm>

namespace resonant::services {

using nlohmann::json;

Outcome<Mutation> EnergyHarvesterService::change(const CallContext& c, const std::string& operation, const std::string& description,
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

Outcome<json> EnergyHarvesterService::catalog(const CallContext& c)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    return coupling::harvesterCatalog();
}

Outcome<json> EnergyHarvesterService::devices(const CallContext& c)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto w = coupling::harvesterWorkspaceOf(s_.project());
    if (!w)
        return invalid(w.message(), "project");
    json devices = json::array(), revisions = json::array();
    for (const auto& d : w.value().devices)
        devices.push_back(d.toJson());
    for (const auto& r : w.value().revisions)
        revisions.push_back(r.toJson());
    return json{{"devices", devices}, {"revisions", revisions}};
}

Outcome<json> EnergyHarvesterService::evaluate(const CallContext& c, const json& request)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto r = coupling::evaluateHarvester(request, &s_.project());
    if (!r)
        return invalid(r.message(), "request");
    return r.take();
}

Outcome<Mutation> EnergyHarvesterService::setDevice(const CallContext& c, const json& definition)
{
    auto device = coupling::HarvesterDevice::fromJson(definition);
    if (!device)
        return invalid(device.message(), "device");
    if (device.value().id.empty())
        return invalid("an energy harvester in a project needs an id", "device.id");
    const coupling::HarvesterDevice value = device.take();
    return change(c, "EnergyHarvesterService.SetDevice", "Set energy harvester " + (value.name.empty() ? value.id : value.name),
                  [value](Project& p) -> Outcome<bool> {
                      auto w = coupling::harvesterWorkspaceOf(p);
                      if (!w)
                          return invalid(w.message(), "project");
                      coupling::HarvesterWorkspace workspace = w.take();
                      if (Status s = workspace.put(value); !s)
                          return invalid(s.message(), "device");
                      coupling::storeHarvesterWorkspace(p, workspace);
                      return true;
                  });
}

Outcome<Mutation> EnergyHarvesterService::deleteDevice(const CallContext& c, const std::string& id)
{
    if (id.empty())
        return invalid("name the device to delete", "device_id");
    return change(c, "EnergyHarvesterService.DeleteDevice", "Delete energy harvester " + id, [id](Project& p) -> Outcome<bool> {
        auto w = coupling::harvesterWorkspaceOf(p);
        if (!w)
            return invalid(w.message(), "project");
        coupling::HarvesterWorkspace workspace = w.take();
        const auto before = workspace.devices.size();
        workspace.devices.erase(std::remove_if(workspace.devices.begin(), workspace.devices.end(), [&](const auto& d) { return d.id == id; }),
                                workspace.devices.end());
        if (workspace.devices.size() == before)
            return ServiceError::make(ErrorCode::NotFound, "the project has no energy harvester '" + id + "'");
        coupling::storeHarvesterWorkspace(p, workspace);
        return true;
    });
}

Outcome<Mutation> EnergyHarvesterService::keepRevision(const CallContext& c, const json& request)
{
    // {"id", "label", "device": "<id>" | "inline": {...}, "changes": {...}, "stages": {...}, "parent", "provenance"}
    const std::string id = request.value("id", std::string());
    if (id.empty())
        return invalid("a revision needs an id", "id");
    json evaluation = request;
    evaluation["operation"] = "stages";
    auto described = coupling::evaluateHarvester(evaluation, &s_.project());
    if (!described)
        return invalid(described.message(), "request");
    auto device = coupling::HarvesterDevice::fromJson(described.value()["definition"]);
    if (!device)
        return invalid(device.message(), "device");
    coupling::HarvesterRevision r{id, request.value("label", id), request.value("parent", std::string()), request.value("provenance", std::string("manual edit")),
                                  device.take()};
    return change(c, "EnergyHarvesterService.KeepRevision", "Keep energy-harvester revision " + id, [r](Project& p) -> Outcome<bool> {
        auto w = coupling::harvesterWorkspaceOf(p);
        if (!w)
            return invalid(w.message(), "project");
        coupling::HarvesterWorkspace workspace = w.take();
        if (Status s = workspace.keep(r); !s)
            return invalid(s.message(), "revision");
        coupling::storeHarvesterWorkspace(p, workspace);
        return true;
    });
}

}  // namespace resonant::services
