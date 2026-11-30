#include "coupling/EnergyHarvesterWorkspace.h"

#include "project/Project.h"

#include <set>

namespace resonant::coupling {

using nlohmann::json;

json HarvesterRevision::toJson() const
{
    return {{"id", id}, {"label", label}, {"parent", parent}, {"provenance", provenance}, {"device", device.toJson()}};
}

Result<HarvesterRevision> HarvesterRevision::fromJson(const json& j)
{
    using R = Result<HarvesterRevision>;
    if (!j.is_object())
        return R::failure("a harvester revision is a JSON object");
    HarvesterRevision r;
    r.id = j.value("id", std::string());
    r.label = j.value("label", std::string());
    r.parent = j.value("parent", std::string());
    r.provenance = j.value("provenance", std::string());
    if (!j.contains("device"))
        return R::failure("the revision '" + r.id + "' has no device");
    auto device = HarvesterDevice::fromJson(j.at("device"));
    if (!device.ok())
        return R::failure("the revision '" + r.id + "': " + device.message());
    r.device = device.take();
    return r;
}

const HarvesterDevice* HarvesterWorkspace::find(const std::string& id) const
{
    for (const auto& d : devices)
        if (d.id == id)
            return &d;
    return nullptr;
}

const HarvesterRevision* HarvesterWorkspace::revision(const std::string& id) const
{
    for (const auto& r : revisions)
        if (r.id == id)
            return &r;
    return nullptr;
}

Status HarvesterWorkspace::put(const HarvesterDevice& device)
{
    if (device.id.empty())
        return Status::failure("an energy harvester in a project needs an id");
    if (Status v = device.validate(); !v)
        return v;
    for (auto& d : devices)
        if (d.id == device.id) {
            d = device;
            return Status::success();
        }
    devices.push_back(device);
    return Status::success();
}

Status HarvesterWorkspace::keep(const HarvesterRevision& r)
{
    if (r.id.empty())
        return Status::failure("a revision needs an id");
    if (revision(r.id))
        return Status::failure("the revision '" + r.id + "' exists: a kept revision is never overwritten (store the change under a new id)");
    if (!r.parent.empty() && !revision(r.parent))
        return Status::failure("the revision '" + r.id + "' names a parent '" + r.parent + "' that is not kept");
    if (Status v = r.device.validate(); !v)
        return v;
    revisions.push_back(r);
    return Status::success();
}

Status HarvesterWorkspace::validate() const
{
    std::set<std::string> ids;
    for (const auto& d : devices) {
        if (d.id.empty() || !ids.insert(d.id).second)
            return Status::failure("energy harvesters need unique ids");
        if (Status v = d.validate(); !v)
            return Status::failure("the harvester '" + d.id + "': " + v.message());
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

Result<HarvesterWorkspace> harvesterWorkspaceOf(const Project& project)
{
    using R = Result<HarvesterWorkspace>;
    HarvesterWorkspace w;
    if (!project.extensions.contains(kHarvesterExtension))
        return w;
    const json& doc = project.extensions[kHarvesterExtension];
    if (!doc.is_object() || doc.value("format", std::string()) != kHarvesterWorkspaceFormat)
        return R::failure("the project's energy-harvester data has an unknown format");
    if (doc.value("version", 1) != 1)
        return R::failure("the project's energy-harvester data has an unknown version");
    const json devices = doc.value("devices", json::array());
    for (const json& d : devices) {
        auto parsed = HarvesterDevice::fromJson(d);
        if (!parsed.ok())
            return R::failure(parsed.message());
        w.devices.push_back(parsed.take());
    }
    const json revisions = doc.value("revisions", json::array());
    for (const json& r : revisions) {
        auto parsed = HarvesterRevision::fromJson(r);
        if (!parsed.ok())
            return R::failure(parsed.message());
        w.revisions.push_back(parsed.take());
    }
    if (Status v = w.validate(); !v)
        return R::failure(v.message());
    return w;
}

void storeHarvesterWorkspace(Project& project, const HarvesterWorkspace& w)
{
    if (w.devices.empty() && w.revisions.empty()) {
        project.extensions.erase(kHarvesterExtension);
        return;
    }
    json devices = json::array(), revisions = json::array();
    for (const auto& d : w.devices)
        devices.push_back(d.toJson());
    for (const auto& r : w.revisions)
        revisions.push_back(r.toJson());
    project.extensions[kHarvesterExtension] = {{"format", kHarvesterWorkspaceFormat}, {"version", 1}, {"devices", devices}, {"revisions", revisions}};
}

}  // namespace resonant::coupling
