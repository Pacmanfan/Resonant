#include "visualization/DataGeometry.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace resonant::visualization {

bool regionKindIsKnown(std::string_view kind)
{
    for (std::string_view k : {"", "layer", "coating", "grain", "inclusion", "pore", "phase", "interface", "domain"})
        if (kind == k)
            return true;
    return false;
}

namespace {

template <typename E, std::size_t N>
std::string_view nameOf(const std::array<std::pair<E, std::string_view>, N>& table, E value)
{
    for (const auto& [e, name] : table)
        if (e == value)
            return name;
    return table.front().second;
}

template <typename E, std::size_t N>
std::optional<E> valueOf(const std::array<std::pair<E, std::string_view>, N>& table, std::string_view text)
{
    for (const auto& [e, name] : table)
        if (name == text)
            return e;
    return std::nullopt;
}

constexpr std::array<std::pair<GeometryKind, std::string_view>, 4> kKinds{
    {{GeometryKind::Points, "points"}, {GeometryKind::Grid, "grid"}, {GeometryKind::Mesh, "mesh"}, {GeometryKind::Axis, "axis"}}};
constexpr std::array<std::pair<CellType, std::string_view>, 7> kCells{{{CellType::Vertex, "vertex"},
                                                                       {CellType::Line, "line"},
                                                                       {CellType::Triangle, "triangle"},
                                                                       {CellType::Quad, "quad"},
                                                                       {CellType::Tetra, "tetra"},
                                                                       {CellType::Hexa, "hexa"},
                                                                       {CellType::Hexa20, "hexa20"}}};
constexpr std::array<std::pair<FeatureKind, std::string_view>, 5> kFeatures{{{FeatureKind::LayerBoundary, "layer-boundary"},
                                                                            {FeatureKind::Interface, "interface"},
                                                                            {FeatureKind::Outline, "outline"},
                                                                            {FeatureKind::Boundary, "boundary"},
                                                                            {FeatureKind::Direction, "direction"}}};

// The edges of a cell as pairs of local node indices (corner edges for the 20-node hexahedron).
std::vector<std::pair<int, int>> edgesOf(CellType type)
{
    switch (type) {
    case CellType::Vertex: return {};
    case CellType::Line: return {{0, 1}};
    case CellType::Triangle: return {{0, 1}, {1, 2}, {2, 0}};
    case CellType::Quad: return {{0, 1}, {1, 2}, {2, 3}, {3, 0}};
    case CellType::Tetra: return {{0, 1}, {1, 2}, {2, 0}, {0, 3}, {1, 3}, {2, 3}};
    case CellType::Hexa:
    case CellType::Hexa20: return {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6}, {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    }
    return {};
}

}  // namespace

std::string_view toString(GeometryKind value) { return nameOf(kKinds, value); }
std::string_view toString(CellType value) { return nameOf(kCells, value); }
std::string_view toString(FeatureKind value) { return nameOf(kFeatures, value); }
std::optional<GeometryKind> geometryKindFromString(std::string_view text) { return valueOf(kKinds, text); }
std::optional<CellType> cellTypeFromString(std::string_view text) { return valueOf(kCells, text); }
std::optional<FeatureKind> featureKindFromString(std::string_view text) { return valueOf(kFeatures, text); }

int nodeCount(CellType type)
{
    switch (type) {
    case CellType::Vertex: return 1;
    case CellType::Line: return 2;
    case CellType::Triangle: return 3;
    case CellType::Quad: return 4;
    case CellType::Tetra: return 4;
    case CellType::Hexa: return 8;
    case CellType::Hexa20: return 20;
    }
    return 0;
}

int dimensionOf(CellType type)
{
    switch (type) {
    case CellType::Vertex: return 0;
    case CellType::Line: return 1;
    case CellType::Triangle:
    case CellType::Quad: return 2;
    case CellType::Tetra:
    case CellType::Hexa:
    case CellType::Hexa20: return 3;
    }
    return 0;
}

// --- structured grid ---------------------------------------------------------------------------

std::size_t StructuredGrid::cellCount() const
{
    if (dimension() == 0)
        return 0;
    std::size_t cells = 1;
    for (int n : {nu, nv, nw})
        if (n > 1)
            cells *= static_cast<std::size_t>(n - 1);
    return cells;
}

Vec3 StructuredGrid::point(int iu, int iv, int iw) const
{
    Vec3 p = origin;
    if (nu > 1)
        p += axisU * (static_cast<double>(iu) / (nu - 1));
    if (nv > 1)
        p += axisV * (static_cast<double>(iv) / (nv - 1));
    if (nw > 1)
        p += axisW * (static_cast<double>(iw) / (nw - 1));
    return p;
}

double StructuredGrid::maxSpacing() const
{
    double s = 0.0;
    if (nu > 1)
        s = std::max(s, axisU.norm() / (nu - 1));
    if (nv > 1)
        s = std::max(s, axisV.norm() / (nv - 1));
    if (nw > 1)
        s = std::max(s, axisW.norm() / (nw - 1));
    return s;
}

Status StructuredGrid::validate() const
{
    if (nu < 1 || nv < 1 || nw < 1)
        return Status::failure("a grid needs at least one sample along every axis");
    if (!origin.allFinite() || !axisU.allFinite() || !axisV.allFinite() || !axisW.allFinite())
        return Status::failure("the grid's origin and axes must be finite");
    // The sampled axes must span as many dimensions as there are of them.
    Eigen::Matrix3d m = Eigen::Matrix3d::Zero();
    int columns = 0;
    for (const auto& [axis, n] : {std::pair<const Vec3&, int>{axisU, nu}, {axisV, nv}, {axisW, nw}})
        if (n > 1) {
            if (!(axis.norm() > 0.0))
                return Status::failure("a sampled grid axis has zero length");
            m.col(columns++) = axis.normalized();
        }
    if (columns > 0) {
        const Eigen::MatrixXd sampled = m.leftCols(columns);
        Eigen::JacobiSVD<Eigen::MatrixXd> svd(sampled);
        const auto sv = svd.singularValues();
        if (sv(columns - 1) < 1e-9 * sv(0))
            return Status::failure("the sampled grid axes are linearly dependent");
    }
    return Status::success();
}

// --- cell mesh ---------------------------------------------------------------------------------

void CellMesh::addCell(CellType type, const std::vector<std::uint32_t>& nodes)
{
    if (offsets.empty())
        offsets.push_back(0);
    types.push_back(type);
    connectivity.insert(connectivity.end(), nodes.begin(), nodes.end());
    offsets.push_back(static_cast<std::uint32_t>(connectivity.size()));
}

Status CellMesh::validate(std::size_t regionCount) const
{
    if (!points)
        return Status::failure("a mesh needs its points");
    if (offsets.size() != types.size() + 1 || (offsets.empty() ? false : offsets.front() != 0) || offsets.back() != connectivity.size())
        return Status::failure("the mesh's cell offsets do not match its connectivity");
    const std::size_t n = points->size();
    for (std::size_t c = 0; c < types.size(); ++c) {
        if (offsets[c + 1] < offsets[c] || nodesOf(c) != nodeCount(types[c]))
            return Status::failure("cell " + std::to_string(c) + " (" + std::string(toString(types[c])) + ") has " +
                                   std::to_string(static_cast<long>(offsets[c + 1]) - static_cast<long>(offsets[c])) + " nodes, not " +
                                   std::to_string(nodeCount(types[c])));
        for (int k = 0; k < nodesOf(c); ++k)
            if (node(c, k) >= n)
                return Status::failure("cell " + std::to_string(c) + " refers to point " + std::to_string(node(c, k)) + " of " + std::to_string(n));
    }
    if (!cellRegion.empty()) {
        if (cellRegion.size() != types.size())
            return Status::failure("the mesh has a region index for some cells only");
        for (std::int32_t r : cellRegion)
            if (r < -1 || r >= static_cast<std::int32_t>(regionCount))
                return Status::failure("a cell's region index " + std::to_string(r) + " names no region");
    }
    for (const Vec3& p : *points)
        if (!p.allFinite())
            return Status::failure("the mesh has a point that is not finite");
    return Status::success();
}

// --- sampled axis ------------------------------------------------------------------------------

Status SampledAxis::validate() const
{
    if (quantity.id.empty() || !unitIsValid(quantity.unit))
        return Status::failure("an axis needs its quantity and a valid unit");
    if (values) {
        if (values->size() != count)
            return Status::failure("the axis lists " + std::to_string(values->size()) + " values for " + std::to_string(count) + " samples");
        if (values->complex())
            return Status::failure("axis values are real");
        for (std::size_t i = 1; i < count; ++i)
            if (!(values->real(i) > values->real(i - 1)))
                return Status::failure("the axis values must increase strictly");
    } else if (count > 1 && !(step > 0.0)) {
        return Status::failure("a uniform axis needs a positive step");
    }
    return Status::success();
}

// --- geometry ----------------------------------------------------------------------------------

Geometry Geometry::ofPoints(std::shared_ptr<const std::vector<Vec3>> p)
{
    Geometry g;
    g.kind = GeometryKind::Points;
    g.points = std::move(p);
    return g;
}

Geometry Geometry::ofGrid(const StructuredGrid& grid)
{
    Geometry g;
    g.kind = GeometryKind::Grid;
    g.grid = grid;
    return g;
}

Geometry Geometry::ofMesh(CellMesh mesh)
{
    Geometry g;
    g.kind = GeometryKind::Mesh;
    g.mesh = std::move(mesh);
    return g;
}

Geometry Geometry::ofAxis(SampledAxis axis)
{
    Geometry g;
    g.kind = GeometryKind::Axis;
    g.axis = std::move(axis);
    return g;
}

std::size_t Geometry::pointCount() const
{
    switch (kind) {
    case GeometryKind::Points: return points ? points->size() : 0;
    case GeometryKind::Grid: return grid.pointCount();
    case GeometryKind::Mesh: return mesh.pointCount();
    case GeometryKind::Axis: return axis.count;
    }
    return 0;
}

std::size_t Geometry::cellCount() const
{
    switch (kind) {
    case GeometryKind::Points: return 0;
    case GeometryKind::Grid: return grid.cellCount();
    case GeometryKind::Mesh: return mesh.cellCount();
    case GeometryKind::Axis: return axis.count > 1 ? axis.count - 1 : 0;
    }
    return 0;
}

int Geometry::domainDimension() const
{
    switch (kind) {
    case GeometryKind::Points:
    case GeometryKind::Axis: return 0;
    case GeometryKind::Grid: return grid.dimension();
    case GeometryKind::Mesh: {
        int d = 0;
        for (CellType t : mesh.types)
            d = std::max(d, dimensionOf(t));
        return d;
    }
    }
    return 0;
}

Vec3 Geometry::position(std::size_t i) const
{
    switch (kind) {
    case GeometryKind::Points: return (*points)[i];
    case GeometryKind::Grid: {
        const auto nu = static_cast<std::size_t>(grid.nu), nv = static_cast<std::size_t>(grid.nv);
        return grid.point(static_cast<int>(i % nu), static_cast<int>((i / nu) % nv), static_cast<int>(i / (nu * nv)));
    }
    case GeometryKind::Mesh: return (*mesh.points)[i];
    case GeometryKind::Axis: return Vec3::Zero();
    }
    return Vec3::Zero();
}

double Geometry::characteristicSpacing() const
{
    switch (kind) {
    case GeometryKind::Grid: return grid.maxSpacing();
    case GeometryKind::Mesh: {
        double s = 0.0;
        for (std::size_t c = 0; c < mesh.cellCount(); ++c)
            for (const auto& [a, b] : edgesOf(mesh.types[c]))
                s = std::max(s, ((*mesh.points)[mesh.node(c, a)] - (*mesh.points)[mesh.node(c, b)]).norm());
        return s;
    }
    case GeometryKind::Axis: {
        double s = 0.0;
        for (std::size_t i = 1; i < axis.count; ++i)
            s = std::max(s, axis.at(i) - axis.at(i - 1));
        return s;
    }
    case GeometryKind::Points: return 0.0;
    }
    return 0.0;
}

Status Geometry::validate() const
{
    for (const Region& r : regions)
        if (!regionKindIsKnown(r.kind))
            return Status::failure("region '" + r.id + "': unknown kind '" + r.kind + "' (layer, coating, grain, inclusion, pore, phase, interface, domain)");
    switch (kind) {
    case GeometryKind::Points:
        if (!points)
            return Status::failure("a point set needs its points");
        for (const Vec3& p : *points)
            if (!p.allFinite())
                return Status::failure("the point set has a point that is not finite");
        break;
    case GeometryKind::Grid:
        if (Status s = grid.validate(); !s)
            return s;
        break;
    case GeometryKind::Mesh:
        if (Status s = mesh.validate(regions.size()); !s)
            return s;
        break;
    case GeometryKind::Axis:
        if (Status s = axis.validate(); !s)
            return s;
        break;
    }
    for (const Region& r : regions)
        if (r.id.empty())
            return Status::failure("every region needs an id");
    for (const Feature& f : features)
        for (const auto& [a, b] : f.segments)
            if (!a.allFinite() || !b.allFinite())
                return Status::failure("the feature '" + f.id + "' has a point that is not finite");
    return Status::success();
}

}  // namespace resonant::visualization
