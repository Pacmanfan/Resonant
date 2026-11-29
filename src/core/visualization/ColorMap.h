#pragma once

// Colour maps, colour scales and legends (REQ-CHAT-20261128-013, RES-VIS-013..015, ADR-000253).
//
// A colour map turns a normalized value t in [0, 1] into a colour; a colour scale turns a
// physical value into t: its range (automatic from the data or fixed), its scaling (linear,
// logarithmic, symmetric around zero), its thresholds (values outside are not drawn), its
// opacity and whether it is continuous or in discrete bands. A legend is what a viewer must
// show next to the picture: the quantity, its unit, the numeric range and ticks, the colours,
// and every note that changes how the colours are read (thresholds, masked samples, a
// logarithmic or cyclic scale, a derived quantity).
//
// Colours never replace the numbers: the legend's ticks are the scale's values, and a probe
// reads the dataset, not the picture.
//
// Built-in maps (each says what it is designed for):
//   viridis              sequential; perceptually uniform, readable in grey and with the common
//                        colour-vision deficiencies (van der Walt and Smith, matplotlib 2015;
//                        11 samples, linear between them, as the existing render layers use)
//   gray                 sequential; OKLab lightness 0.15 to 0.95 at zero chroma
//   blue-white-red       diverging; the render layers' cool-warm endpoints, linear in RGB
//   blue-orange          diverging; OKLab blue (hue 255 deg) and orange (hue 65 deg) arms of
//                        equal lightness rising to a white centre (blue and orange stay apart
//                        in the red-green deficiencies)
//   phase-circle         cyclic; an isoluminant circle in OKLab (L 0.72, chroma 0.11): equal
//                        steps of phase are equal steps of hue, no phase looks brighter
//   hue-wheel            cyclic; the render layers' HSV hue wheel (not perceptually uniform)
//   categories           qualitative; 10 OKLab hues with alternating lightness, for indices

#include "foundation/Result.h"
#include "visualization/DataMetadata.h"
#include "visualization/FieldDataset.h"

#include <nlohmann/json.hpp>

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace resonant::visualization {

struct Rgb {
    double r = 0.0, g = 0.0, b = 0.0;  // sRGB, 0..1
    friend bool operator==(const Rgb&, const Rgb&) = default;
};

// OKLab (Ottosson 2020) for building and checking perceptual properties.
struct Oklab {
    double l = 0.0, a = 0.0, b = 0.0;
};
Oklab toOklab(const Rgb& srgb);
Rgb fromOklab(const Oklab& lab);  // clipped to the sRGB gamut

enum class ColorMapKind { Sequential, Diverging, Cyclic, Qualitative };
std::string_view toString(ColorMapKind kind);
std::optional<ColorMapKind> colorMapKindFromString(std::string_view text);

struct ColorStop {
    double position = 0.0;  // 0..1, increasing
    Rgb color;
};

struct ColorMap {
    std::string id, name;
    ColorMapKind kind = ColorMapKind::Sequential;
    std::vector<ColorStop> stops;  // first at 0, last at 1; a cyclic map ends where it starts
    std::string description;       // what it is designed for, and its source
    bool builtIn = false;

    // The colour at t: linear in sRGB between stops; a cyclic map wraps t, the others clamp it.
    Rgb at(double t) const;
    Status validate() const;
};

const std::vector<ColorMap>& builtInColorMaps();
const ColorMap* findColorMap(std::string_view id);
// The map a quantity reads best with: cyclic for a phase (unit rad), diverging for a signed
// quantity, qualitative for categories, sequential otherwise.
const ColorMap& defaultColorMap(const FieldDataset& dataset);

// A custom map: {"id", "name", "kind", "description", "stops": [[t, r, g, b], ...]}.
nlohmann::json toJson(const ColorMap& map);
Result<ColorMap> colorMapFromJson(const nlohmann::json& value);

enum class Scaling {
    Linear,      // t = (v - min) / (max - min)
    Logarithmic, // t = log(v / min) / log(max / min), min > 0; v <= 0 has no colour
    Symmetric    // linear over [-m, m] with m = max(|min|, |max|): zero is the centre
};
std::string_view toString(Scaling scaling);
std::optional<Scaling> scalingFromString(std::string_view text);

struct ColorScale {
    std::string colorMap = "viridis";
    Scaling scaling = Scaling::Linear;
    bool automaticRange = true;
    double minimum = 0.0, maximum = 1.0;  // the fixed range, or the range found (resolve())
    int bands = 0;                        // 0: continuous; n > 1: n discrete bands of equal width in t
    std::optional<double> below, above;   // thresholds: values below / above are not drawn
    double opacity = 1.0;

    Status validate() const;
};

// The scale with its range taken from the data when automatic (the scale stays marked
// automatic; its minimum and maximum are then the range found): the smallest and largest valid
// real value of a real scalar dataset (one frame or all), positive only for a logarithmic
// scale. A dataset that is not a real scalar is refused (derive a scalar first).
Result<ColorScale> resolve(const ColorScale& scale, const FieldDataset& dataset, std::optional<std::size_t> frame = std::nullopt);

// t in [0, 1] of a value, or nothing when the value is not drawn (a threshold, a non-positive
// value on a logarithmic scale, not finite). Discrete bands snap t to the band's centre.
std::optional<double> normalized(const ColorScale& resolved, const ColorMap& map, double value);
// The colour and opacity of a value (nothing when not drawn).
std::optional<std::array<double, 4>> colorOf(const ColorScale& resolved, const ColorMap& map, double value);

// "Nice" values (1, 2, 2.5, 5 times a power of ten) spanning [lo, hi], about `target` of them,
// all inside the interval; decades (and 2, 5 within few decades) for a logarithmic scale.
std::vector<double> niceTicks(double lo, double hi, int target, Scaling scaling = Scaling::Linear);
// A value written with the precision its step needs ("0.25", "1.5e+03").
std::string formatTick(double value, double step);

struct LegendTick {
    double value = 0.0;
    double position = 0.0;  // t in [0, 1] along the colour bar
    std::string label;
};

struct Legend {
    std::string title;  // the quantity's name
    std::string unit;
    std::string colorMap;
    ColorMapKind kind = ColorMapKind::Sequential;
    Scaling scaling = Scaling::Linear;
    double minimum = 0.0, maximum = 0.0;
    int bands = 0;
    std::vector<Rgb> colors;  // the bar, bottom to top (the bands' colours when discrete)
    std::vector<LegendTick> ticks;
    std::vector<std::string> categories;  // a qualitative legend: one entry per colour
    std::vector<std::string> notes;       // what changes how the colours are read
};

// The legend of a resolved scale for a dataset (its quantity, unit, mask, derivation and
// categories are read from the dataset).
Legend makeLegend(const ColorScale& resolved, const ColorMap& map, const FieldDataset& dataset);

}  // namespace resonant::visualization
