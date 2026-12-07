// How well a calculated irradiance reproduces a target, beyond ImageMetrics' similarity
// (REQ-CHAT-20261206-016, RES-LUMA-013): edges, coverage, uniformity, placement and size, and
// the errors of a grey target's dark, middle and bright parts.
//
// As in ImageMetrics, the result R is first scaled to the target's total (R' = R * sum T / sum R),
// so these describe the distribution; how much light arrives is measured separately. The lit
// cells are the mask (or, without one, the cells at or above half of T's peak); the edge cells
// are lit cells with an unlit 4-neighbour and unlit cells with a lit one.
//   edgeSharpness  mean |grad R'| / mean |grad T| over the edge cells (central differences):
//                  1 for edges as sharp as the target's; a step spread linearly over w cells
//                  gives 2 / w against a sharp step (whose central difference is half the step)
//   edgeWidth      cells: 0.8 (mean R' on the lit cells - mean R' on the others) / mean |grad R'|
//                  over the edge cells, the 10 % to 90 % width of a linear transition
//   coverage       the share of the lit cells where R' >= T / 2
//   uniformity     1 - std / mean of R' / T over the lit cells (1: every lit cell has its share;
//                  0 when the spread equals the mean; never below 0)
//   shift          cells: R''s centroid minus T's, along x and y
//   spread         R''s standard deviation about its centroid over T's, along x and y (1: the
//                  same size; above 1: larger)
//   regions        T's cells by level (dark below a third of the peak, bright from two thirds,
//                  middle between): mean T, mean R', the mean absolute error and the bias (mean
//                  R' - mean T), as fractions of T's peak
#pragma once
#include "optics/VectorRaster.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::optics {

struct RegionError {
    std::string name;  // "dark" | "middle" | "bright"
    int cells = 0;
    double meanTarget = 0, meanResult = 0, meanAbsoluteError = 0, bias = 0;  // fractions of T's peak
};

struct IrradianceQuality {
    double edgeSharpness = 0, edgeWidth = 0;
    double coverage = 0, uniformity = 0;
    double shiftX = 0, shiftY = 0;
    double spreadX = 1, spreadY = 1;
    int litCells = 0, edgeCells = 0;
    std::vector<RegionError> regions;
    nlohmann::json toJson() const;
};

// `mask` may be empty (the cells at or above half of T's peak). Both rasters have the same grid.
IrradianceQuality assessIrradiance(const Raster& result, const Raster& target, const std::vector<unsigned char>& mask = {});

}  // namespace resonant::optics
