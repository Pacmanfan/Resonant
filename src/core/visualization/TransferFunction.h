#pragma once

// Transfer functions for volume rendering (REQ-CHAT-20261128-015, RES-VIS-022..024, ADR-000256).
//
// A transfer function says what colour and how much opacity a value contributes as a ray passes
// through it: a colour scale (range, scaling, map) for the colour, an opacity curve of control
// points over the same normalized value (piecewise linear, with a gamma for a nonlinear rise),
// a brightness (emission) factor, a density threshold below which nothing is drawn, a contrast
// (a power on the normalized value) and a gradient response (opacity weighted by the normalized
// gradient magnitude, so boundaries stand out). Opacity is stated per metre of ray: a cloud's
// appearance does not change when the volume is resampled or the step changes.
//
// The appearance presets - soft cloud, dense smoke, fine mist, luminous energy, transparent
// density, high-contrast scientific, multilayer - are transfer functions only: they change how
// the data are drawn, never the data. Nothing moves or billows unless the data does.

#include "foundation/Result.h"
#include "visualization/ColorMap.h"

#include <nlohmann/json.hpp>

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace resonant::visualization {

struct OpacityPoint {
    double position = 0.0;  // normalized value 0..1, increasing
    double opacity = 0.0;   // 0..1, relative to the transfer function's density
};

struct TransferFunction {
    std::string preset;  // the preset it was made from, or "custom"
    ColorScale scale;    // the colour (and the value -> 0..1 mapping the opacity curve reads)
    std::vector<OpacityPoint> opacity{{0.0, 0.0}, {1.0, 1.0}};
    double opacityGamma = 1.0;  // the curve's value raised to this power (nonlinear rise; 1: linear)
    double density = 50.0;      // extinction per metre at opacity 1 (1/m)
    double brightness = 1.0;    // emission relative to the colour
    double threshold = 0.0;     // normalized values below are transparent
    double contrast = 1.0;      // the normalized value raised to 1 / contrast before the colour and opacity are read
    double gradientResponse = 0.0;  // 0: opacity independent of the gradient; 1: proportional to the normalized gradient magnitude
    bool signedMagnitude = false;   // opacity from |value| on a symmetric scale (both signs visible), colour from the value

    Status validate() const;
    // The opacity curve at a normalized value (after threshold, contrast and gamma).
    double opacityAt(double t) const;
    // The table the GPU uses: 256 RGBA entries, colour from the scale's map and opacity from the
    // curve, over the normalized value.
    std::vector<std::array<float, 4>> table(const ColorMap& map) const;
};

const std::vector<std::string>& transferPresets();
// A preset for a resolved colour scale (the range comes from the scale).
Result<TransferFunction> transferPreset(std::string_view name, const ColorScale& resolved);

nlohmann::json toJson(const TransferFunction& tf);
Result<TransferFunction> transferFunctionFromJson(const nlohmann::json& value);

// Opacity per sample of length `step` (m) from an extinction coefficient (1/m): 1 - exp(-k step).
double sampleOpacity(double extinctionPerMetre, double step);

}  // namespace resonant::visualization
