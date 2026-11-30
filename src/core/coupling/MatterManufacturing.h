#pragma once

// What a manufacturing process leaves in the material (REQ-CHAT-20261128-103,
// RES-FAM-048): every process-induced effect of an architecture, each marked
// as one of
//   simulated   computed here from a physical model, with the model named
//   measured    taken from a manufacturing record's inspections or measured properties
//   metadata    stated by the process description or the architecture; not computed
//   not known   neither stated nor computed
// so that process metadata is never read as a simulated process outcome.
//
// Simulated here: the thermal-mismatch stress built in at each interface when a
// layer made at its process temperature cools (lamination theory), and the
// curvature that the same mismatch gives the free stack. Nothing else is: there
// is no process simulation (no melt pool, no cure kinetics, no sintering model).

#include "foundation/Result.h"
#include "matter/MatterArchitecture.h"

#include <nlohmann/json.hpp>

namespace resonant {
class MaterialLibrary;
}

namespace resonant::coupling {

// {"effects": [{effect, element, basis, value?, unit?, model?, source?, note}], "counts": {simulated, measured, metadata, notKnown},
//  "processes": [described processes]}; `reference` is the temperature the part is used at (K).
nlohmann::json processInducedState(const matter::Architecture& architecture, const MaterialLibrary& library, double reference = 293.15);

}  // namespace resonant::coupling
