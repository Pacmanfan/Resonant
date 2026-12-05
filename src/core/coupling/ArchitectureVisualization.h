#pragma once

// Microstructure and material visualization of an architecture (REQ-CHAT-20261128-110,
// RES-FAM-054, ADR-000315): the internal architecture of a feature or region and its physical
// consequences as datasets of the visualization engine (RES-VIS-003), so its colour maps, glyphs,
// tensor glyphs, volumes, probes and comparisons show them like any other field. There is no
// second display system: everything here is a visualization::FieldDataset built from the models
// that compute it (the voxel model of coupling/MatterMicrostructure, its local fields and its
// homogenization, the manufacturing constraints of the processes, a laboratory field comparison).
//
// Every dataset says what it is at which scale: `metadata.representation` is "resolved" (the
// internal geometry is in the model, to its voxel size) or "homogenized" (an effective property
// stands for it, and nothing inside a cell is shown), and `metadata.scale` is "component",
// "representative", "cell" or "local". A comparison with measurements keeps measured values at the
// points where they were measured; values reconstructed or interpolated between them are derived
// data and say so.

#include "coupling/MatterMicrostructure.h"
#include "foundation/Result.h"
#include "laboratory/Validation.h"
#include "matter/MatterArchitecture.h"
#include "visualization/FieldDataset.h"
#include "visualization/TensorGlyphs.h"

#include <Eigen/Core>
#include <nlohmann/json.hpp>

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace resonant {
class Project;
}

