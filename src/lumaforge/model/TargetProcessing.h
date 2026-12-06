// The target's processing pipeline (REQ-CHAT-20261206-015, RES-LUMA-009): a recorded,
// non-destructive list of steps applied by Qt-free code to the picture the optical engine read,
// before it becomes the engine's target distribution.
//
// The input is a colour picture in linear light (the engine's ColorImage: row 0 at the bottom,
// RGB in [0, 1]); the output is a grey raster in [0, 1] (row 0 at the bottom). The steps, in the
// order recorded (TargetSettings::processing):
//   {"op": "grayscale",  "channel": "luminance" | "average" | "red" | "green" | "blue"}
//   {"op": "crop",       "left", "bottom", "right", "top"}   fractions of the picture, 0..1
//   {"op": "rotate",     "degrees"}                           counter-clockwise; the canvas grows
//   {"op": "flip",       "axis": "horizontal" | "vertical"}
//   {"op": "resize",     "nx", "ny"}                          area-weighted
//   {"op": "aspect",     "ratio", "fit": "crop" | "pad"}      width / height
//   {"op": "invert"}
//   {"op": "brightness", "amount"}                            -1..1, added
//   {"op": "contrast",   "amount"}                            0..4, a factor about mid-grey
//   {"op": "gamma",      "gamma"}                             0.1..10, v^gamma
//   {"op": "threshold",  "level"}                             0..1: black and white
// The conversion to grey is luminance unless a "grayscale" step (which must come first) says
// otherwise. A black-and-white target is thresholded at one half when no threshold step is
// recorded. Values are clamped to [0, 1] after every step.
#pragma once

#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace lumaforge {

using resonant::Result;
using resonant::Status;

struct ColorPicture {
    int nx = 0, ny = 0;
    std::vector<float> rgb;  // linear, row 0 at the bottom, (j * nx + i) * 3 + channel
};

struct GrayRaster {
    int nx = 0, ny = 0;
    std::vector<double> v;  // [0, 1], row 0 at the bottom, j * nx + i
    GrayRaster() = default;
    GrayRaster(int w, int h, double fill = 0.0) : nx(w), ny(h), v(std::size_t(w) * std::size_t(h), fill) {}
    double& at(int i, int j) { return v[std::size_t(j) * std::size_t(nx) + std::size_t(i)]; }
    double at(int i, int j) const { return v[std::size_t(j) * std::size_t(nx) + std::size_t(i)]; }
    double aspect() const { return ny > 0 ? double(nx) / double(ny) : 0.0; }
    double mean() const;
};

// The operations, in the order the window offers them.
const std::vector<std::string>& processingOperations();
// Checks a recorded pipeline; the message names the step and the problem.
Status validateProcessing(const nlohmann::json& processing);
// A plain description of a step ("Rotate 90°").
std::string describeStep(const nlohmann::json& step);

// The pipeline applied to a picture. `mode` "binary" thresholds at one half unless a threshold
// step is recorded.
Result<GrayRaster> applyProcessing(const ColorPicture& picture, const nlohmann::json& processing, const std::string& mode);
// The same, starting from a grey raster (text and patterns, which have no colour).
Result<GrayRaster> applyProcessing(const GrayRaster& raster, const nlohmann::json& processing, const std::string& mode);

// The single steps, exposed for tests.
GrayRaster toGray(const ColorPicture& picture, const std::string& channel = "luminance");
GrayRaster cropped(const GrayRaster& r, double left, double bottom, double right, double top);
GrayRaster rotated(const GrayRaster& r, double degrees);
GrayRaster resampledArea(const GrayRaster& r, int nx, int ny);

}  // namespace lumaforge
