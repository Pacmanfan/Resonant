#pragma once

// The explicit microstructure of an architected material (REQ-CHAT-20261128-100,
// RES-FAM-043, RES-MSC-018): the voxel model of a feature (the cell of its
// family) or of a region (the multiscale representation its microstructure
// names), what that model resolves, and - on request - the local fields of
// steady conduction through it.
//
// Nothing here is homogenized: the result is marked "resolved", states its
// voxel size, and refuses to call a phase resolved that is thinner than the
// required number of voxels. Local fields in an under-resolved model are
// returned with that warning; they are never presented as resolved.

#include "foundation/Result.h"
#include "matter/MatterArchitecture.h"
#include "multiscale/Microstructure.h"

#include <nlohmann/json.hpp>

#include <optional>
#include <string>
#include <vector>

namespace resonant {
class Project;
}

namespace resonant::coupling {

struct MicrostructureModel {
    multiscale::VoxelRve rve;
    std::string source;                       // what the voxels were made from
    std::vector<std::string> phaseMaterials;  // per phase: a library material id, or "void"
    std::optional<double> nominalFeature;     // m: the smallest stated dimension of the feature
    std::vector<std::string> notes;
};

// options: {"feature": id} (its family, voxelized with "voxels" per cell edge, default 32)
//       or {"region": id} (the voxel RVE of its microstructure's representation).
Result<MicrostructureModel> microstructureModel(const matter::Architecture& architecture, const Project& project, const nlohmann::json& options);

// The report: {"fidelity", "source", "resolution", "nominalFeature", "phases", "localFields"?, "warnings", "limitations"}.
// Further options: "requiredVoxels" (default 4); "solve": "thermal" (the local fields under a
// unit temperature gradient "gradient": [gx, gy, gz], default along x) with "voidConductivity"
// (W/(m K)) for an empty phase - it has none of its own, and without one the solve is refused.
Result<nlohmann::json> explicitMicrostructure(const matter::Architecture& architecture, const Project& project, const nlohmann::json& options);

// The effective properties of the same model (REQ-CHAT-20261128-101, RES-FAM-044):
//   "property": "elastic"  the derivation rve.elastic-stiffness of the model (the full 6x6
//                          tensor, its symmetry, engineering constants, density, waves)
//   "property": "thermal"  the effective conductivity tensor by the potential homogenization,
//                          with "voidConductivity" for an empty phase
// The result is marked "homogenized" and carries the resolution of the model it came from
// and, for a feature of a family, the family's own relation beside the computed value.
Result<nlohmann::json> homogenizeMicrostructure(const matter::Architecture& architecture, const Project& project, const nlohmann::json& options);

}  // namespace resonant::coupling
