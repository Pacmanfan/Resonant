#pragma once

// Field-programmable materials in the visualization engine (Prompt 36 stage 8, REQ-CHAT-20261128-160;
// RES-FPCM-031, ADR-000312): the electrical control geometry, the applied potential, the electric field,
// the material's internal state, its constitutive-property distribution, the strain and stress, the wave
// field, its energy, the material-state transitions and the uncertainty, as datasets of the
// visualization data model - no separate renderer, and nothing shown that was not solved by the core
// (coupling/FpcmElectrostatics, FpcmPropertyFields, FpcmWaves, FpcmSwitching) or recorded in a state.
//
//   control     the electrodes as quads coloured by their channel; the potential at the mesh nodes; the
//               field at the layer's element centres (vectors); each cell's mean solved field beside the
//               reduced-order V / t (region frame, z up from the layer's bottom)
//   state       a stored state's values per cell (commanded, actual or measured, as the state says)
//   properties  every property map of a configuration (cell-constant); the induced-strain tensor per
//               cell where a mechanism has three normal components (the anisotropy glyph, in the poling
//               frame); the difference to a baseline configuration; a Monte Carlo spread attached as the
//               maps' parameter uncertainty
//   mechanics   the layer's strain and stress tensors at its element centres (engineering shear strain)
//   wave        the plate's harmonic displacement, its kinetic energy density, and the field the
//               configuration scatters (configured minus baseline) on the plate's nodes (plate frame)
//   transition  a channel's commanded and actual voltage and the cumulative energies through a step,
//               on the transition's own time axis
// So a user sees the chain: the control input (potential, field) changes the material (state,
// properties), and the material changes the wave field.

#include "foundation/Result.h"
#include "fpcm/FieldProgrammableMaterial.h"
#include "visualization/FieldDataset.h"

#include <nlohmann/json.hpp>

#include <optional>

#include <string>
#include <vector>

namespace resonant {
class JobContext;
}

namespace resonant::coupling {

struct FpcmSceneItem {
    std::string domain;        // control, state, properties, mechanics, wave, transition
    std::string id, title;
    std::string presentation;  // surface, points, vectors, cells, tensors, plane, plot
    visualization::FieldDataset dataset;
};

struct FpcmScene {
    std::vector<FpcmSceneItem> items;
    std::vector<std::string> notes;
    // Where the frames lie in the project's scene (RES-FPCM-031): the scene object the region describes
    // (the region's frame has its origin at the object's lower corner), and, with a plate, the plate
    // frame's origin in the region's frame (minus where the region lies on the plate).
    std::string object;
    std::optional<Vec3> plateOrigin;
    const FpcmSceneItem* find(const std::string& id) const;
    nlohmann::json toJson(bool values = false) const;
};

// The request names what to show: {"region", "voltages", "settings", "state", "configuration", "baseline",
// "plate", "source", "targets", "frequency", "transition": {...}, "uncertainty": {"material", "input",
// "property", "component", "samples"}} - each part shown when given.
Result<FpcmScene> fpcmScene(const fpcm::Workspace& workspace, const nlohmann::json& request, JobContext* context = nullptr);

}  // namespace resonant::coupling
