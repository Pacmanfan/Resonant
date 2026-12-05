#pragma once

// Isosurfaces and cross-sections (REQ-CHAT-20261128-018, RES-VIS-035..037, ADR-000261).
//
// Isosurfaces of a real scalar on a three-dimensional grid by marching tetrahedra: every grid
// cell is split into six tetrahedra along its main diagonal (the Freudenthal split, the same in
// every cell, so neighbouring cells share their face triangulation and the surface has no
// cracks), and in each tetrahedron the level set of the linear interpolant is one triangle or
// a quadrilateral. There is no case table to disambiguate: the result is the exact level set
// of the piecewise-linear interpolant of the samples. Vertices are shared along grid edges;
// normals point from the values above the level to those below, and the shading normal at a
// vertex is the data's gradient there (central differences, interpolated along the edge).
// The geometry is never smoothed: what the samples resolve is what is drawn.
//
// Several levels give nested or independent surfaces; a series gives one surface per frame.
// Cells with a masked sample are left out and counted. Cell-constant data is refused (its level
// sets are cell faces).
//
// A cross-section reads a dataset on a planar grid of points (its own interpolation decides
// how): the slice is a new, derived dataset, drawn like any planar field.

#include "foundation/Result.h"
#include "foundation/Types.h"
#include "visualization/DataGeometry.h"
#include "visualization/FieldDataset.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace resonant::visualization {

struct Isosurface {
    double level = 0.0;
    std::vector<Vec3> positions, normals;  // normals: unit, the data's -gradient direction (shading)
    std::vector<std::array<std::uint32_t, 3>> triangles;  // oriented: geometric normal from above the level to below
    double area = 0.0;                                    // m^2
    std::size_t skippedCells = 0;
};

struct IsosurfaceSet {
    std::vector<Isosurface> surfaces;  // one per level, in the order asked
    std::string unit;
    std::vector<std::string> notes;
};

// Whether a dataset has level sets to extract, with the reason when it has not: a real scalar of
// point samples read linearly on a three-dimensional grid. The extraction and the layer check
// (LayerStack::check) ask this one rule, so a layer the check accepts is drawn, and one the
// extraction would refuse is refused by the check for the same stated reason (REQ-CHAT-20261203-002).
Status isosurfaceSource(const FieldDataset& dataset);
Result<IsosurfaceSet> isosurfaces(const FieldDataset& dataset, std::size_t frame, const std::vector<double>& levels);
// The surface as a triangle mesh geometry (for colouring it by another quantity read on it).
Geometry surfaceGeometry(const Isosurface& surface);
// Another dataset read at the surface's vertices by its own interpolation (point values on the
// surface mesh; vertices where it has no value are masked).
Result<FieldDataset> sampleOnSurface(const FieldDataset& dataset, std::size_t frame, const Isosurface& surface);

// The dataset read on the points of `plane` (a planar structured grid): a derived dataset whose
// samples are the dataset's own interpolation at those points.
Result<FieldDataset> crossSection(const FieldDataset& dataset, std::size_t frame, const StructuredGrid& plane);

}  // namespace resonant::visualization
