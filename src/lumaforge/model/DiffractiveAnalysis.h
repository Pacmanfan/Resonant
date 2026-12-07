// The Advanced Workspace's analyses of a diffractive design (REQ-CHAT-20261206-029; prompt §25.2,
// RES-LUMA-026, RES-LUMA-037, RES-LUMA-038): the element in detail, each computed by the shared
// engine on the design's own element (DiffractiveDesign.h `diffractiveElement`), never drawn:
//
//   diffractive.element      the element plane: the light arriving, the element's phase (wrapped,
//                            with the wavelength), its amplitude and its relief; the grid
//   diffractive.spectrum     the frequency domain: the angular spectrum of the light leaving the
//                            element (optics/WavePropagation `directionSpectrum`) over direction
//                            cosines, its cut along x, the evanescent and the band-edge power
//   diffractive.propagate    the light leaving the element carried to a plane with the numerical
//                            controls chosen (method, padding, the largest grid, accepting an
//                            unreliable result), or into a lens's focal plane; every check of the
//                            engine with its numbers, and the method the engine recommends
//   diffractive.focalRegion  the irradiance along the axis and in the x-z plane between two
//                            distances (`axialScan`, `crossSection`)
//   materials.dispersion     a reference material's n and k over a range of wavelengths from the
//                            engine's catalogue, its source, and the relief depth of one wave
//
// The operations taking {design} use the open project's diffractive design when none is given.
// Views carry their values only with {values: true}.
#pragma once

#include "DemoStudio.h"
#include "LumaForgeService.h"

#include <nlohmann/json.hpp>

#include <optional>
#include <string>
#include <vector>

namespace lumaforge {

const std::vector<OperationInfo>& diffractiveAnalysisOperations();

// The answer to one of the operations above, or nothing when `operation` is none of them.
std::optional<resonant::Result<nlohmann::json>> diffractiveAnalysisOperation(const std::string& operation, const nlohmann::json& arguments,
                                                                             const nlohmann::json& projectDesign);

}  // namespace lumaforge
