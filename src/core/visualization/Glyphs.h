#pragma once

// Vector glyphs (REQ-CHAT-20261128-014, RES-VIS-019..021, ADR-000254): one oriented glyph per
// sampled point of a real vector dataset - arrows, cones, lines (a hedgehog), ribbons, or axes
// for directions whose sign means nothing (principal directions).
//
// Each glyph starts at its sample point and points along the vector in the dataset's frame. Its
// length is either proportional to the vector's magnitude (`scale` metres per unit of the
// quantity, so the picture has a stated length scale: "1 cm = 20 V/m") or fixed (direction
// only). Sampling: every `stride`-th sample of the data, or the data read at the points of a
// regular grid by the dataset's own interpolation (masked points and points where no value
// exists are left out and counted). Normalization divides by the largest magnitude shown and
// says so. Colour is a value per glyph (the magnitude, or any scalar dataset read at the glyph)
// mapped through a colour scale, or one colour.
//
// Nothing is drawn that the data does not contain: a complex (harmonic) vector is refused - an
// instant is chosen first (visualization::instantaneous) - and an axis dataset cannot be drawn
// with arrow heads.

#include "foundation/Result.h"
#include "foundation/Types.h"
#include "visualization/FieldDataset.h"

#include <optional>
#include <string>
#include <vector>

namespace resonant::visualization {

enum class GlyphShape { Arrow, Cone, Line, Ribbon, Axis };
enum class GlyphLength { Magnitude, Fixed };
enum class GlyphColor { Magnitude, Dataset, Constant };
std::string_view toString(GlyphShape shape);
std::optional<GlyphShape> glyphShapeFromString(std::string_view text);

struct GlyphOptions {
    GlyphShape shape = GlyphShape::Arrow;
    GlyphLength length = GlyphLength::Magnitude;
    // Magnitude: metres of glyph per unit of the quantity; 0 picks the scale at which the
    // largest glyph is as long as the spacing between glyphs.
    double scale = 0.0;
    double fixedLength = 0.0;    // m, GlyphLength::Fixed (0: the spacing between glyphs)
    double width = 0.0;          // m, the glyph's thickness (0: a tenth of its spacing)
    bool normalize = false;      // divide every magnitude by the largest shown
    double minimumMagnitude = 0.0;  // glyphs below this magnitude are left out (and counted)
    // Sampling: every stride-th sample along each grid axis (or every stride-th point of a
    // mesh or a point set) ...
    int stride = 1;
    // ... or, when set, the data read at the points of this grid by its own interpolation.
    std::optional<StructuredGrid> resample;
    GlyphColor color = GlyphColor::Magnitude;
    std::shared_ptr<const FieldDataset> colorDataset;  // GlyphColor::Dataset: a real scalar read at every glyph
    double opacity = 1.0;
};

struct Glyph {
    Vec3 base = Vec3::Zero();
    Vec3 direction = Vec3::UnitX();  // unit
    double length = 0.0;             // m, as drawn
    double magnitude = 0.0;          // |v| in the quantity's unit (before normalization)
    double colorValue = 0.0;         // what the colour scale maps
};

struct GlyphSet {
    std::vector<Glyph> glyphs;
    GlyphShape shape = GlyphShape::Arrow;
    double scale = 0.0;      // m per unit (magnitude-scaled glyphs), 0 for fixed length
    double width = 0.0;      // m
    double spacing = 0.0;    // m, between neighbouring glyphs
    double largest = 0.0;    // the largest magnitude shown
    double opacity = 1.0;
    std::string unit;        // of the magnitude
    std::string colorUnit;   // of the colour value
    std::size_t leftOut = 0; // masked, without a value, below the minimum or of zero length
    std::vector<std::string> notes;  // the length scale and everything else a legend must say
};

Result<GlyphSet> vectorGlyphs(const FieldDataset& dataset, std::size_t frame, const GlyphOptions& options = {});

// Every n-th glyph of a set when it holds more than `budget` (REQ-CHAT-20261128-028, RES-VIS-080):
// the notice is added to the set's notes; a set within its budget is returned unchanged.
GlyphSet decimateGlyphs(const GlyphSet& glyphs, std::size_t budget);

}  // namespace resonant::visualization
