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

const BellRevision* BellWorkspace::revision(const std::string& id) const
{
    for (const auto& r : revisions)
        if (r.id == id)
            return &r;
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

Status BellWorkspace::keep(const BellRevision& r)
{
    if (r.id.empty())
        return Status::failure("a revision needs an id");
    if (revision(r.id))
        return Status::failure("the revision '" + r.id + "' exists: a kept revision is never overwritten (store the change under a new id)");
    if (!r.parent.empty() && !revision(r.parent))
        return Status::failure("the revision '" + r.id + "' names a parent '" + r.parent + "' that is not kept");
    if (Status v = r.system.validate(); !v)
        return v;
    revisions.push_back(r);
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
    std::set<std::string> revisionIds;
    for (const auto& r : revisions) {
        if (r.id.empty() || !revisionIds.insert(r.id).second)
            return Status::failure("revisions need unique ids");
        if (!r.parent.empty() && !revisionIds.count(r.parent))
            return Status::failure("the revision '" + r.id + "' comes before its parent or names one that is not kept");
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
    const json revisions = doc.value("revisions", json::array());
    for (const json& r : revisions) {
        auto parsed = BellRevision::fromJson(r);
        if (!parsed.ok())
            return R::failure(parsed.message());
        w.revisions.push_back(parsed.take());
    }
    if (Status v = w.validate(); !v)
        return R::failure(v.message());
    return w;
}

void storeBellWorkspace(Project& project, const BellWorkspace& w)
{
    if (w.systems.empty() && w.revisions.empty()) {
        project.extensions.erase(kBellExtension);
        return;
    }
    json systems = json::array(), revisions = json::array();
    for (const auto& s : w.systems)
        systems.push_back(s.toJson());
    for (const auto& r : w.revisions)
        revisions.push_back(r.toJson());
    project.extensions[kBellExtension] = {{"format", kBellWorkspaceFormat}, {"version", 1}, {"systems", systems}, {"revisions", revisions}};
}

}  // namespace resonant::coupling
