#include "visualization/Structures.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <map>

#include "foundation/Dimensions.h"

namespace resonant::visualization {

namespace {

std::string number(double v)
{
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.4g", v);
    return buffer;
}

// Faces of the solid cells, outward for positively oriented cells.
constexpr int kTetFaces[4][3] = {{0, 2, 1}, {0, 1, 3}, {1, 2, 3}, {0, 3, 2}};
constexpr int kHexFaces[6][4] = {{0, 3, 2, 1}, {4, 5, 6, 7}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}};
// The mid-edge node of the 20-node hexahedron between two corners.
int midEdge(int a, int b)
{
    static const std::map<std::pair<int, int>, int> edges = {{{0, 1}, 8},  {{1, 2}, 9},  {{2, 3}, 10}, {{0, 3}, 11}, {{4, 5}, 12}, {{5, 6}, 13},
                                                             {{6, 7}, 14}, {{4, 7}, 15}, {{0, 4}, 16}, {{1, 5}, 17}, {{2, 6}, 18}, {{3, 7}, 19}};
    return edges.at(std::minmax(a, b));
}

double extentOf(const Geometry& g)
{
    Vec3 lo = Vec3::Constant(std::numeric_limits<double>::infinity()), hi = -lo;
    for (std::size_t i = 0; i < g.pointCount(); ++i) {
        lo = lo.cwiseMin(g.position(i));
        hi = hi.cwiseMax(g.position(i));
    }
    return lo.allFinite() ? (hi - lo).norm() : 0.0;
}

// A grid as a mesh of quadrilaterals (planar) or hexahedra (volume) on the same point order.
CellMesh gridMesh(const StructuredGrid& g, std::shared_ptr<const std::vector<Vec3>> points)
{
    CellMesh m;
    m.points = std::move(points);
    const auto id = [&](int u, int v, int w) { return static_cast<std::uint32_t>(g.index(u, v, w)); };
    if (g.dimension() == 3) {
        for (int w = 0; w + 1 < g.nw; ++w)
            for (int v = 0; v + 1 < g.nv; ++v)
                for (int u = 0; u + 1 < g.nu; ++u)
                    m.addCell(CellType::Hexa, {id(u, v, w), id(u + 1, v, w), id(u + 1, v + 1, w), id(u, v + 1, w), id(u, v, w + 1), id(u + 1, v, w + 1),
                                               id(u + 1, v + 1, w + 1), id(u, v + 1, w + 1)});
    } else {
        const int n[3] = {g.nu, g.nv, g.nw};
        int axes[2] = {0, 1}, k = 0;
        for (int a = 0; a < 3 && k < 2; ++a)
            if (n[a] > 1)
                axes[k++] = a;
        for (int j = 0; j + 1 < n[axes[1]]; ++j)
            for (int i = 0; i + 1 < n[axes[0]]; ++i) {
                const auto at = [&](int a, int b) {
                    int c[3] = {0, 0, 0};
                    c[axes[0]] = a;
                    c[axes[1]] = b;
                    return id(c[0], c[1], c[2]);
                };
                m.addCell(CellType::Quad, {at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)});
            }
    }
    if (m.offsets.empty())
        m.offsets.push_back(0);
    return m;
}

}  // namespace