namespace resonant::coupling {

// --- the architecture: phases, interfaces, orientation (section 12.1) ----------------------------

// What each phase of a voxel model is in its architecture, for the legends: "matrix" (the host),
// the feature's kind ("lattice", "inclusion", ...), "void".
struct PhaseRoles {
    std::vector<std::string> roles;  // per phase of the model
};

// The voxel model on the voxel centres (Nearest: one phase per voxel, never blended), at the "cell"
// scale and resolved: the phase of each voxel (categories "<phase> (<role>)"), the voxels that touch
// another phase (the interfaces, periodic across the cell's faces when the model is periodic), and,
// where the model has grains, the unit c-axis of each voxel's grain (material orientation). `repeat`
// above one tiles a periodic cell `repeat` times along each axis: the representative architecture
// ("representative" scale), the same cell repeated, said so.
Result<std::vector<visualization::FieldDataset>> microstructureDatasets(const MicrostructureModel& model, const PhaseRoles& roles,
                                                                        const std::string& source, int repeat = 1);

// --- computed fields (section 12.2) --------------------------------------------------------------

// The local fields of steady conduction or electrostatics through the voxel model
// (microstructureLocalFields), per voxel, resolved at the "cell" scale:
//   thermal        temperature gradient (K/m) and heat flux q = -k grad T (W/m^2)
//   electrostatic  electric field E = -grad phi (V/m), electric displacement D = eps0 eps_r E (C/m^2)
//                  and the electric energy density E.D / 2 (J/m^3)
// A local box (`localBox` voxels per edge, centred on the largest flux) gives the same fields at the
// "local" scale. An under-resolved model keeps its warning in every dataset's assumptions.
struct LocalFieldDatasets {
    std::vector<visualization::FieldDataset> cell, local;
    std::array<int, 3> localFirst{0, 0, 0}, localCount{0, 0, 0};  // the local box, in voxels
    nlohmann::json summary;                                         // per phase: mean gradient and flux
};
Result<LocalFieldDatasets> localFieldDatasets(const MicrostructureModel& model, const Project& project, const nlohmann::json& options,
                                              const std::string& source);

// --- tensors (section 12.3) ----------------------------------------------------------------------

// A symmetric 3x3 tensor (an effective conductivity or permittivity) constant over a box: a rank-2
// dataset on `samples` points per edge, its components in `frame` (the architecture's axes), its
// principal values and directions the tensor glyphs' own. Homogenized, at the `scale` given.
Result<visualization::FieldDataset> tensorBoxDataset(const Eigen::Matrix3d& tensor, const visualization::QuantityInfo& quantity, const Vec3& minimum,
                                                     const Vec3& maximum, int samples, const std::string& frame, const std::string& source,
                                                     const std::string& scale, std::vector<std::string> derivation);
// The directional value of a property (n^T K n of a 3x3 tensor, or the Young's modulus E(n) of a
// stiffness) as a point dataset on the surface r(n) = metresPerUnit * value(n) * n around `centre`:
// the directional property map. Its frame is the tensor's.
Result<visualization::FieldDataset> directionalPropertyDataset(const visualization::DirectionalSurface& surface, const visualization::QuantityInfo& quantity,
                                                               const Vec3& centre, double metresPerUnit, const std::string& frame,
                                                               const std::string& source, const std::string& representation, const std::string& scale);

// --- manufacturing (section 12.5) ----------------------------------------------------------------

// The limits a process states that a voxel map can show; what it does not state is not assessed.
struct ManufacturingLimits {
    std::string process;
    std::optional<double> minimumFeature;  // m
    std::string minimumKey;                // the constraint it came from (minFeatureSize, minWallThickness, minStrutDiameter)
    std::optional<std::array<double, 3>> buildDirection;
    std::optional<double> selfSupportingAngle;  // rad from the build plane
};
ManufacturingLimits manufacturingLimitsOf(const matter::Process& process);

// On the voxel model of a solid feature (its non-void phases):
//   thin       solid voxels no ball of the minimum feature's diameter inside the solid can reach
//              (the morphological opening): the local thickness is below the minimum there
//   support    solid voxels with no solid in the layer below within the self-supporting angle, along
//              a build direction that is one of the model's axes; the part's lowest solid layer stands on the
//              plate (a periodic cell rests on the cell below)
//   direction  the build direction as a Direction feature of the maps' geometry
// A limit the process does not state, or a build direction off the axes, is reported "not-assessed"
// with the reason, and no map is made for it.
struct ManufacturingMaps {
    std::vector<visualization::FieldDataset> datasets;
    nlohmann::json report;  // {"thin": {...}, "support": {...}, "buildDirection": ...}
};
Result<ManufacturingMaps> manufacturingDatasets(const MicrostructureModel& model, const ManufacturingLimits& limits, const std::string& source);

// --- comparison with measurements (section 12.6) -------------------------------------------------

// A laboratory field comparison (laboratory::compareFields) as four synchronized datasets on the
// measured points (one geometry, so a selection or probe reads the same point in each): the
// measured values (Provenance Measured, nothing between the points; or Derived when the
// measurement was reconstructed or interpolated, and said so), the model's prediction at those
// points (Computed), the residual measured - predicted (Derived), and the combined standard
// uncertainty sqrt(u_m^2 + u_p^2) of every point. `predictedStandard` 0: the model's uncertainty
// is not stated, and the uncertainty is the measurement's alone (said so).
struct ComparisonInput {
    visualization::QuantityInfo quantity;
    std::vector<double> measuredStandard;  // per point, the quantity's unit
    double predictedStandard = 0.0;
    std::string reconstruction;            // empty: measured at the points; otherwise how the values were reconstructed
    std::string measurementSource, modelSource;
};
Result<std::vector<visualization::FieldDataset>> comparisonDatasets(const laboratory::FieldComparison& comparison, const ComparisonInput& input);

// --- the whole view (sections 12.1 - 12.5) -------------------------------------------------------

struct ArchitectureDataset {
    std::string id;  // "<architecture>/<feature or region>/<scale>/<name>"
    std::shared_ptr<const visualization::FieldDataset> dataset;
};
struct ArchitectureView {
    std::vector<ArchitectureDataset> datasets;
    // The levels component -> representative -> cell -> local, each with its datasets and whether
    // they are resolved or homogenized, and how the cell contributes to the component (the
    // homogenization and its validity).
    nlohmann::json navigation;
    nlohmann::json manufacturing;
    std::vector<std::string> warnings;
    const visualization::FieldDataset* find(const std::string& id) const;
    // One row per dataset: id, name, quantity, unit, representation, scale, provenance, tuples, range.
    nlohmann::json summary() const;
};
// options: {"feature": id | "region": id, "voxels" (per cell edge, default 24), "repeat" (default 2),
// "solve": "thermal" | "electrostatic" (local fields and the homogenized tensor), "voidConductivity",
// "gradient", "localBox" (voxels, default 8), "process" (default: the host region's process),
// "directional": true (the directional property map of the homogenized tensor)}.
Result<ArchitectureView> architectureView(const matter::Architecture& architecture, const Project& project, const nlohmann::json& options);

}  // namespace resonant::coupling
