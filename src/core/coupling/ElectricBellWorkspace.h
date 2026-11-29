#pragma once

// The Electric Bell in a project (REQ-CHAT-20261128-063, -066; RES-BELL-014, -022): the systems a
// project holds and the design revisions kept of them, stored in the project's
// extension "electricBell" and preserved through load and save.
//
// A revision is never overwritten: storing one under an id that exists is refused, so
// the original design, the modified one, their solver settings and their provenance
// all stay. The results of a revision are recomputed when it is read.

#include "coupling/ElectricBellStudies.h"

namespace resonant {
class Project;
}

namespace resonant::coupling {

inline constexpr const char* kBellExtension = "electricBell";
inline constexpr const char* kBellWorkspaceFormat = "resonant.electric-bell-workspace";

struct BellWorkspace {
    std::vector<ElectricBellSystem> systems;
    std::vector<BellRevision> revisions;
    const ElectricBellSystem* find(const std::string& id) const;
    ElectricBellSystem* find(const std::string& id);
    const BellRevision* revision(const std::string& id) const;
    // Adds a system (ids unique and not empty) or replaces the one with the same id.
    Status put(const ElectricBellSystem& system);
    // Adds a revision; refused when its id exists or its parent is named and unknown.
    Status keep(const BellRevision& revision);
    Status validate() const;
};

// An empty workspace when the project holds none.
Result<BellWorkspace> bellWorkspaceOf(const Project& project);
void storeBellWorkspace(Project& project, const BellWorkspace& workspace);

}  // namespace resonant::coupling
