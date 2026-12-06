// The project's target as the optical engine's target distribution (REQ-CHAT-20261206-015,
// RES-LUMA-009, ADR-000337).
//
// One rasterization serves the preview, the achievable-target assessment and the design:
//  1. The picture is read or drawn by the optical engine (src/core/optics, REQ-CHAT-20261206-003):
//     - text, patterns and custom definitions: makeTargetDistribution (kinds text, shapes, points,
//       values) over the target's rectangle;
//     - an imported PNG, JPEG or BMP: decodeImage (linear light; an HDR picture relative to its
//       peak), reduced by whole-pixel averaging to at most `maxPicture` pixels a side;
//     - an imported SVG: the engine's SVG reader drawn over the drawing's own view box.
//  2. LumaForge's recorded processing applies (TargetProcessing: crop, rotate, flip, resize,
//     aspect, invert, brightness, contrast, gamma, threshold, grey conversion; binary targets
//     thresholded at one half unless a threshold step says otherwise).
//  3. The processed picture is fitted to the target's rectangle (an image keeps its shape,
//     centred and padded dark, unless the target says "stretch") on a grid of `longestSide`
//     cells along its longer side.
//  4. The engine turns that grid into its TargetDistribution ("values": peak 1, the lit mask).
// The target's rectangle is the projected image: the projection's size wide, and as tall as the
// target's proportions (TargetSettings::height / width) make it.
#pragma once

#include "LumaProject.h"
#include "TargetProcessing.h"

#include "optics/TargetDistribution.h"

#include <nlohmann/json.hpp>

#include <string>
#include <utility>
#include <vector>

namespace lumaforge {

struct ProcessedTarget {
    std::string description;               // what was read or drawn, by the engine
    int sourceWidth = 0, sourceHeight = 0; // pixels of the picture read or drawn, before processing
    GrayRaster picture;                    // after processing, on its own pixel grid, [0, 1]
    GrayRaster fitted;                     // on the target grid, [0, 1], row 0 at the bottom
    double width = 0.0, height = 0.0;      // m: the target's rectangle
    std::vector<std::string> steps;        // the recorded processing, described
    bool hasDistribution = false;
    resonant::optics::TargetDistribution distribution;  // the engine's (peak 1), when the target is not dark
    std::string problem;                   // why there is no distribution

    nlohmann::json summary() const;  // sizes, steps, lit fraction, mean, the problem
};

// The target's rectangle on the projection surface (m): the projection's size wide.
std::pair<double, double> targetRectangle(const LumaProject& project);
// The grid over a rectangle with `longestSide` cells along its longer side (at least 8 a side).
std::pair<int, int> targetGrid(double width, double height, int longestSide);

// The engine specification a pattern draws over a width x height target (metres).
nlohmann::json patternSpec(const std::string& pattern, double width, double height);

// The pixel size of an image file's picture (PNG, JPEG, BMP: decoded; SVG: its view box), read
// by the engine; `extension` is ".png", ".jpg", ".bmp" or ".svg".
Result<std::pair<double, double>> pictureSize(const std::string& extension, const std::string& bytes);

// The processed target; fails when the target is empty or its file cannot be read.
Result<ProcessedTarget> processTarget(const LumaProject& project, int longestSide = 256, int maxPicture = 1024);

}  // namespace lumaforge
