#pragma once

// Contours of a real scalar dataset (REQ-CHAT-20261128-013, RES-VIS-016, ADR-000253): lines at
// levels and filled bands between levels, on planar structured grids and on triangle and
// quadrilateral surface meshes, from values at the points read linearly (the dataset's
// interpolation must be linear or element-shape on linear cells).
//
// - Grids: marching squares on each cell. A cell whose four corners alternate about the level
//   (a saddle) is resolved by the bilinear centre value, the mean of the corners (the
//   asymptotic decider). The crossings on the cell edges are exact for the bilinear surface;
//   between them the line is straight (the bilinear level set is a hyperbola arc).
// - Triangles: the level set of a linear triangle is a straight segment: exact.
// - Filled bands: triangles are clipped to the band exactly; a grid cell is split into four
//   triangles about its centre (centre value: the mean of the corners), so a band boundary in a
//   cell is the piecewise-linear interpolant's, not the bilinear one.
//
// Masked samples and cells with a masked corner are skipped (no contour is drawn through data
// that is not valid). Cell-constant data and complex values are refused: the level sets of a
// cell-constant field lie on cell faces (show it with discrete colours instead), and a complex
// value has no level (derive a real scalar first).

#include "foundation/Result.h"
#include "foundation/Types.h"
#include "visualization/ColorMap.h"
#include "visualization/FieldDataset.h"

#include <array>
#include <string>
#include <vector>

namespace resonant::visualization {

struct ContourLine {
    double level = 0.0;
    std::vector<std::array<Vec3, 2>> segments;
    std::vector<Vec3> labelAnchors;  // where to write the level, at least `labelSpacing` apart along the line set
    std::string label;               // "2.5 Pa"
};

struct ContourBand {
    double lower = 0.0, upper = 0.0;  // [lower, upper); the outermost bands are open (-inf / +inf)
    std::vector<std::array<Vec3, 3>> triangles;
    double area = 0.0;  // m^2
};

struct ContourSet {
    std::vector<ContourLine> lines;
    std::vector<ContourBand> bands;
    std::size_t skippedCells = 0;  // cells left out for a masked corner
    std::vector<std::string> notes;
};

// About `count` nice levels strictly inside [minimum, maximum] (decades on a logarithmic scale).
std::vector<double> automaticLevels(double minimum, double maximum, int count, Scaling scaling = Scaling::Linear);

// Lines at the levels. `labelSpacing` (m): 0 takes a fifth of the dataset's extent.
Result<ContourSet> contourLines(const FieldDataset& dataset, std::size_t frame, const std::vector<double>& levels, double labelSpacing = 0.0);
// Bands between consecutive levels (and below the first and above the last).
Result<ContourSet> filledContours(const FieldDataset& dataset, std::size_t frame, const std::vector<double>& levels);

}  // namespace resonant::visualization
