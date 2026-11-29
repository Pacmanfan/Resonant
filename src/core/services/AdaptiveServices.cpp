// Adaptive-system studies as a service (REQ-CHAT-20261128-123, RES-ADS-006, ADR-000244), and
// the adaptive workspace (REQ-CHAT-20261128-131, RES-ADS-029): studies kept in the project
// extension "adaptive", every change one undoable step, and the plot data of a result.
#include "services/Services.h"

#include "coupling/AdaptiveStudies.h"
#include "coupling/AdaptiveViews.h"
#include "project/ProjectSerializer.h"

namespace resonant::services {

using nlohmann::json;

namespace {
json workspaceOf(const Project& p)
{
    json w = p.extensions.value(AdaptiveSystemsService::kExtension, json::object());
    if (!w.is_object() || w.empty())
        w = {{"format", "resonant.adaptive"}, {"version", 1}, {"studies", json::array()}};
    if (!w.contains("studies") || !w["studies"].is_array())
        w["studies"] = json::array();
    return w;
}
}  // namespace

Outcome<Mutation> AdaptiveSystemsService::change(const CallContext& c, const std::string& operation, const std::string& description,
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

Outcome<json> AdaptiveSystemsService::describe(const CallContext& c)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    return coupling::adaptiveCatalog();
}

Outcome<json> AdaptiveSystemsService::run(const CallContext& c, const json& study)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    if (Status s = coupling::validateAdaptiveStudy(study); !s)
        return invalid(s.message(), "study");
    auto r = coupling::runAdaptiveStudy(study, nullptr);
    if (!r)
        return invalid(r.message(), "study");
    return r.take();
}

Outcome<json> AdaptiveSystemsService::studies(const CallContext& c)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    return workspaceOf(s_.project())["studies"];
}

Outcome<Mutation> AdaptiveSystemsService::setStudy(const CallContext& c, const json& study)
{
    if (!study.is_object() || !study.contains("id") || !study["id"].is_string() || study["id"].get<std::string>().empty())
        return invalid("a stored adaptive study needs an id", "study");
    if (Status v = coupling::validateAdaptiveStudy(study); !v)
        return invalid(v.message(), "study");
    const std::string id = study["id"].get<std::string>();
    return change(c, "AdaptiveSystemsService.SetStudy", "Set adaptive study " + study.value("name", id), [study, id](Project& p) -> Outcome<bool> {
        json w = workspaceOf(p);
        bool replaced = false;
        for (json& s : w["studies"])
            if (s.value("id", std::string()) == id) {
                s = study;
                replaced = true;
            }
        if (!replaced)
            w["studies"].push_back(study);
        p.extensions[kExtension] = w;
        return true;
    });
}

Outcome<Mutation> AdaptiveSystemsService::deleteStudy(const CallContext& c, const std::string& id)
{
    return change(c, "AdaptiveSystemsService.DeleteStudy", "Delete adaptive study " + id, [id](Project& p) -> Outcome<bool> {
        json w = workspaceOf(p);
        json kept = json::array();
        for (const json& s : w["studies"])
            if (s.value("id", std::string()) != id)
                kept.push_back(s);
        if (kept.size() == w["studies"].size())
            return notFound("there is no adaptive study '" + id + "'", "study", id);
        w["studies"] = kept;
        p.extensions[kExtension] = w;
        return true;
    });
}

Outcome<json> AdaptiveSystemsService::runStored(const CallContext& c, const std::string& id)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    const json workspace = workspaceOf(s_.project());  // named: a range-for over a member of a temporary would dangle
    for (const json& s : workspace["studies"])
        if (s.value("id", std::string()) == id)
            return run(c, s);
    return notFound("there is no adaptive study '" + id + "'", "study", id);
}

Outcome<json> AdaptiveSystemsService::views(const CallContext& c, const json& result)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    if (!result.is_object() || result.value("format", std::string()) != coupling::kAdaptiveResultFormat)
        return invalid("views are built from a result of an adaptive study (format resonant.adaptive-result)", "result");
    try {
        return coupling::toJson(coupling::adaptiveViews(result));
    } catch (const std::exception& e) {
        return invalid(std::string("the result is not complete: ") + e.what(), "result");
    }
}

}  // namespace resonant::services
