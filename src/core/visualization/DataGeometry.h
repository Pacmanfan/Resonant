#pragma once

// Where the values of a dataset live (REQ-CHAT-20261128-012, RES-VIS-004, ADR-000248).
//
// - Point sets: positions without connectivity.
// - Structured grids: sample (iu, iv, iw) at origin + iu/(nu-1) axisU + iv/(nv-1) axisV +
//   iw/(nw-1) axisW, stored at index iu + nu * (iv + nv * iw) - the convention of the acoustic
//   field grid, the electromagnetic sample grid, the full-wave snapshot frame and the render
//   layers, so a solver's array is used as it is. An axis with one sample is not sampled
//   (its vector may be zero). Cells are the boxes between neighbouring samples.
// - Cell meshes: points and cells of stated types (vertices, lines, triangles, quadrilaterals,
//   tetrahedra, 8-node and 20-node hexahedra in the node order of mechanics/StructuralModel),
//   with an optional region per cell; connectivity is kept, never re-derived.
// - Sampled axes: a non-spatial axis - time, frequency, a swept quantity - for measured series.
//
// Regions (material regions, layers) and features (layer boundaries, interfaces, outlines)
// are part of the geometry, so every field on it shares them.

#include "foundation/Result.h"
#include "foundation/Types.h"
#include "visualization/DataMetadata.h"
#include "visualization/ValueBuffer.h"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace resonant::visualization {

enum class GeometryKind { Points, Grid, Mesh, Axis };
enum class CellType { Vertex, Line, Triangle, Quad, Tetra, Hexa, Hexa20 };
enum class FeatureKind { LayerBoundary, Interface, Outline, Boundary, Direction };

std::string_view toString(GeometryKind value);
std::string_view toString(CellType value);
std::string_view toString(FeatureKind value);
std::optional<GeometryKind> geometryKindFromString(std::string_view text);
std::optional<CellType> cellTypeFromString(std::string_view text);
std::optional<FeatureKind> featureKindFromString(std::string_view text);
int nodeCount(CellType type);
int dimensionOf(CellType type);  // 0 vertex, 1 line, 2 triangle and quad, 3 solids

struct StructuredGrid {
    Vec3 origin = Vec3::Zero();
    Vec3 axisU = Vec3::UnitX(), axisV = Vec3::UnitY(), axisW = Vec3::Zero();
    int nu = 1, nv = 1, nw = 1;

    std::size_t pointCount() const { return static_cast<std::size_t>(nu) * static_cast<std::size_t>(nv) * static_cast<std::size_t>(nw); }
    // The boxes between samples along the sampled axes.
    std::size_t cellCount() const;
    std::size_t index(int iu, int iv, int iw) const
    {
        return static_cast<std::size_t>(iu) + static_cast<std::size_t>(nu) * (static_cast<std::size_t>(iv) + static_cast<std::size_t>(nv) * static_cast<std::size_t>(iw));
    }
    Vec3 point(int iu, int iv, int iw) const;
    int dimension() const { return (nu > 1) + (nv > 1) + (nw > 1); }
    // Largest distance between neighbouring samples along a sampled axis.
    double maxSpacing() const;
    Status validate() const;
};

struct CellMesh {
    // Shared, so a solver's node array can be used without copying (an aliasing shared_ptr).
    std::shared_ptr<const std::vector<Vec3>> points;
    std::vector<CellType> types;
    std::vector<std::uint32_t> connectivity;  // the nodes of every cell, one after the other
    std::vector<std::uint32_t> offsets;       // cells + 1 entries: cell c uses connectivity[offsets[c] .. offsets[c + 1])
    std::vector<std::int32_t> cellRegion;     // empty, or one region index per cell (-1: none)

    std::size_t pointCount() const { return points ? points->size() : 0; }
    std::size_t cellCount() const { return types.size(); }
    int nodesOf(std::size_t cell) const { return static_cast<int>(offsets[cell + 1] - offsets[cell]); }
    std::uint32_t node(std::size_t cell, int local) const { return connectivity[offsets[cell] + static_cast<std::size_t>(local)]; }
    void addCell(CellType type, const std::vector<std::uint32_t>& nodes);
    Status validate(std::size_t regionCount) const;
};

// A non-spatial axis: uniform (start + i step) or listed values, in the stated quantity's unit.
struct SampledAxis {
    QuantityInfo quantity;
    std::size_t count = 0;
    double start = 0.0, step = 0.0;  // uniform when `values` is empty
    std::optional<ValueView> values;  // real, strictly increasing
    double at(std::size_t i) const { return values ? values->real(i) : start + static_cast<double>(i) * step; }
    Status validate() const;
};

// What a region is (REQ-CHAT-20261128-021, RES-VIS-051): "layer", "coating", "grain",
// "inclusion", "pore", "phase", "interface", "domain" (a solver's material domain), or empty
// when the source does not say.
struct Region {
    std::string id, label, material;
    std::string kind = {};  // a default, so the aggregate initializers of the three first fields stay complete
};
bool regionKindIsKnown(std::string_view kind);

struct Feature {
    FeatureKind kind = FeatureKind::Outline;
    std::string id, label, description;
    std::vector<std::array<Vec3, 2>> segments;
};

struct Geometry {
    GeometryKind kind = GeometryKind::Points;
    std::shared_ptr<const std::vector<Vec3>> points;  // Points
    StructuredGrid grid;                               // Grid
    CellMesh mesh;                                     // Mesh
    SampledAxis axis;                                  // Axis
    std::vector<Region> regions;
    std::vector<Feature> features;

    static Geometry ofPoints(std::shared_ptr<const std::vector<Vec3>> points);
    static Geometry ofGrid(const StructuredGrid& grid);
    static Geometry ofMesh(CellMesh mesh);
    static Geometry ofAxis(SampledAxis axis);

    std::size_t pointCount() const;
    std::size_t cellCount() const;
    // The dimension of the domain the samples cover: 0 points or an abstract axis, 1 lines,
    // 2 surfaces, 3 volumes (a mesh: its highest cell dimension).
    int domainDimension() const;
    // Position of point i (Points, Grid, Mesh); an axis has none.
    Vec3 position(std::size_t i) const;
    // Largest distance between neighbouring samples: grid spacing, or the largest mesh edge.
    double characteristicSpacing() const;
    Status validate() const;
};

}  // namespace resonant::visualization
