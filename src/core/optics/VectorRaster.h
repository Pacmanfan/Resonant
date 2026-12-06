// Antialiased rasterization of vector shapes onto a target grid (REQ-CHAT-20261206-003, RES-COPT-016).
//
// Shapes are given in the grid's own continuous coordinates: x in [0, nx], y in [0, ny], cell
// (i, j) covering [i, i + 1] x [j, j + 1], y up (row j = 0 at the bottom). Coverage c is the
// fraction of a cell inside the shape, estimated on a 4 x 4 subsample grid (polygons) or from the
// distance to the stroke's centre line (strokes). A shape is painted over what is there, as a
// painter would: v <- v + (value - v) c, so a later, darker shape darkens what it covers.
#pragma once
#include <Eigen/Core>
#include <vector>

namespace resonant::optics {

using Polyline = std::vector<Eigen::Vector2d>;

struct Raster {
    int nx = 0, ny = 0;
    std::vector<double> v;  // row-major, j * nx + i
    Raster() = default;
    Raster(int w, int h, double fill = 0.0) : nx(w), ny(h), v(std::size_t(w) * h, fill) {}
    double& at(int i, int j) { return v[std::size_t(j) * nx + i]; }
    double at(int i, int j) const { return v[std::size_t(j) * nx + i]; }
};

// Fill closed polygons (several rings: holes by the even-odd rule, or the non-zero winding rule).
void fillPolygons(Raster& r, const std::vector<Polyline>& rings, double value = 1.0, bool evenOdd = true);
// Stroke polylines with round caps and joins, `width` in grid units.
void strokePolylines(Raster& r, const std::vector<Polyline>& lines, double width, double value = 1.0);

// A Gaussian blur (standard deviation in cells; edges extended), and an area-weighted resampling
// onto another grid over the same rectangle.
Raster blurred(const Raster& r, double sigma);
Raster resampled(const Raster& r, int nx, int ny);
// The value at continuous grid coordinates (cell centres at i + 0.5), bilinear, 0 outside.
double sampleBilinear(const Raster& r, double x, double y);

}  // namespace resonant::optics
