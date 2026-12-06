// A reader for the shapes of an SVG drawing, for vector targets (REQ-CHAT-20261206-003, RES-COPT-016).
//
// The subset: <svg> (viewBox, else width and height), <g>, <path> (every command, elliptical
// arcs included), <rect> (no rounded corners), <circle>, <ellipse>, <polygon>, <polyline> and
// <line>, the attributes fill, fill-rule, fill-opacity, opacity, stroke, stroke-width and
// transform (matrix, translate, scale, rotate, skewX, skewY), the same properties in a style
// attribute, and nested transforms. Colours are not read: a filled or stroked shape is light,
// with its opacity as its brightness. Curves are flattened to polylines. Anything else (text,
// gradients, clipping, <use>, CSS classes) is ignored and counted.
#pragma once
#include "foundation/Result.h"
#include "optics/VectorRaster.h"

#include <string>
#include <vector>

namespace resonant::optics {

struct SvgShape {
    std::vector<Polyline> rings;  // drawing coordinates (y down, as in SVG)
    bool filled = true;
    bool evenOdd = false;
    double strokeWidth = 0;       // drawing units; 0: not stroked
    double opacity = 1.0;
};

struct SvgDrawing {
    double minX = 0, minY = 0, width = 0, height = 0;  // the view box
    std::vector<SvgShape> shapes;
    int ignored = 0;  // elements outside the subset
};

Result<SvgDrawing> parseSvg(const std::string& text);
Result<SvgDrawing> readSvgFile(const std::string& path);

}  // namespace resonant::optics
