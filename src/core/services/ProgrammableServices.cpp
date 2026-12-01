// Programmable structures as a service (REQ-CHAT-20261128-140, RES-PGM-040): the structures a
// project keeps, every evaluation by name, design edits and state changes. Evaluations read the
// project and change nothing; every change is an undoable change of the project, made by the
// same core functions - and checks - as the workspace's.
#include "services/Services.h"

#include "coupling/ProgrammableOperations.h"
#include "coupling/ProgrammableSceneSync.h"
#include "programmable/Serialization.h"
#include "project/ProjectSerializer.h"

namespace resonant::services {

using nlohmann::json;
using namespace programmable;

Outcome<Mutation> ProgrammableStructureService::change(const CallContext& c, const std::string& operation, const std::string& description,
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

namespace {

// Replaces one structure of a project with its changed version.
Outcome<bool> replace(Project& p, const Structure& s)
{
    if (Status st = storeStructure(p, s); !st)
        return invalid(st.message(), "structure");
    return true;
}

Outcome<Structure> stored(const Project& p, const std::string& id)
{
    auto all = structuresOf(p);
    if (!all)
        return invalid(all.message(), "project");
    for (const Structure& s : all.value())
        if (s.id == id)
            return s;
    return ServiceError::make(ErrorCode::NotFound, "the project has no programmable structure '" + id + "'");
}

}  // namespace

Outcome<json> ProgrammableStructureService::catalog(const CallContext& c)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    return coupling::programmableCatalog();
}

Outcome<json> ProgrammableStructureService::structures(const CallContext& c)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto all = structuresOf(s_.project());
    if (!all)
        return invalid(all.message(), "project");
    json list = json::array();
    for (const Structure& s : all.value())
        list.push_back(toJson(s));
    return json{{"structures", list}};
}

Outcome<json> ProgrammableStructureService::evaluate(const CallContext& c, const json& request)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto r = coupling::evaluateProgrammable(request, &s_.project());
    if (!r)
        return invalid(r.message(), "request");
    return r.take();
}

Outcome<Mutation> ProgrammableStructureService::setStructure(const CallContext& c, const json& document)
{
    auto s = structureFromJson(document);
    if (!s)
        return invalid(s.message(), "structure");
    const Structure value = s.take();
    return change(c, "ProgrammableStructureService.SetStructure", "Set programmable structure " + (value.name.empty() ? value.id : value.name),
                  [value](Project& p) { return replace(p, value); });
}

Outcome<Mutation> ProgrammableStructureService::deleteStructure(const CallContext& c, const std::string& id)
{
    if (id.empty())
        return invalid("name the structure to delete", "structure_id");
    return change(c, "ProgrammableStructureService.DeleteStructure", "Delete programmable structure " + id, [id](Project& p) -> Outcome<bool> {
        if (Status st = removeStructure(p, id); !st)
            return ServiceError::make(ErrorCode::NotFound, st.message());
        return true;
    });
}

Outcome<Mutation> ProgrammableStructureService::edit(const CallContext& c, const json& request)
{
    const std::string id = request.value("structure", std::string());
    const std::string op = request.value("operation", std::string());
    return change(c, "ProgrammableStructureService.EditStructure", "Edit programmable structure " + id + " (" + op + ")",
                  [id, request](Project& p) -> Outcome<bool> {
                      auto s = stored(p, id);
                      if (!s)
                          return s.error();
                      auto edited = coupling::editProgrammable(s.value(), request);
                      if (!edited)
                          return invalid(edited.message(), "edit");
                      return replace(p, edited.value());
                  });
}

Outcome<Mutation> ProgrammableStructureService::configure(const CallContext& c, const json& request)
{
    const std::string id = request.value("structure", std::string());
    const std::string op = request.value("operation", std::string());
    return change(c, "ProgrammableStructureService.ConfigureStructure", "Configure programmable structure " + id + " (" + op + ")",
                  [id, request](Project& p) -> Outcome<bool> {
                      auto s = stored(p, id);
                      if (!s)
                          return s.error();
                      if (request.value("operation", std::string()) == "showInScene") {
                          // The scene shows a state: the current one, a configuration or a given state.
                          Structure shown = s.value();
                          ConfigurationState state = shown.current;
                          if (request.contains("configuration")) {
                              const Configuration* cfg = shown.configuration(request.at("configuration").get<std::string>());
                              if (!cfg)
                                  return invalid("no configuration " + request.at("configuration").get<std::string>(), "configuration");
                              state = cfg->state;
                          } else if (request.contains("state")) {
                              auto st = stateFromJson(request.at("state"));
                              if (!st)
                                  return invalid(st.message(), "state");
                              state = st.take();
                          }
                          if (Status st = coupling::syncScene(p, shown, state); !st)
                              return invalid(st.message(), "scene");
                          return replace(p, shown);
                      }
                      auto changed = coupling::configureProgrammable(s.value(), request);
                      if (!changed)
                          return invalid(changed.message(), "request");
                      return replace(p, changed.value());
                  });
}

Outcome<json> ProgrammableStructureService::transition(const CallContext& c, const json& request)
{
    const std::string id = request.value("structure", std::string());
    json result;
    auto m = change(c, "ProgrammableStructureService.PerformTransition", "Move programmable structure " + id + " to " + request.value("to", std::string()),
                    [id, request, &result](Project& p) -> Outcome<bool> {
                        auto s = stored(p, id);
                        if (!s)
                            return s.error();
                        auto moved = coupling::performProgrammable(s.value(), request);
                        if (!moved)
                            return invalid(moved.message(), "transition");
                        result = moved.value().second;
                        return replace(p, moved.value().first);
                    });
    if (!m)
        return m.error();
    return json{{"transition", result}, {"undoable", true}};
}

}  // namespace resonant::services
