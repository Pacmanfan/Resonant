#pragma once

// The Electric Bell in a project (REQ-CHAT-20261128-063, RES-BELL-014): the systems a
// project holds, stored in the project's extension "electricBell" and preserved
// through load and save. Studies of the project (the accounting service's) name a
// system by its id.

#include "coupling/ElectricBell.h"

namespace resonant {
class Project;
}

namespace resonant::coupling {

inline constexpr const char* kBellExtension = "electricBell";
inline constexpr const char* kBellWorkspaceFormat = "resonant.electric-bell-workspace";

struct BellWorkspace {
    std::vector<ElectricBellSystem> systems;
    const ElectricBellSystem* find(const std::string& id) const;
    ElectricBellSystem* find(const std::string& id);
    // Adds a system (ids unique and not empty) or replaces the one with the same id.
    Status put(const ElectricBellSystem& system);
    Status validate() const;
};

// An empty workspace when the project holds none.
Result<BellWorkspace> bellWorkspaceOf(const Project& project);
void storeBellWorkspace(Project& project, const BellWorkspace& workspace);

}  // namespace resonant::coupling
