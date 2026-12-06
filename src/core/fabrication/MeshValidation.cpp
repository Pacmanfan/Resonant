#include "fabrication/MeshValidation.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numeric>
#include <unordered_map>

namespace resonant::fabrication {

namespace {

using Triangle = std::array<std::uint32_t, 3>;

// Welds positions that coincide within `tolerance` (a hash of quantized positions, looking at the
// neighbouring cells so points either side of a cell boundary still meet).
std::vector<std::uint32_t> weld(const std::vector<Vec3>& positions, double tolerance, std::vector<Vec3>& welded)
{
    struct KeyHash {
        std::size_t operator()(const std::array<std::int64_t, 3>& k) const
        {
            return std::size_t(k[0] * 73856093LL) ^ std::size_t(k[1] * 19349663LL) ^ std::size_t(k[2] * 83492791LL);
        }
    };
    std::unordered_map<std::array<std::int64_t, 3>, std::vector<std::uint32_t>, KeyHash> cells;
    cells.reserve(positions.size());
    std::vector<std::uint32_t> map(positions.size());
    const double q = std::max(tolerance, 1e-15);
    for (std::size_t k = 0; k < positions.size(); ++k) {
        const Vec3& p = positions[k];
        const std::array<std::int64_t, 3> key = {std::int64_t(std::floor(p.x() / q)), std::int64_t(std::floor(p.y() / q)),
                                                 std::int64_t(std::floor(p.z() / q))};
        std::int64_t found = -1;
        for (int dz = -1; dz <= 1 && found < 0; ++dz)
            for (int dy = -1; dy <= 1 && found < 0; ++dy)
                for (int dx = -1; dx <= 1 && found < 0; ++dx) {
                    const auto it = cells.find({key[0] + dx, key[1] + dy, key[2] + dz});
                    if (it == cells.end())
                        continue;
                    for (std::uint32_t w : it->second)
                        if ((welded[w] - p).norm() <= tolerance) {
                            found = w;
                            break;
                        }
                }
        if (found < 0) {
            found = std::int64_t(welded.size());
            welded.push_back(p);
            cells[key].push_back(std::uint32_t(found));
        }
        map[k] = std::uint32_t(found);
    }
    return map;
}

// Whether segment p-q crosses the triangle strictly inside both (not at its ends, not on the
// triangle's edges); a segment in the triangle's plane does not count.
bool segmentCrosses(const Vec3& p, const Vec3& q, const Vec3& a, const Vec3& b, const Vec3& c)
{
    constexpr double eps = 1e-9;
    const Vec3 d = q - p, e1 = b - a, e2 = c - a;
    const Vec3 pvec = d.cross(e2);
    const double det = e1.dot(pvec);
    const double scale = d.norm() * e1.norm() * e2.norm();
    if (std::abs(det) <= 1e-12 * scale)
        return false;
    const double inv = 1.0 / det;
    const Vec3 tvec = p - a;
    const double u = tvec.dot(pvec) * inv;
    if (u <= eps || u >= 1.0 - eps)
        return false;
    const Vec3 qvec = tvec.cross(e1);
    const double v = d.dot(qvec) * inv;
    if (v <= eps || u + v >= 1.0 - eps)
        return false;
    const double t = e2.dot(qvec) * inv;
    return t > eps && t < 1.0 - eps;
}

// Whether two triangles cross. `sharedA` / `sharedB`: the corner (0..2) of each that is their
// one shared vertex, or -1. Triangles that share a vertex can meet beyond it only where an edge
// opposite the shared vertex crosses the other triangle, so only those edges are tested (an
// edge from the shared vertex meets the other triangle's plane at that vertex, at a grazing
// angle that rounding would turn into a false crossing).
bool trianglesCross(const std::array<Vec3, 3>& A, const std::array<Vec3, 3>& B, int sharedA, int sharedB)
{
    for (int k = 0; k < 3; ++k) {
        const int k1 = (k + 1) % 3;
        if ((sharedA < 0 || (k != sharedA && k1 != sharedA)) && segmentCrosses(A[k], A[k1], B[0], B[1], B[2]))
            return true;
        if ((sharedB < 0 || (k != sharedB && k1 != sharedB)) && segmentCrosses(B[k], B[k1], A[0], A[1], A[2]))
            return true;
    }
    return false;
}

struct Box {
    Vec3 lo, hi;
};

std::size_t countSelfIntersections(const std::vector<Vec3>& P, const std::vector<Triangle>& T, std::size_t limit)
{
    if (T.size() < 2)
        return 0;
    std::vector<Box> boxes(T.size());
    Vec3 lo = Vec3::Constant(std::numeric_limits<double>::infinity()), hi = -lo;
    double extent = 0;
    for (std::size_t k = 0; k < T.size(); ++k) {
        Box b{P[T[k][0]], P[T[k][0]]};
        for (int v = 1; v < 3; ++v) {
            b.lo = b.lo.cwiseMin(P[T[k][v]]);
            b.hi = b.hi.cwiseMax(P[T[k][v]]);
        }
        boxes[k] = b;
        lo = lo.cwiseMin(b.lo);
        hi = hi.cwiseMax(b.hi);
        extent += (b.hi - b.lo).maxCoeff();
    }
    const Vec3 size = (hi - lo).cwiseMax(Vec3::Constant(1e-12));
    double h = std::max(2.0 * extent / double(T.size()), 1e-9);
    std::array<std::int64_t, 3> dims{};
    const auto setDims = [&] {
        for (int a = 0; a < 3; ++a)
            dims[std::size_t(a)] = std::max<std::int64_t>(1, std::int64_t(std::ceil(size[a] / h)));
    };
    setDims();
    while (double(dims[0]) * double(dims[1]) * double(dims[2]) > 4.0e6) {
        h *= 1.5;
        setDims();
    }
    const auto cellOf = [&](double x, int a) {
        return std::clamp<std::int64_t>(std::int64_t(std::floor((x - lo[a]) / h)), 0, dims[std::size_t(a)] - 1);
    };
    const auto index = [&](std::int64_t i, std::int64_t j, std::int64_t k) { return std::size_t((k * dims[1] + j) * dims[0] + i); };
    const std::size_t binCount = std::size_t(dims[0] * dims[1] * dims[2]);
    std::vector<std::uint32_t> start(binCount + 1, 0);
    const auto forBins = [&](const Box& b, auto&& fn) {
        for (std::int64_t k = cellOf(b.lo.z(), 2); k <= cellOf(b.hi.z(), 2); ++k)
            for (std::int64_t j = cellOf(b.lo.y(), 1); j <= cellOf(b.hi.y(), 1); ++j)
                for (std::int64_t i = cellOf(b.lo.x(), 0); i <= cellOf(b.hi.x(), 0); ++i)
                    fn(index(i, j, k));
    };
    for (const Box& b : boxes)
        forBins(b, [&](std::size_t bin) { ++start[bin + 1]; });
    std::partial_sum(start.begin(), start.end(), start.begin());
    std::vector<std::uint32_t> entries(start.back());
    std::vector<std::uint32_t> fillAt(start.begin(), start.end() - 1);
    for (std::size_t t = 0; t < boxes.size(); ++t)
        forBins(boxes[t], [&](std::size_t bin) { entries[fillAt[bin]++] = std::uint32_t(t); });

    std::size_t found = 0;
    for (std::size_t bin = 0; bin < binCount && found < limit; ++bin) {
        const std::uint32_t b0 = start[bin], b1 = start[bin + 1];
        for (std::uint32_t x = b0; x < b1 && found < limit; ++x)
            for (std::uint32_t y = x + 1; y < b1 && found < limit; ++y) {
                const std::uint32_t s = entries[x], t = entries[y];
                const Box &bs = boxes[s], &bt = boxes[t];
                if ((bs.lo.array() > bt.hi.array()).any() || (bt.lo.array() > bs.hi.array()).any())
                    continue;
                // Test each pair once: in the bin holding the low corner of their boxes' overlap.
                const Vec3 overlap = bs.lo.cwiseMax(bt.lo);
                if (index(cellOf(overlap.x(), 0), cellOf(overlap.y(), 1), cellOf(overlap.z(), 2)) != bin)
                    continue;
                int shared = 0, sharedA = -1, sharedB = -1;
                for (int a = 0; a < 3; ++a)
                    for (int c = 0; c < 3; ++c)
                        if (T[s][std::size_t(a)] == T[t][std::size_t(c)]) {
                            ++shared;
                            sharedA = a;
                            sharedB = c;
                        }
                if (shared >= 2)
                    continue;
                const std::array<Vec3, 3> A{P[T[s][0]], P[T[s][1]], P[T[s][2]]}, B{P[T[t][0]], P[T[t][1]], P[T[t][2]]};
                if (trianglesCross(A, B, sharedA, sharedB))
                    ++found;
            }
    }
    return found;
}

}  // namespace

bool MeshReport::valid() const
{
    return closed() && manifold() && degenerate == 0 && volume > 0.0 && (!selfIntersectionsChecked || selfIntersections == 0);
}

std::vector<std::string> MeshReport::problems() const
{
    std::vector<std::string> p;
    if (triangles == 0)
        p.push_back("The mesh has no triangle.");
    if (boundaryEdges > 0)
        p.push_back("The mesh is open: " + std::to_string(boundaryEdges) + " edge(s) belong to one triangle only.");
    if (nonManifoldEdges > 0)
        p.push_back("The mesh is not manifold: " + std::to_string(nonManifoldEdges) + " edge(s) belong to more than two triangles.");
    if (misorientedEdges > 0)
        p.push_back("The triangles are not consistently oriented: " + std::to_string(misorientedEdges) + " shared edge(s) run the same way twice.");
    if (degenerate > 0)
        p.push_back(std::to_string(degenerate) + " triangle(s) have no area.");
    if (closed() && manifold() && volume <= 0.0)
        p.push_back("The triangles face inwards (the enclosed volume is negative).");
    if (selfIntersectionsChecked && selfIntersections > 0)
        p.push_back("The mesh intersects itself: " + std::to_string(selfIntersections) + " pair(s) of triangles cross.");
    return p;
}

nlohmann::json MeshReport::toJson() const
{
    return {{"triangles", triangles},
            {"vertices", vertices},
            {"degenerate", degenerate},
            {"boundaryEdges", boundaryEdges},
            {"nonManifoldEdges", nonManifoldEdges},
            {"misorientedEdges", misorientedEdges},
            {"shells", shells},
            {"closed", closed()},
            {"manifold", manifold()},
            {"selfIntersectionsChecked", selfIntersectionsChecked},
            {"selfIntersections", selfIntersections},
            {"area", area},
            {"volume", volume},
            {"min", {min.x(), min.y(), min.z()}},
            {"max", {max.x(), max.y(), max.z()}},
            {"shortestEdge", shortestEdge},
            {"longestEdge", longestEdge},
            {"valid", valid()},
            {"problems", problems()}};
}

MeshReport validateSolid(const geometry::NamedSolid& solid, const ValidationOptions& options)
{
    MeshReport r;
    std::vector<Vec3> P;
    const std::vector<std::uint32_t> map = weld(solid.positions, options.weldTolerance, P);
    r.vertices = P.size();
    std::vector<Triangle> T;
    T.reserve(solid.triangles.size());
    for (const auto& t : solid.triangles) {
        if (t[0] >= map.size() || t[1] >= map.size() || t[2] >= map.size()) {
            ++r.degenerate;
            continue;
        }
        T.push_back({map[t[0]], map[t[1]], map[t[2]]});
    }
    r.triangles = solid.triangles.size();
    if (!P.empty()) {
        r.min = r.max = P.front();
        for (const Vec3& p : P) {
            r.min = r.min.cwiseMin(p);
            r.max = r.max.cwiseMax(p);
        }
    }

    // Edges: how many triangles use each, and in which directions.
    std::unordered_map<std::uint64_t, std::pair<std::uint32_t, std::int32_t>> edges;
    edges.reserve(T.size() * 2);
    std::vector<std::uint32_t> parent(P.size());
    std::iota(parent.begin(), parent.end(), 0u);
    const auto findRoot = [&](std::uint32_t x) {
        while (parent[x] != x)
            x = parent[x] = parent[parent[x]];
        return x;
    };
    r.shortestEdge = std::numeric_limits<double>::infinity();
    std::vector<Triangle> usable;
    usable.reserve(T.size());
    for (const Triangle& t : T) {
        const Vec3 &a = P[t[0]], &b = P[t[1]], &c = P[t[2]];
        const Vec3 n = (b - a).cross(c - a);
        const double longest = std::max({(b - a).norm(), (c - b).norm(), (a - c).norm()});
        if (t[0] == t[1] || t[1] == t[2] || t[0] == t[2] || n.norm() <= 1e-12 * longest * longest) {
            ++r.degenerate;
            continue;
        }
        usable.push_back(t);
        r.area += 0.5 * n.norm();
        r.volume += a.dot(b.cross(c)) / 6.0;
        for (int k = 0; k < 3; ++k) {
            const std::uint32_t u = t[std::size_t(k)], v = t[std::size_t((k + 1) % 3)];
            const double len = (P[v] - P[u]).norm();
            r.shortestEdge = std::min(r.shortestEdge, len);
            r.longestEdge = std::max(r.longestEdge, len);
            const std::uint64_t key = (std::uint64_t(std::min(u, v)) << 32) | std::uint64_t(std::max(u, v));
            auto& e = edges[key];
            ++e.first;
            e.second += u < v ? 1 : -1;
            const std::uint32_t ru = findRoot(u), rv = findRoot(v);
            if (ru != rv)
                parent[ru] = rv;
        }
    }
    if (!std::isfinite(r.shortestEdge))
        r.shortestEdge = 0.0;
    for (const auto& [key, e] : edges) {
        if (e.first == 1)
            ++r.boundaryEdges;
        else if (e.first > 2)
            ++r.nonManifoldEdges;
        else if (e.second != 0)
            ++r.misorientedEdges;
    }
    std::vector<char> isRoot(P.size(), 0), used(P.size(), 0);
    for (const Triangle& t : usable)
        for (std::uint32_t v : t)
            used[v] = 1;
    for (std::uint32_t v = 0; v < P.size(); ++v)
        if (used[v] && !isRoot[findRoot(v)]) {
            isRoot[findRoot(v)] = 1;
            ++r.shells;
        }
    if (options.selfIntersections) {
        r.selfIntersectionsChecked = true;
        r.selfIntersections = countSelfIntersections(P, usable, std::max<std::size_t>(1, options.selfIntersectionLimit));
    }
    return r;
}

}  // namespace resonant::fabrication
