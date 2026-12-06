// A built-in sans-serif stroke font for text targets (REQ-CHAT-20261206-003, RES-COPT-016).
//
// Each glyph is a set of centre lines drawn with a round pen: a geometric sans-serif whose weight
// is the pen's width (light 0.08, regular 0.12, bold 0.17, black 0.22 cap heights). It covers
// A-Z, 0-9, space and . , - ! ? ' : / + & ( ); lower-case letters are drawn as capitals and any
// other character as '?'. The glyphs were drawn for Resonant (no font file is copied), so text
// targets need no font licence; a TrueType file may be named instead (TargetDistribution).
#pragma once
#include "optics/VectorRaster.h"

#include <string>
#include <vector>

namespace resonant::optics {

struct TextStyle {
    std::string weight = "bold";  // light | regular | bold | black
    double letterSpacing = 0.2;   // between glyphs' pen outlines, in cap heights
    double lineSpacing = 1.6;     // baseline to baseline, in cap heights
};

// The text's centre lines in cap-height units: the first line's baseline at y = 0, each later
// line lineSpacing lower, each line centred on x = 0.
struct TextLayout {
    std::vector<Polyline> strokes;
    double pen = 0.17;                 // the pen's width (cap heights)
    double left = 0, right = 0;        // the extent of the inked area, pen included
    double bottom = 0, top = 0;
    int lines = 0;
};

double penWidth(const std::string& weight);  // 0 for an unknown weight
TextLayout layoutText(const std::string& text, const TextStyle& style);

}  // namespace resonant::optics
