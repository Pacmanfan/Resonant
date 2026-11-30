// Physical information processing as a service (REQ-CHAT-20261128-143, RES-PHC-006, ADR-000259):
// the catalog and the validation of a design. Nothing here computes a physical response or
// changes the project.
#include "services/Services.h"

#include "computing/ComputingCatalog.h"
#include "computing/ComputingDesign.h"

namespace resonant::services {

using nlohmann::json;

Outcome<json> PhysicalComputingService::describe(const CallContext& c)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    json catalog = computing::catalogJson();
    catalog["example"] = computing::exampleDesignJson();
    return catalog;
}

Outcome<json> PhysicalComputingService::validate(const CallContext& c, const json& document)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto read = computing::designFromJson(document);
    if (!read)
        return invalid(read.message(), "design");
    const computing::PhysicalComputingDesign& design = read.value();
    json issues = json::array();
    for (const auto& i : computing::validateDesign(design))
        issues.push_back({{"path", i.path}, {"message", i.message}});
    json out = {{"valid", issues.empty()}, {"issues", issues}};
    if (!issues.empty()) {
        out["design"] = computing::toJson(design);
        return out;
    }
    auto normalized = computing::normalizeDesign(design);
    if (!normalized)
        return invalid(normalized.message(), "design");
    const computing::PhysicalComputingDesign& n = normalized.value();
    json devices = json::object(), configurations = json::object(), realizable = json::object();
    for (const auto& d : n.devices)
        devices[d.identity.id] = computing::contentKey(d);
    for (const auto& cfg : n.configurations)
        configurations[cfg.identity.id] = computing::configurationKey(n, cfg);
    for (const auto& op : n.task.operations) {
        json list = json::array();
        for (const auto& r : computing::realizability(n, op.id))
            list.push_back({{"device", r.device}, {"possible", r.possible}, {"reasons", r.reasons}});
        realizable[op.id] = list;
    }
    out["design"] = computing::toJson(n);
    out["keys"] = {{"design", computing::contentKey(n)}, {"devices", devices}, {"configurations", configurations}};
    out["layers"] = computing::layerMap(n);
    out["realizability"] = realizable;
    return out;
}

}  // namespace resonant::services