Result<SolidSurface> outerSurface(const Geometry& solid)
{
    using R = Result<SolidSurface>;
    if (Status s = solid.validate(); !s)
        return R::failure(s.message());
    if (solid.kind != GeometryKind::Mesh)
        return R::failure("the outer surface is taken of a cell mesh");
    const CellMesh& m = solid.mesh;
    struct Face {
        std::size_t cell;
        std::vector<int> local;  // corner nodes (outward order)
    };
    std::map<std::vector<std::uint32_t>, std::vector<Face>> faces;
    std::vector<std::pair<std::size_t, std::vector<std::uint32_t>>> surfaceCells;  // 2D cells kept as they are
    for (std::size_t c = 0; c < m.cellCount(); ++c) {
        const CellType t = m.types[c];
        const auto add = [&](std::vector<int> local) {
            std::vector<std::uint32_t> key;
            for (int l : local)
                key.push_back(m.node(c, l));
            std::sort(key.begin(), key.end());
            faces[key].push_back({c, std::move(local)});
        };
        if (t == CellType::Tetra)
            for (const auto& f : kTetFaces)
                add({f[0], f[1], f[2]});
        else if (t == CellType::Hexa || t == CellType::Hexa20)
            for (const auto& f : kHexFaces)
                add({f[0], f[1], f[2], f[3]});
        else if (t == CellType::Triangle || t == CellType::Quad) {
            std::vector<std::uint32_t> nodes;
            for (int k = 0; k < m.nodesOf(c); ++k)
                nodes.push_back(m.node(c, k));
            surfaceCells.push_back({c, nodes});
        }
    }
    SolidSurface out;
    CellMesh surface;
    surface.points = m.points;  // the same points: point values carry over without a copy
    const bool regions = !m.cellRegion.empty();
    for (const auto& [key, list] : faces) {
        if (list.size() != 1)
            continue;
        const Face& f = list.front();
        ++out.faces;
        const auto node = [&](int local) { return m.node(f.cell, local); };
        std::vector<std::array<std::uint32_t, 3>> tris;
        if (f.local.size() == 3) {
            tris.push_back({node(f.local[0]), node(f.local[1]), node(f.local[2])});
        } else if (m.types[f.cell] == CellType::Hexa20) {
            // The 8-node face: a triangle at each corner and two across its mid-edge nodes.
            std::array<std::uint32_t, 4> corner{}, mid{};
            for (int k = 0; k < 4; ++k) {
                corner[static_cast<std::size_t>(k)] = node(f.local[static_cast<std::size_t>(k)]);
                mid[static_cast<std::size_t>(k)] = node(midEdge(f.local[static_cast<std::size_t>(k)], f.local[static_cast<std::size_t>((k + 1) % 4)]));
            }
            for (int k = 0; k < 4; ++k)
                tris.push_back({corner[static_cast<std::size_t>(k)], mid[static_cast<std::size_t>(k)], mid[static_cast<std::size_t>((k + 3) % 4)]});
            tris.push_back({mid[0], mid[1], mid[2]});
            tris.push_back({mid[0], mid[2], mid[3]});
        } else {
            tris.push_back({node(f.local[0]), node(f.local[1]), node(f.local[2])});
            tris.push_back({node(f.local[0]), node(f.local[2]), node(f.local[3])});
        }
        for (const auto& t : tris) {
            surface.addCell(CellType::Triangle, {t[0], t[1], t[2]});
            out.cellOfTriangle.push_back(f.cell);
            if (regions)
                surface.cellRegion.push_back(m.cellRegion[f.cell]);
        }
    }
    for (const auto& [c, nodes] : surfaceCells) {
        if (nodes.size() == 3) {
            surface.addCell(CellType::Triangle, nodes);
            out.cellOfTriangle.push_back(c);
            if (regions)
                surface.cellRegion.push_back(m.cellRegion[c]);
        } else {
            for (const auto& t : {std::array<std::uint32_t, 3>{nodes[0], nodes[1], nodes[2]}, std::array<std::uint32_t, 3>{nodes[0], nodes[2], nodes[3]}}) {
                surface.addCell(CellType::Triangle, {t[0], t[1], t[2]});
                out.cellOfTriangle.push_back(c);
                if (regions)
                    surface.cellRegion.push_back(m.cellRegion[c]);
            }
        }
    }
    if (surface.offsets.empty())
        surface.offsets.push_back(0);
    Geometry g = Geometry::ofMesh(std::move(surface));
    g.regions = solid.regions;
    g.features = solid.features;
    out.geometry = std::make_shared<const Geometry>(std::move(g));
    for (CellType t : m.types)
        if (t == CellType::Hexa20) {
            out.notes.push_back("20-node faces are drawn through their corner and mid-edge nodes as six triangles (linear between the nodes)");
            break;
        }
    return out;
}

