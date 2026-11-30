#pragma once

// The physics results as visualization datasets (REQ-CHAT-20261128-012, RES-VIS-012,
// ADR-000248). The visualization data model (src/core/visualization) knows no physics domain;
// this is the one place that maps each domain's result onto it, stating what the result is:
// its quantity and unit, its frame and time, its sampling and how values between samples may
// be read, its precision, its provenance, its assumptions and what is not known.
//
// The adapters wrap the result's own memory wherever its layout allows (the result is kept
// alive by the dataset): the acoustic pressure phasors, every full-wave snapshot, the
// full-wave statistics and harmonic field, the electromagnetic E and H components, the layered
// solid's displacement dofs and element stresses, the matter view's nodal values and the
// molecular-dynamics trajectory. What is copied is said where it is done (connectivity, small
// per-cell lists).

#include "foundation/Result.h"
#include "visualization/FieldDataset.h"
#include "visualization/ParticleDataset.h"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace resonant::acoustics {
class FieldResult;
}
namespace resonant::fdtd {
class FdtdResult;
}
namespace resonant::em {
class EmFieldResult;
}
namespace resonant::mechanics {
struct LayeredStaticResult;
}
namespace resonant::experiments {
struct MeasurementRecord;
struct MeasurementData;
}  // namespace resonant::experiments
namespace resonant::atomistic {
struct Crystal;
struct MdResult;
}  // namespace resonant::atomistic

namespace resonant::coupling {

struct MatterView;

// The complex pressure phasors of an acoustic field (no copy), masked near the sources.
Result<visualization::FieldDataset> acousticFieldDataset(std::shared_ptr<const acoustics::FieldResult> result);

// Full-wave (FDTD) results. Snapshots: the instantaneous pressure as a time series (no copy of
// any snapshot). Statistics: "peak" (largest |p| of each cell) or "exposure" (the integral of
// p^2 dt), each over every time step. Harmonic: the steady-state phasors. Material: the
// material index of every cell, with the material names.
Result<visualization::FieldDataset> fdtdSnapshotDataset(std::shared_ptr<const fdtd::FdtdResult> result);
Result<visualization::FieldDataset> fdtdStatisticDataset(std::shared_ptr<const fdtd::FdtdResult> result, std::string_view statistic);
Result<visualization::FieldDataset> fdtdHarmonicDataset(std::shared_ptr<const fdtd::FdtdResult> result);
Result<visualization::FieldDataset> fdtdMaterialDataset(std::shared_ptr<const fdtd::FdtdResult> result);

// The electric ('E') or magnetic ('H') phasor field of an electromagnetic result, its three
// components wrapped where the solver stored them.
Result<visualization::FieldDataset> emFieldDataset(std::shared_ptr<const em::EmFieldResult> result, char field);

// A layered solid's static result: the 20-node mesh (its nodes used in place, the element
// connectivity copied) with one region per layer, the nodal displacement (no copy) and the
// element-centre stress tensors (no copy). Pass the geometry from the first call to the
// second, so both fields share it.
Result<std::shared_ptr<const visualization::Geometry>> layeredGeometry(std::shared_ptr<const mechanics::LayeredStaticResult> result,
                                                                       const std::vector<std::string>& layerNames = {});
Result<visualization::FieldDataset> layeredDisplacementDataset(std::shared_ptr<const mechanics::LayeredStaticResult> result,
                                                               std::shared_ptr<const visualization::Geometry> geometry = nullptr);
Result<visualization::FieldDataset> layeredStressDataset(std::shared_ptr<const mechanics::LayeredStaticResult> result,
                                                         std::shared_ptr<const visualization::Geometry> geometry = nullptr);

// The interface points of a layered static result (REQ-CHAT-20261128-021, RES-VIS-050) as one
// point set - the Gauss points of the interface elements, and those of the shared faces of
// perfectly bonded interfaces (their tractions from the stress of the layer below) - and, on it,
// the state (categories: bonded, stick, slip, open, debonded), the normal traction (Pa, positive
// in tension), the shear traction (Pa), the opening and the slip (m) - wrapped where the solver
// stored them - and the failure index (masked where the interface states no strengths).
// Refused when the result has no interface points (one layer).
Result<std::vector<visualization::FieldDataset>> layeredInterfaceDatasets(std::shared_ptr<const mechanics::LayeredStaticResult> result,
                                                                          const std::vector<std::string>& interfaceNames = {});

// The field of a material view on its surface triangulation, with the regions, layer
// boundaries, interfaces and material directions as geometry features.
Result<visualization::FieldDataset> matterViewDataset(std::shared_ptr<const MatterView> view);

// A measurement record (time series, spectrum, power spectrum, transfer function or sweep) on
// its sampled axis, with its uncertainty budget by source and, when the record carries one,
// the standard uncertainty of every sample.
Result<visualization::FieldDataset> measurementDataset(const experiments::MeasurementRecord& record,
                                                       std::shared_ptr<const experiments::MeasurementData> data);

// The atoms of a structure as one frame of simulated particles with their species. The
// structure's provenance is the caller's to state (generated or imported).
Result<visualization::ParticleDataset> crystalParticles(const atomistic::Crystal& structure, visualization::Provenance provenance);
// The recorded trajectory of a molecular-dynamics run (MdSettings::trajectoryEvery > 0):
// positions and velocities of every frame (no copy), mass and species.
Result<visualization::ParticleDataset> mdTrajectoryParticles(std::shared_ptr<const atomistic::MdResult> result, const std::string& name);

}  // namespace resonant::coupling
