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

// The window's picture adjustments: one control per step, in a fixed order (grey conversion,
// crop, rotate, mirror left-right, mirror top-bottom, aspect, resize, invert, brightness, contrast,
// gamma, threshold). The recorded pipeline is general (any steps in any order, through the API);
// the window shows it with these controls when it has this form, and says otherwise.
struct PictureAdjustments {
    std::string channel = "luminance";  // grey conversion of a colour picture
    double cutLeft = 0.0, cutRight = 0.0, cutTop = 0.0, cutBottom = 0.0;  // fractions cut from each edge
    double rotate = 0.0;                // degrees, counter-clockwise
    bool mirrorLeftRight = false, mirrorTopBottom = false;
    double aspect = 0.0;                // width / height; 0 keeps the picture's
    std::string aspectFit = "crop";     // crop | pad
    int resizeWidth = 0;                // pixels across; 0 keeps the resolution (the height follows the shape)
    bool invert = false;
    double brightness = 0.0, contrast = 1.0, gamma = 1.0;
    double threshold = 0.5;             // black and white targets only

    // The pipeline for a picture of sourceWidth x sourceHeight pixels; `binary`: whether the
    // threshold is recorded (a black-and-white target; one half is the default and not recorded).
    nlohmann::json processing(int sourceWidth, int sourceHeight, bool binary) const;
    // The picture's width over height just before the resize step.
    double aspectBeforeResize(int sourceWidth, int sourceHeight) const;
};
// The adjustments a pipeline of that form records; nothing when it has another form.
bool adjustmentsOf(const nlohmann::json& processing, PictureAdjustments& out);

// The single steps, exposed for tests.
GrayRaster toGray(const ColorPicture& picture, const std::string& channel = "luminance");
GrayRaster cropped(const GrayRaster& r, double left, double bottom, double right, double top);
GrayRaster rotated(const GrayRaster& r, double degrees);
GrayRaster resampledArea(const GrayRaster& r, int nx, int ny);

}  // namespace lumaforge