Result<FieldDataset> onSurface(const FieldDataset& d, const SolidSurface& s)
{
    using R = Result<FieldDataset>;
    if (Status v = d.validate(); !v)
        return R::failure(v.message());
    if (d.geometry->kind != GeometryKind::Mesh || !s.geometry || d.geometry->mesh.points != s.geometry->mesh.points)
        return R::failure("the dataset is not on the solid this surface was taken of");
    FieldDataset out = d;
    out.geometry = s.geometry;
    out.metadata.assumptions.push_back("drawn on the outer surface of the solid");
    if (d.association == Association::Point) {
        // The same points: the values are used as they are.
        if (d.metadata.interpolation == Interpolation::ElementShape)
            out.metadata.interpolation = Interpolation::Linear;
        for (const std::string& n : s.notes)
            out.metadata.assumptions.push_back(n);
        if (Status v = out.validate(); !v)
            return R::failure(v.message());
        return out;
    }
    // Cell values: each triangle takes its cell's (copied: one value per triangle).
    out.frames.clear();
    for (const FieldFrame& f : d.frames) {
        FieldFrame g;
        g.time = f.time;
        for (const ValueView& v : f.components) {
            if (v.complex()) {
                std::vector<std::complex<double>> values;
                for (std::size_t c : s.cellOfTriangle)
                    values.push_back(v.value(c));
                g.components.push_back(ValueView::own(std::move(values)));
            } else {
                std::vector<double> values;
                for (std::size_t c : s.cellOfTriangle)
                    values.push_back(v.real(c));
                g.components.push_back(ValueView::own(std::move(values)));
            }
        }
        out.frames.push_back(std::move(g));
    }
    if (d.mask) {
        std::vector<std::uint8_t> valid;
        for (std::size_t c : s.cellOfTriangle)
            valid.push_back(d.valid(c) ? 1 : 0);
        out.mask = Mask{ValueView::own(std::move(valid)), true, d.mask->reason};
    }
    for (UncertaintyEntry& u : out.metadata.uncertainty)
        if (u.perSample) {
            std::vector<double> values;
            for (std::size_t c : s.cellOfTriangle)
                values.push_back(u.perSample->real(c));
            u.perSample = ValueView::own(std::move(values));
        }
    if (Status v = out.validate(); !v)
        return R::failure(v.message());
    return out;
}

Result<std::pair<Geometry, Deformation>> deformed(const Geometry& reference, const FieldDataset& u, std::size_t frame, double scale, double phase)
{
    using R = Result<std::pair<Geometry, Deformation>>;
    if (Status v = u.validate(); !v)
        return R::failure(v.message());
    if (u.layout.rank != 1 || u.association != Association::Point)
        return R::failure("a deformation needs a displacement vector at the points");
    const auto metre = parseUnit("m");
    if (!metre.ok() || !hasDimension(u.metadata.quantity.unit, metre.value().dimension))
        return R::failure("'" + u.metadata.quantity.unit + "' is not a length: the geometry is moved only by a displacement");
    if (frame >= u.frames.size())
        return R::failure("the displacement has no frame " + std::to_string(frame));
    if (reference.pointCount() != u.tupleCount() || reference.kind == GeometryKind::Axis)
        return R::failure("the displacement does not belong to this geometry (" + std::to_string(u.tupleCount()) + " values for " +
                          std::to_string(reference.pointCount()) + " points)");
    if (!(std::isfinite(scale)) || scale == 0.0)
        return R::failure("a deformation scale is finite and not zero");
    const double factor = parseUnit(u.metadata.quantity.unit).value().factor;  // to metres
    const std::complex<double> rotation = std::polar(1.0, phase);
    auto moved = std::make_shared<std::vector<Vec3>>(reference.pointCount());
    double largest = 0.0;
    for (std::size_t i = 0; i < reference.pointCount(); ++i) {
        const Vec3 d = factor * (u.complex ? Vec3((u.vector(frame, i) * rotation).real()) : Vec3(u.vector(frame, i).real()));
        largest = std::max(largest, d.norm());
        (*moved)[i] = reference.position(i) + (u.valid(i) ? Vec3(scale * d) : Vec3(Vec3::Zero()));
    }
    Geometry g = reference;
    switch (reference.kind) {
    case GeometryKind::Points: g.points = moved; break;
    case GeometryKind::Mesh: g.mesh.points = moved; break;
    case GeometryKind::Grid: g = Geometry::ofMesh(gridMesh(reference.grid, moved)); break;
    case GeometryKind::Axis: break;
    }
    Deformation info;
    info.scale = scale;
    info.largest = largest;
    info.exaggerated = scale != 1.0;
    const bool mode = u.metadata.quantity.id.find("mode") != std::string::npos || u.metadata.time.meaning.find("mode") != std::string::npos;
    info.statement = info.exaggerated ? "displacement drawn x " + number(scale) + " (exaggerated: not to scale); the largest true displacement is " +
                                            number(largest) + " m"
                                      : "displacement drawn at true scale; the largest is " + number(largest) + " m";
    if (u.complex)
        info.statement += "; the harmonic displacement at phase " + number(phase) + " rad";
    if (mode)
        info.statement += "; a mode shape: its amplitude is arbitrary (normalized), so no true displacement exists";
    return std::make_pair(std::move(g), info);
}

