#pragma once

// The energy harvesters of a project (REQ-CHAT-20261128-114, RES-REH-007): the devices it holds and the
// revisions kept of them, stored in the project's extension "energyHarvester" and preserved through load
// and save. A kept revision is never overwritten: storing one under an id that exists is refused, so the
// original design, every derived one and what it was derived from all stay. Results are not stored: they
// are recomputed from the revision's definition when they are read.

#include "coupling/EnergyHarvester.h"

namespace resonant {
class Project;
}

namespace resonant::coupling {

inline constexpr const char* kHarvesterExtension = "energyHarvester";
inline constexpr const char* kHarvesterWorkspaceFormat = "resonant.energy-harvester-workspace";

// A device as it was at one revision: what it was derived from and how.
struct HarvesterRevision {
    std::string id, label, parent;  // parent: the revision it was derived from ("" for an original)
    std::string provenance;         // "original", "manual edit", "stage <name> replaced", "sweep <parameter>", "optimization <run>"
    HarvesterDevice device;
    nlohmann::json toJson() const;
    static Result<HarvesterRevision> fromJson(const nlohmann::json& j);
};

struct HarvesterWorkspace {
    std::vector<HarvesterDevice> devices;
    std::vector<HarvesterRevision> revisions;
    const HarvesterDevice* find(const std::string& id) const;
    const HarvesterRevision* revision(const std::string& id) const;
    // Adds a device (ids unique and not empty) or replaces the one with the same id.
    Status put(const HarvesterDevice& device);
    // Adds a revision; refused when its id exists or its parent is named and not kept.
    Status keep(const HarvesterRevision& revision);
    Status validate() const;
};

// An empty workspace when the project holds none.
Result<HarvesterWorkspace> harvesterWorkspaceOf(const Project& project);
void storeHarvesterWorkspace(Project& project, const HarvesterWorkspace& workspace);

}  // namespace resonant::coupling
