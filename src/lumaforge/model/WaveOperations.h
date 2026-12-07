// LumaForgeService's wave optics, diffractive and Demo Studio operations (REQ-CHAT-20261206-022,
// RES-LUMA-037, RES-WOPT-004, -005, -007, -008, -009): thin JSON over the shared optical engine's
// wave optics (src/core/optics) and the Demo Studio (DemoStudio.h). Lengths are in metres and
// angles in radians, as everywhere in the service.
//
//   wave.recommend       the propagation method the physics and the sampling call for
//   wave.propagate       a source's field (a plane wave or a Gaussian beam, through an optional
//                        aperture) carried over a distance, with every check of the result
//   diffractive.grating  a linear grating's orders: directions, scalar efficiencies, validity
//   diffractive.zonePlate a zone plate's zones and foci; with simulate, its field propagated and
//                        the focus found in it
//   demos.list           the Demo Studio's demonstrations
//   demos.run            one demonstration computed, its run manifest (and files with directory)
#pragma once

#include "LumaForgeService.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace lumaforge {

// The operations above, in the order the service lists them.
const std::vector<OperationInfo>& waveOperations();

// The answer to one of them, or nothing when `operation` is none of them. A failure's message
// says what was wrong with the arguments.
std::optional<resonant::Result<nlohmann::json>> waveOperation(const std::string& operation, const nlohmann::json& arguments,
                                                              const std::filesystem::path& demosRoot);

}  // namespace lumaforge