double automaticDeformationScale(const Geometry& reference, const FieldDataset& u, std::size_t frame, double fraction)
{
    if (u.validate().ok() == false || frame >= u.frames.size() || u.layout.rank != 1)
        return 1.0;
    double largest = 0.0;
    for (std::size_t i = 0; i < u.tupleCount(); ++i)
        if (u.valid(i))
            largest = std::max(largest, (u.complex ? Vec3(u.vector(frame, i).cwiseAbs()) : Vec3(u.vector(frame, i).real())).norm());
    const double extent = extentOf(reference);
    return largest > 0.0 && extent > 0.0 ? fraction * extent / largest : 1.0;
}

Result<FieldDataset> regionMap(std::shared_ptr<const Geometry> g, const std::string& sourceResult)
{
    using R = Result<FieldDataset>;
    if (!g || g->kind != GeometryKind::Mesh || g->mesh.cellRegion.empty() || g->regions.empty())
        return R::failure("a region map needs a mesh with a region per cell");
    FieldDataset d;
    d.id = sourceResult + "/regions";
    d.name = "regions";
    d.geometry = g;
    d.association = Association::Cell;
    for (const Region& r : g->regions)
        d.categories.push_back(r.label.empty() ? r.id : r.label);
    bool unassigned = false;
    std::vector<std::int32_t> v;
    for (std::int32_t r : g->mesh.cellRegion) {
        unassigned = unassigned || r < 0;
        v.push_back(r < 0 ? static_cast<std::int32_t>(g->regions.size()) : r);
    }
    if (unassigned)
        d.categories.push_back("no region");
    Metadata& m = d.metadata;
    m.sourceSolver = "visualization.region-map";
    m.sourceResult = sourceResult;
    if (sourceResult.empty())
        m.declareUnknown("source-result", "the geometry's source was not named");
    m.quantity = {"region", "region of the cell", "1"};
    m.time.kind = TimeKind::Static;
    m.interpolation = Interpolation::CellConstant;
    m.resolution = std::to_string(g->cellCount()) + " cells, " + std::to_string(g->regions.size()) + " regions";
    m.computedPrecision = "exact (indices)";
    m.provenance = Provenance::Derived;
    m.declareUnknown("uncertainty", "a region index is exact");
    m.derivation.push_back("the region of every cell of the geometry");
    d.frames.push_back({0.0, {ValueView::own(std::move(v))}});
    if (Status s = d.validate(); !s)
        return R::failure(s.message());
    return d;
}

}  // namespace resonant::visualization
