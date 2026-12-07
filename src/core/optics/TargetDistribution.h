// Target distributions: the irradiance a design should put on a target (REQ-CHAT-20261206-003,
// RES-COPT-016).
//
// A distribution is a grid of relative irradiance (peak 1) over the target's rectangle, in the
// target's own frame: x to the right and y up as seen from the side the light comes from (the
// element's side), cell (i, j) centred at (-width/2 + (i + 0.5) width/nx, -height/2 + ...). It is
// made from a JSON specification:
//   {"kind": "text",   "text": "RESONANT", "font": "builtin" | a .ttf/.otf path, "weight": "bold",
//                      "capHeight": m (else fitted), "letterSpacing", "lineSpacing"}
//   {"kind": "image",  "path": file, "channel": "luminance" | "red" | "green" | "blue", "linear": true}
//   {"kind": "svg",    "path": file | "svg": the document's text}
//   {"kind": "shapes", "shapes": [{"type": "rectangle" | "disc" | "ring" | "polygon" | "line" |
//                      "gaussian" | "linear-gradient" | "radial-gradient" | "checker", ...}]} (metres;
//                      each painted over the ones before, a gradient over the whole target, a
//                      gaussian as a glow: the larger value)
//   {"kind": "points", "points": [{"position": [x, y], "power": 1, "radius": m}]}  (Gaussian spots of
//                      1/e^2 radius `radius`, each with its own position and relative power)
//   {"kind": "grid",   "rows": 3, "columns": 3, "center": [x, y], "pitch": [px, py], "radius": m,
//                      "power": 1}  (a grid of such spots, RES-COPT-025)
//   {"kind": "values", "nx": .., "ny": .., "values": [...]}  (row-major, bottom row first)
// Text, images and drawings are placed in "region" ({"center": [x, y], "size": [w, h]}, m; default
// the whole target) less a "margin" (fraction of the region, default 0.06), keeping their aspect
// ("fit": "contain") or not ("stretch"). "processing" adjusts the result, in this order:
// "invert" (of the placed content), "gamma", "threshold" (binary), "blur" (cells), then the peak is
// set to 1, the "mask" (cells at or above half the peak) taken, and "floor" (a least value) and
// "background" (added everywhere) applied, as fractions of the peak.
//
// "mask": {"shapes": [...]} gives the lit cells explicitly (a spatial target mask): those the shapes
// cover, whatever their level, e.g. regions meant to receive different intensities.
//
// A distribution is relative: the design normalizes it to the power that arrives. Dark cells get
// no power only as far as the transport allows; the report measures what they get.
#pragma once
#include "foundation/Result.h"
#include "optics/VectorRaster.h"

#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace resonant::optics {

struct TargetDistribution {
    int nx = 0, ny = 0;
    double width = 0, height = 0;   // m, the target's rectangle
    std::vector<double> values;     // relative irradiance, peak 1, j * nx + i, row 0 at y = -height/2
    std::vector<unsigned char> mask;  // 1: the lit part (at or above half the peak before floor and background)
    std::string description;
    nlohmann::json spec;

    Raster raster() const;
    double sum() const;
    double litFraction() const;  // fraction of cells in the mask
    // The distribution on another grid over the same rectangle (area-weighted), mask included.
    TargetDistribution resampled(int mx, int my) const;
};

// `baseDirectory` resolves relative file paths in the specification.
Result<TargetDistribution> makeTargetDistribution(const nlohmann::json& spec, int nx, int ny, double width, double height,
                                                  const std::string& baseDirectory = {});

}  // namespace resonant::optics
