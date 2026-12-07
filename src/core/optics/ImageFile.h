// Images and font files for targets and reports (REQ-CHAT-20261206-003, RES-COPT-016, RES-COPT-019).
//
// Reading: PNG, JPEG, BMP, TGA, GIF (first frame), PSD (composite), HDR and PNM through stb_image
// (MIT; third_party/stb). Writing: PNG through stb_image_write: grey, colour (REQ-CHAT-20261206-004)
// and diverging pictures. Text in a TrueType font through stb_truetype. Rasters here have y up:
// row 0 is the bottom of the picture.
#pragma once
#include "foundation/Result.h"
#include "optics/VectorRaster.h"

#include <cstdint>
#include <string>
#include <vector>

namespace resonant::optics {

struct ColorImage {
    int width = 0, height = 0;
    std::vector<float> rgb;  // linear (sRGB decoded) red, green, blue in [0, 1] (HDR: unbounded), row 0 at the bottom
    double luminance(int i, int j) const;  // Rec. 709 weights
    double channel(int i, int j, int c) const { return rgb[(std::size_t(j) * width + i) * 3 + c]; }
};

// `linear`: decode sRGB to linear light (false: keep the stored values).
Result<ColorImage> readImage(const std::string& path, bool linear = true);
Result<ColorImage> decodeImage(const std::vector<std::uint8_t>& bytes, bool linear = true);

// A grey picture of `values` (y up) scaled so that `white` is 1, sRGB encoded.
Status writeGrayPng(const std::string& path, const Raster& values, double white);
// A colour picture (linear light, y up) scaled so that `white` is 1 in each channel, sRGB encoded.
Status writeColorPng(const std::string& path, const ColorImage& image, double white = 1.0);
// A heat map (viridis, perceptually uniform: dark blue at 0, yellow at `top`) of values (y up)
// (REQ-CHAT-20261206-005: irradiance and energy density on one scale).
Status writeHeatmapPng(const std::string& path, const Raster& values, double top);
// A diverging picture (blue negative, white zero, red positive) of values in [-range, range].
Status writeDivergingPng(const std::string& path, const Raster& values, double range);

// The coverage of `text` set in a TrueType font, cap height about `pixels` rows, y up, with a margin
// of half a cap height. Lines separated by '\n' are centred.
Result<Raster> renderTrueType(const std::string& fontPath, const std::string& text, double pixels, double lineSpacing = 1.6);

}  // namespace resonant::optics
