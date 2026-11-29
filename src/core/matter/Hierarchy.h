#pragma once

// The hierarchy of a material architecture (REQ-CHAT-20261128-096, RES-FAM-033,
// -034, ADR-000243): the level an architecture describes - constituent,
// microstructure, unit cell, mesostructure, component, assembly - and its
// references to the lower-level descriptions it is built from.
//
// A reference holds the id of what it refers to (and, optionally, the revision
// it was made against), never a copy: one unit cell is defined once and used by
// any number of regions and components. What can be referenced:
//   architecture    another architecture of the project, at a lower level
//   representation  a multiscale representation (a crystal, an RVE, an effective material)
//   unit-cell       a unit cell of a wave structure (resolved by the wave-structure analyses)
//   material        a library material (the constituent level)
//   geometry        a scene object's engineering geometry, or an imported file
//
// A reference also says how the geometry it stands for is constructed
// (imported, procedural, parametric, an assembly of unit cells, a Boolean
// construction, a spatial assignment of materials). Resonant has no solid
// Boolean operations: such a construction is recorded with its operands and
// said not to be evaluated.

#include "matter/MatterArchitecture.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::matter {

const std::vector<std::string>& hierarchyLevels();  // from the smallest: constituent ... assembly
int levelRank(const std::string& level);            // 0 constituent ... 5 assembly; -1 when unknown or unstated
const std::vector<std::string>& referenceKinds();
const std::vector<std::string>& constructionKinds();

nlohmann::json referenceJson(const Reference& reference);
Result<Reference> referenceFrom(const nlohmann::json& j);

// The content key of a scene object's engineering geometry (its kind and
// parameters): 16 hex digits, or empty when the object has no geometry.
std::string geometryRevision(const Project& project, const std::string& objectId);

struct ResolvedReference {
    bool found = false;
    bool verified = true;   // false: nothing here can look the target up (a wave-structure unit cell, an imported file)
    std::string level;      // the level of the target, when it states one
    std::string revision;   // the target's current revision
    std::string title;
    std::string note;
};
ResolvedReference resolveReference(const Reference& reference, const Workspace& workspace, const Project* project);

// The level, the references (kinds, targets, regions, constructions), levels that
// do not descend, cycles and references pinned to a revision the target has left.
// Called by validate(); the workspace is the project's, with `architecture` in it.
void validateHierarchy(const Architecture& architecture, const Project* project, std::vector<Issue>& out);

// The tree below an architecture: each reference resolved to its target (never
// copied), with its level, revisions (pinned and current), whether it is stale,
// and the target's own references. `deepRevision` changes when anything below
// changes; `definitions` counts each referenced description once however often
// it is used.
nlohmann::json hierarchyOf(const Workspace& workspace, const Project* project, const std::string& id);

// The architectures that reference `id` (where it is used).
std::vector<std::string> usedBy(const Workspace& workspace, const std::string& id);

}  // namespace resonant::matter
