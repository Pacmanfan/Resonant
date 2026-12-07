#pragma once
// The exports of a microstructure relief (REQ-CHAT-20261206-023, RES-OFAB-006, ADR-000338
// decision 5), one extensible set independent of any physics:
//   - a 16-bit greyscale PNG height map with a JSON sidecar (its physical scale);
//   - a CSV grid of the heights;
//   - one 8-bit mask per level (lithography masks, layered laser passes);
//   - a closed mesh, written by the shared writers (MeshExport.h: STL, 3MF, OBJ, PLY, STEP).
// Nothing is quantized beyond what is asked: the PNG's quantization step and the mesh's
// interpolation are stated with each export.
#include "fabrication/MicroRelief.h"
#include "foundation/Result.h"
#include "geometry/StepWriter.h"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace resonant::fabrication {

// The height map as a 16-bit greyscale PNG (0 at the lowest height, 65535 at the highest; row 0
// of the image is the highest y, so it shows the relief as seen from above) and its sidecar
// <path>.json: pitch, extent, units, the height of one grey step, the levels, the largest
// quantization error. Returns the sidecar.
Result<nlohmann::json> writeHeightMapPng(const MicroRelief& relief, const std::filesystem::path& path);
// The heights as CSV: a header comment with the pitch and units, then one line per row of the
// grid from the highest y down, in metres with nine significant digits.
Status writeHeightCsv(const MicroRelief& relief, const std::filesystem::path& path);
// One 8-bit mask per level above the lowest: white where the height reaches the level (the k-th
// layer of a layered process), as <stem>-level-<k>.png in `directory`. Refused for a continuous
// relief (it has no levels: snap it first). Returns the files written.
Result<std::vector<std::filesystem::path>> writeLevelMasks(const MicroRelief& relief, const std::filesystem::path& directory,
                                                           const std::string& stem);
// The relief as a closed solid on a base of `baseThickness`: its top passes through every sample's
// height and is linear between samples (a step becomes a ramp one pitch wide, stated); its
// footprint is the grid's extent. At most 1024 × 1024 samples.
Result<geometry::NamedSolid> reliefSolid(const MicroRelief& relief, double baseThickness);

// A greyscale PNG from 8- or 16-bit samples (row-major, rows top first), uncompressed deflate:
// the encoder the exports share (no image library is needed to write one).
std::string encodeGrayPng(std::size_t width, std::size_t height, int bitDepth, const std::vector<std::uint16_t>& samples);

}  // namespace resonant::fabrication
