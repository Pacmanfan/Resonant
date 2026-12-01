#pragma once

// Inverse design of field-programmable materials (Prompt 36, REQ-CHAT-20261128-159, RES-FPCM-024..026):
// the optimization framework's adapter for the cells of a programmable region, so that its engines
// search for a configuration that produces a wave-field objective - the optimizer chooses physically
// achievable states (the shunts the mechanism has), the field is solved for each, and nothing is
// assigned. The optimization core includes no domain (ADR-000214); this adapter is where it meets
// the programmable material.
//
// Configuration:
//   {"region": "<programmable region>", "frequency": Hz,
//    "plate": {length, width, regionX, regionY, youngsModulus, poissonRatio, density, thickness,
//              lossFactor, elementsPerCell, border, borderLoss},
//    "source": {kind, position, y, amplitude},
//    "targets": [{id, x0, y0, x1, y1}], "search": {x0, y0, x1, y1},
//    "choices": ["short", "open", "resistance"],   // the shunts a cell may take (the mechanism's)
//    "resistance": ohm (0: the cell's optimal resistance at the frequency),
//    "baseline": "short"}
// Bindings: "fpcm/cell/<ix>,<iy>" - the index of the cell's choice (categorical).
// Quantities: per target "target.<id>.energy" (J), ".ratio" (to the baseline's), ".suppression",
//   ".share" (of the plate's kinetic energy); "total.energy", "inputPower", "dissipatedPower",
//   "switchedCells" (cells not at the baseline: the control's complexity), "peak.x", "peak.y".
// Model: "fpcm.plate-wave" (coupling/FpcmWaves).
//
// A design is stored, when promoted, as a commanded state snapshot of the region: the state
// variables "shunt" (0 short, 1 open, 2 resistance, 3 capacitance) and "shuntValue" (ohm or F).

#include "coupling/FpcmWaves.h"
#include "foundation/Result.h"
#include "optimization/Evaluator.h"

#include <nlohmann/json.hpp>

#include <memory>

namespace resonant::coupling {

inline constexpr const char* kFpcmAdapterId = "fpcm.programmable-wave";

Result<std::shared_ptr<const optimization::DesignEvaluator>> bindFpcmAdapter(const nlohmann::json& projectSnapshot, const nlohmann::json& configuration);
void registerFpcmOptimization(optimization::AdapterRegistry& registry);

// The cells' shunts as a commanded snapshot of the region and back.
Result<fpcm::StateSnapshot> snapshotFromConfiguration(const fpcm::Workspace& workspace, const FpcmConfiguration& configuration, const std::string& id,
                                                      const std::string& modelConfiguration);
Result<FpcmConfiguration> configurationFromSnapshot(const fpcm::Workspace& workspace, const fpcm::StateSnapshot& snapshot, double frequency);

// The plate, source and targets of a configuration document.
Result<FpcmPlate> plateFromJson(const nlohmann::json& j);
Result<FpcmWaveSource> sourceFromJson(const nlohmann::json& j);
Result<std::vector<FpcmWaveTarget>> targetsFromJson(const nlohmann::json& j);

// The sensitivity of a target's energy to each cell: the relative change when the cell alone takes
// each other choice (a configuration's robustness to one cell failing or being mis-set).
struct FpcmCellSensitivity {
    int cell = 0;
    std::string from, to;
    double relativeChange = 0.0;  // (E' - E) / E of the target
};
Result<std::vector<FpcmCellSensitivity>> cellSensitivity(const fpcm::Workspace& workspace, const FpcmConfiguration& configuration, const FpcmPlate& plate,
                                                         const FpcmWaveSource& source, const FpcmWaveTarget& target, double frequency,
                                                         const std::vector<FpcmShunt>& alternatives);

}  // namespace resonant::coupling
