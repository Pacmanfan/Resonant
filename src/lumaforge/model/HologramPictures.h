// The pictures LumaForge's holograms reconstruct (REQ-CHAT-20261206-025, RES-LUMA-038; the
// prompt's §8 targets and Demos D and E).
//
// A picture is given as a specification:
//   {"kind": "builtin", "name": "portrait" | "moon" | "star" | "heart" | "arrow" | "logo"}
//                 a picture drawn by LumaForge from fixed numbers (the same everywhere);
//   any target kind of the shared engine (optics/TargetDistribution.h): "text", "image" (a file),
//                 "svg", "shapes" and "values" (a picture carried in the design itself).
// It is drawn on width × height pixels: grey levels, peak 1, row 0 at the bottom. An image file
// read into the design becomes a "values" picture, so that a design does not depend on the file.
#pragma once

#include "foundation/Result.h"
#include "optics/Hologram.h"

#include <nlohmann/json.hpp>

#include <cstddef>
#include <string>
#include <vector>

namespace lumaforge {

struct BuiltInPicture {
    std::string id, name, description;
    bool binary = false;  // two levels (a symbol or a logo); otherwise grey levels
};
const std::vector<BuiltInPicture>& builtInPictures();

// The picture of a specification on width × height pixels (2 to 1024 each); a relative image path
// is read from baseDirectory.
resonant::Result<resonant::optics::HologramPicture> hologramPicture(const nlohmann::json& spec, std::size_t width, std::size_t height,
                                                                    const std::string& baseDirectory = {});

// An image file as a "values" picture: its grey levels (linear light, peak 1) on at most `side`
// pixels a side, its aspect kept; `binary` thresholds it at half the peak. "name" keeps the file's
// name for the interfaces.
resonant::Result<nlohmann::json> pictureFromImageFile(const std::string& path, std::size_t side = 160, bool binary = false);

// A sentence naming the picture ("the text "LUMA"", "the built-in portrait", "the picture moon.png").
std::string pictureDescription(const nlohmann::json& spec);

}  // namespace lumaforge
