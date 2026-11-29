#include "coupling/ElectricBellWorkspace.h"

#include "project/Project.h"

#include <set>

namespace resonant::coupling {

using nlohmann::json;

const ElectricBellSystem* BellWorkspace::find(const std::string& id) const
{
    for (const auto& s : systems)
        if (s.id == id)
            return &s;
    return nullptr;
}

ElectricBellSystem* BellWorkspace::find(const std::string& id)
{
    for (auto& s : systems)
        if (s.id == id)
            return &s;
    return nullptr;
}

Status BellWorkspace::put(const ElectricBellSystem& system)
{
    if (system.id.empty())
        return Status::failure("an electric-bell system in a project needs an id");
    if (Status v = system.validate(); !v)
        return v;
    if (ElectricBellSystem* existing = find(system.id))
        *existing = system;
    else
        systems.push_back(system);
    return Status::success();
}

Status BellWorkspace::validate() const
{
    std::set<std::string> ids;
    for (const auto& s : systems) {
        if (s.id.empty() || !ids.insert(s.id).second)
            return Status::failure("electric-bell systems need unique ids");
        if (Status v = s.validate(); !v)
            return Status::failure("the system '" + s.id + "': " + v.message());
    }
    return Status::success();
}

Result<BellWorkspace> bellWorkspaceOf(const Project& project)
{
    using R = Result<BellWorkspace>;
    BellWorkspace w;
    if (!project.extensions.contains(kBellExtension))
        return w;
    const json& doc = project.extensions[kBellExtension];
    if (!doc.is_object() || doc.value("format", std::string()) != kBellWorkspaceFormat)
        return R::failure("the project's electric-bell data has an unknown format");
    if (doc.value("version", 1) != 1)
        return R::failure("the project's electric-bell data has an unknown version");
    const json systems = doc.value("systems", json::array());
    for (const json& s : systems) {
        auto parsed = ElectricBellSystem::fromJson(s);
        if (!parsed.ok())
            return R::failure(parsed.message());
        w.systems.push_back(parsed.take());
    }
    if (Status v = w.validate(); !v)
        return R::failure(v.message());
    return w;
}

void storeBellWorkspace(Project& project, const BellWorkspace& w)
{
    if (w.systems.empty()) {
        project.extensions.erase(kBellExtension);
        return;
    }
    json systems = json::array();
    for (const auto& s : w.systems)
        systems.push_back(s.toJson());
    project.extensions[kBellExtension] = {{"format", kBellWorkspaceFormat}, {"version", 1}, {"systems", systems}};
}

}  // namespace resonant::coupling
