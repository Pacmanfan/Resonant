// Closed solids from height functions, in double precision (REQ-CHAT-20261206-017, RES-LUMA-015,
// ADR-000337 decision 5).
//
// Two constructions, both closed and consistently oriented (outward) by construction:
// - a relief: a solid standing on the plane z = base over a rectilinear grid of cells. Each cell
//   is empty, flat (a constant top) or follows a height function (its top's corners are the
//   function's values at the grid's nodes; two triangles per cell). Where two neighbouring cells'
//   tops differ along their shared edge a vertical wall joins them. Molds, masters, mold boxes and
//   frames are reliefs: a cavity floor, a rim, channels, posts and keys are cells of the grid.
// - a slab: a solid between a top and a bottom height function over a rectangle, each sampled on
//   its own grid, with sides joining them. A plate whose two faces are both shaped is a slab.
//
// A height function's values at the grid's nodes are the solid's vertices exactly; between the
// nodes the solid is the triangles' planes, so the deviation there is the sampling's (measured by
// FabricationGeometry's traceability). Nothing here knows about optics: the caller supplies the
// functions.
#pragma once

#include "foundation/Result.h"
#include "geometry/StepWriter.h"

#include <functional>
#include <string>
#include <vector>

namespace resonant::fabrication {

using geometry::NamedSolid;

// A height z(x, y), in metres.
using HeightFunction = std::function<double(double x, double y)>;

struct ReliefGrid {
    enum class Cell : unsigned char { Empty, Flat, Surface };

    std::vector<double> xs, ys;  // cell boundaries, strictly increasing (m)
    double base = 0.0;           // m: the flat bottom
    std::vector<Cell> cells;     // j * nx() + i
    std::vector<double> levels;  // a Flat cell's top (m)
    HeightFunction surface;      // the Surface cells' top

    int nx() const { return int(xs.size()) - 1; }
    int ny() const { return int(ys.size()) - 1; }
    // Every cell `kind` (Flat at `level`).
    void fill(Cell kind, double level = 0.0);
    void set(int i, int j, Cell kind, double level = 0.0);
    Cell cell(int i, int j) const { return cells[std::size_t(j) * std::size_t(nx()) + std::size_t(i)]; }
    double centerX(int i) const { return 0.5 * (xs[std::size_t(i)] + xs[std::size_t(i) + 1]); }
    double centerY(int j) const { return 0.5 * (ys[std::size_t(j)] + ys[std::size_t(j) + 1]); }
};

// Refused: a malformed grid, a Surface cell without a surface, a non-finite height, a top at or
// below the base, neighbouring tops that cross along their shared edge (the wall between them
// would not be a simple strip), two diagonal cells that meet only at a corner at some height (four
// walls on one edge: not manifold), no filled cell.
Result<NamedSolid> buildRelief(const ReliefGrid& grid, const std::string& name, const std::string& description = {});

// One face of a slab: its sample lines over the rectangle (each list includes the rectangle's
// edges) and its height.
struct SlabFace {
    std::vector<double> xs, ys;
    HeightFunction height;
};
// The solid between `top` and `bottom` over the same rectangle. Refused: different rectangles,
// fewer than two lines, a non-finite height, the bottom not strictly below the top.
Result<NamedSolid> buildSlab(const SlabFace& top, const SlabFace& bottom, const std::string& name, const std::string& description = {});

// `cells` + 1 lines from `from` to `to`, evenly spaced, both ends included.
std::vector<double> evenLines(double from, double to, int cells);
// The lines sorted, without the ones closer than `tolerance` to the previous one.
std::vector<double> mergeLines(std::vector<double> lines, double tolerance = 1e-9);

}  // namespace resonant::fabrication
