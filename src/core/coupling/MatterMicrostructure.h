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
#include "multiscale/PotentialHomogenization.h"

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

// The local fields of steady conduction or of electrostatics through a voxel model
// (REQ-CHAT-20261128-100, -110): the phases' coefficients from the library (an empty phase:
// "voidConductivity" for conduction, vacuum for electrostatics), and per voxel the mean
// gradient of the potential and the flux K grad u under the macroscopic gradient
// ("gradient", default along x). One implementation for the report below and for the
// visualization datasets (coupling/ArchitectureVisualization).
struct MicrostructureFields {
    bool electrostatic = false;
    Eigen::Vector3d gradient = Eigen::Vector3d::UnitX();
    std::vector<double> coefficient;  // per phase: W/(m K), or the relative permittivity
    nlohmann::json coefficients = nlohmann::json::array();  // the same with their origins
    multiscale::LocalFields fields;
    std::vector<std::string> warnings;
};
// options: "solve": "thermal" | "electrostatic", "gradient", "voidConductivity", "frequency", "tolerance".
Result<MicrostructureFields> microstructureLocalFields(const MicrostructureModel& model, const Project& project, const nlohmann::json& options);

// The report: {"fidelity", "source", "resolution", "nominalFeature", "phases", "localFields"?, "warnings", "limitations"}.
// Further options: "requiredVoxels" (default 4); "solve": "thermal" (the local fields under a
// unit temperature gradient "gradient": [gx, gy, gz], default along x) with "voidConductivity"
// (W/(m K)) for an empty phase - it has none of its own, and without one the solve is refused.
// "solve": "electrostatic": the electric field in insulating phases under a unit potential
// gradient, with the field concentration (the largest |E| over the applied one); an empty
// phase is vacuum.
Result<nlohmann::json> explicitMicrostructure(const matter::Architecture& architecture, const Project& project, const nlohmann::json& options);

// The effective properties of the same model (REQ-CHAT-20261128-101, RES-FAM-044):
//   "property": "elastic"  the derivation rve.elastic-stiffness of the model (the full 6x6
//                          tensor, its symmetry, engineering constants, density, waves)
//   "property": "thermal"  the effective conductivity tensor by the potential homogenization,
//                          with "voidConductivity" for an empty phase
// "partialVolumes": true (a feature of a family, REQ-CHAT-20261128-105): voxels cut by a strut
// or a wall are partly filled, in thirty-two levels, and carry the solid's property times their
// share. The property then changes continuously with a dimension instead of in steps of one
// voxel, which a design search needs; the resolution report stays that of the plain voxels.
// The result is marked "homogenized" and carries the resolution of the model it came from
// and, for a feature of a family, the family's own relation beside the computed value.
Result<nlohmann::json> homogenizeMicrostructure(const matter::Architecture& architecture, const Project& project, const nlohmann::json& options);

// The validity of a homogenized description of the same model where it is used
// (REQ-CHAT-20261128-102, RES-FAM-045): the scale-separation assessment
// (matter/ScaleSeparation) with each input and where it came from. Options state
// what the architecture does not hold: "frequency" (Hz), "waveSpeed" (m/s),
// "firstResonance" (Hz), "componentSize" (m), "gradingLength" (m), "contrast",
// "anisotropy". The cell size is the feature's, the component size the host
// region's smallest dimension when its extent gives one, the periodicity the
// feature's distribution.
Result<nlohmann::json> scaleSeparationOf(const matter::Architecture& architecture, const Project& project, const nlohmann::json& options);

// How far a finite number of cells is from the periodic medium (RES-FAM-045): the
// apparent conductivity of N x N x N cells under the uniform-gradient (an upper
// estimate) and the uniform-flux (a lower estimate) boundary conditions, beside
// the periodic value, for "counts" (default [1, 2, 3]). "voxels" per cell edge
// (default 8), "voidConductivity" for an empty phase.
Result<nlohmann::json> finiteCellStudy(const matter::Architecture& architecture, const Project& project, const nlohmann::json& options);

// The transfer of an effective description to a region (RES-FAM-046): the model is
// homogenized ("property": elastic or thermal), its validity assessed, and the
// result written as computed material fields of the "region" (default: the
// feature's host), with a transfer record. Nothing is changed: the result holds
// the changed architecture document and the revision request to derive it with
// (MatterService.DeriveArchitectureRevision) once it is accepted.
Result<nlohmann::json> transferPlan(const matter::Architecture& architecture, const Project& project, const nlohmann::json& options);

// The transfers of an architecture with whether each is still current: the key of
// the detailed model as it is now against the key the transfer recorded.
nlohmann::json transferStatus(const matter::Architecture& architecture, const Project& project);

// The content key of a voxel model (16 hex digits).
std::string modelKey(const MicrostructureModel& model);

}  // namespace resonant::coupling
