// LumaForgeService's diffractive designer, fabrication feasibility and Playground operations
// (REQ-CHAT-20261206-023, RES-LUMA-037): thin JSON over DiffractiveDesign.h, the engine's
// structures and fabrication foundation, and Playground.h. Lengths in metres, angles in radians.
//
//   diffractive.goals       the designer's goals and the phase that delivers each
//   diffractive.structures  the engine's structure primitives with what each is
//   diffractive.recommend   the structure a design's goal calls for, and why
//   diffractive.simulate    a design calculated: orders or focus, figure of merit, views
//   diffractive.relief      the design's relief inspected; with directory, exported (PNG height
//                           map and sidecar, CSV, level masks, meshes)
//   fabrication.processes   the process profiles (the generic family templates)
//   fabrication.feasibility a design's relief assessed against a process, the as-made relief
//                           simulated against the ideal
//   playground.presets      the Playground's beginner presets
//   playground.compute      the Playground's bench computed (wave, geometric or hybrid optics;
//                           coherent or partially coherent light)
// and (REQ-CHAT-20261206-026, hybridOperations):
//   hybrid.simulate         a Hybrid Optical Assembly simulated by the engine's hybrid coordinator
//   hybrid.requirements     the assembly's plate: its fabrication requirements, and its route
//   colour.structural       a structural-colour design's colour (and its matched pigment's)
//   colour.illuminants      the broadband lights of the colour calculations
//   wave.coherence          a light's coherence length and width
// The operations taking {design} use the open project's diffractive design when none is given.
#pragma once

#include "LumaForgeService.h"

#include <nlohmann/json.hpp>

#include <optional>
#include <string>
#include <vector>

namespace lumaforge {

const std::vector<OperationInfo>& diffractiveOperations();

// The answer to one of the operations above, or nothing when `operation` is none of them.
// `projectDesign` is the open project's diffractive design (null when none).
std::optional<resonant::Result<nlohmann::json>> diffractiveOperation(const std::string& operation, const nlohmann::json& arguments,
                                                                     const nlohmann::json& projectDesign);

// The Hybrid Optical Assembly, structural colour and coherence operations (REQ-CHAT-20261206-026).
// `projectAssembly` is the open hybrid project's assembly (null when none); `projectDesign` the
// open diffractive project's design.
const std::vector<OperationInfo>& hybridOperations();
std::optional<resonant::Result<nlohmann::json>> hybridOperation(const std::string& operation, const nlohmann::json& arguments,
                                                                const nlohmann::json& projectAssembly,
                                                                const nlohmann::json& projectDesign);

}  // namespace lumaforge
