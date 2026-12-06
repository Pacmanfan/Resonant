#include "fabrication/ReliefSolid.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace resonant::fabrication {

namespace {

constexpr double kSame = 1e-12;  // m: heights this close are one vertex

bool increasing(const std::vector<double>& v)
{
    for (std::size_t k = 0; k < v.size(); ++k)
        if (!std::isfinite(v[k]) || (k > 0 && !(v[k] > v[k - 1])))
            return false;
    return v.size() >= 2;
}

// Adds a triangle facing `outward` (its winding is chosen so its normal agrees).
void addTriangle(NamedSolid& s, std::uint32_t a, std::uint32_t b, std::uint32_t c, const Vec3& outward)
{
    const Vec3 n = (s.positions[b] - s.positions[a]).cross(s.positions[c] - s.positions[a]);
    if (n.norm() <= 0.0)
        return;
    if (n.dot(outward) < 0.0)
        std::swap(b, c);
    s.triangles.push_back({a, b, c});
}

// Triangulates the strip between two vertical runs of vertices (each sorted by height) on two
// different vertical lines: every triangle has two vertices on one line and one on the other.
void zip(NamedSolid& s, const std::vector<std::uint32_t>& left, const std::vector<std::uint32_t>& right, const Vec3& outward)
{
    std::size_t i = 0, j = 0;
    while (i + 1 < left.size() || j + 1 < right.size()) {
        const bool advanceLeft = j + 1 >= right.size() ||
                                 (i + 1 < left.size() && s.positions[left[i + 1]].z() <= s.positions[right[j + 1]].z());
        if (advanceLeft) {
            addTriangle(s, left[i], right[j], left[i + 1], outward);
            ++i;
        } else {
            addTriangle(s, left[i], right[j], right[j + 1], outward);
            ++j;
        }
    }
}

}  // namespace

void ReliefGrid::fill(Cell kind, double level)
{
    const std::size_t n = std::size_t(std::max(0, nx())) * std::size_t(std::max(0, ny()));
    cells.assign(n, kind);
    levels.assign(n, level);
}

void ReliefGrid::set(int i, int j, Cell kind, double level)
{
    const std::size_t k = std::size_t(j) * std::size_t(nx()) + std::size_t(i);
    cells[k] = kind;
    levels[k] = level;
}

std::vector<double> evenLines(double from, double to, int cells)
{
    cells = std::max(1, cells);
    std::vector<double> v(std::size_t(cells) + 1);
    for (int k = 0; k <= cells; ++k)
        v[std::size_t(k)] = from + (to - from) * double(k) / double(cells);
    v.front() = from;
    v.back() = to;
    return v;
}

std::vector<double> mergeLines(std::vector<double> lines, double tolerance)
{
    std::sort(lines.begin(), lines.end());
    std::vector<double> out;
    for (double x : lines)
        if (out.empty() || x - out.back() > tolerance)
            out.push_back(x);
    return out;
}

Result<NamedSolid> buildRelief(const ReliefGrid& g, const std::string& name, const std::string& description)
{
    using R = Result<NamedSolid>;
    if (!increasing(g.xs) || !increasing(g.ys))
        return R::failure("relief '" + name + "': its grid lines must be finite and strictly increasing, at least two each way");
    const int nx = g.nx(), ny = g.ny();
    const std::size_t cellCount = std::size_t(nx) * std::size_t(ny);
    if (g.cells.size() != cellCount || g.levels.size() != cellCount)
        return R::failure("relief '" + name + "': it needs one cell kind and level per cell");
    if (!std::isfinite(g.base))
        return R::failure("relief '" + name + "': its base is not finite");

    const auto node = [&](int I, int J) { return std::size_t(J) * std::size_t(nx + 1) + std::size_t(I); };
    std::vector<double> surfaceAt(std::size_t(nx + 1) * std::size_t(ny + 1), std::numeric_limits<double>::quiet_NaN());
    bool filledAny = false;
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i) {
            const auto kind = g.cell(i, j);
            if (kind == ReliefGrid::Cell::Empty)
                continue;
            filledAny = true;
            if (kind == ReliefGrid::Cell::Flat) {
                const double level = g.levels[std::size_t(j) * std::size_t(nx) + std::size_t(i)];
                if (!std::isfinite(level) || level <= g.base + kSame)
                    return R::failure("relief '" + name + "': a flat cell's top is not above the base");
                continue;
            }
            if (!g.surface)
                return R::failure("relief '" + name + "': it has surface cells but no surface");
            for (int dj = 0; dj <= 1; ++dj)
                for (int di = 0; di <= 1; ++di) {
                    double& z = surfaceAt[node(i + di, j + dj)];
                    if (std::isnan(z)) {
                        z = g.surface(g.xs[std::size_t(i + di)], g.ys[std::size_t(j + dj)]);
                        if (!std::isfinite(z))
                            return R::failure("relief '" + name + "': its surface is not finite at a node");
                        if (z <= g.base + kSame)
                            return R::failure("relief '" + name + "': its surface reaches the base");
                    }
                }
        }
    if (!filledAny)
        return R::failure("relief '" + name + "': it has no filled cell");

    const auto kindAt = [&](int i, int j) {
        return i < 0 || j < 0 || i >= nx || j >= ny ? ReliefGrid::Cell::Empty : g.cell(i, j);
    };
    // The top of cell (i, j) at its corner node (I, J); the base for an empty or absent cell.
    const auto topAt = [&](int i, int j, int I, int J) {
        switch (kindAt(i, j)) {
        case ReliefGrid::Cell::Flat:
            return g.levels[std::size_t(j) * std::size_t(nx) + std::size_t(i)];
        case ReliefGrid::Cell::Surface:
            return surfaceAt[node(I, J)];
        default:
            return g.base;
        }
    };

    // Every height a vertex has at each node: the base and the tops of the cells around it.
    std::vector<std::vector<double>> heights(std::size_t(nx + 1) * std::size_t(ny + 1));
    for (int J = 0; J <= ny; ++J)
        for (int I = 0; I <= nx; ++I) {
            auto& h = heights[node(I, J)];
            for (int j = J - 1; j <= J; ++j)
                for (int i = I - 1; i <= I; ++i)
                    if (kindAt(i, j) != ReliefGrid::Cell::Empty) {
                        h.push_back(g.base);
                        h.push_back(topAt(i, j, I, J));
                    }
            std::sort(h.begin(), h.end());
            h.erase(std::unique(h.begin(), h.end(), [](double a, double b) { return std::abs(a - b) <= kSame; }), h.end());
        }

    // At a node where, at some height, two diagonal cells are solid and the other two are not,
    // four walls would meet on one vertical edge (not manifold): refused.
    for (int J = 0; J <= ny; ++J)
        for (int I = 0; I <= nx; ++I) {
            const auto& h = heights[node(I, J)];
            const int around[4][2] = {{I, J}, {I - 1, J}, {I - 1, J - 1}, {I, J - 1}};
            for (std::size_t k = 0; k + 1 < h.size(); ++k) {
                const double mid = 0.5 * (h[k] + h[k + 1]);
                int changes = 0;
                for (int c = 0; c < 4; ++c) {
                    const auto solidAt = [&](int q) {
                        const int i = around[q][0], j = around[q][1];
                        return kindAt(i, j) != ReliefGrid::Cell::Empty && topAt(i, j, I, J) > mid;
                    };
                    changes += solidAt(c) != solidAt((c + 1) % 4);
                }
                if (changes == 4)
                    return R::failure("relief '" + name + "': two diagonal cells meet only at the corner (" + std::to_string(g.xs[std::size_t(I)]) +
                                      ", " + std::to_string(g.ys[std::size_t(J)]) + "): the solid would not be manifold there");
            }
        }

    NamedSolid s;
    s.name = name;
    s.description = description;
    std::vector<std::size_t> first(heights.size() + 1, 0);
    for (int J = 0; J <= ny; ++J)
        for (int I = 0; I <= nx; ++I) {
            const std::size_t n = node(I, J);
            first[n] = s.positions.size();
            for (double z : heights[n])
                s.positions.emplace_back(g.xs[std::size_t(I)], g.ys[std::size_t(J)], z);
        }
    first[heights.size()] = s.positions.size();
    const auto vertex = [&](int I, int J, double z) {
        const std::size_t n = node(I, J);
        const auto& h = heights[n];
        std::size_t best = 0;
        for (std::size_t k = 1; k < h.size(); ++k)
            if (std::abs(h[k] - z) < std::abs(h[best] - z))
                best = k;
        return std::uint32_t(first[n] + best);
    };
    // The vertices at node (I, J) from `lo` to `hi`, sorted upwards.
    const auto run = [&](int I, int J, double lo, double hi) {
        std::vector<std::uint32_t> v;
        const std::size_t n = node(I, J);
        for (std::size_t k = 0; k < heights[n].size(); ++k)
            if (heights[n][k] >= lo - kSame && heights[n][k] <= hi + kSame)
                v.push_back(std::uint32_t(first[n] + k));
        return v;
    };

    const Vec3 up = Vec3::UnitZ();
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i) {
            if (kindAt(i, j) == ReliefGrid::Cell::Empty)
                continue;
            const std::uint32_t t00 = vertex(i, j, topAt(i, j, i, j)), t10 = vertex(i + 1, j, topAt(i, j, i + 1, j)),
                                t11 = vertex(i + 1, j + 1, topAt(i, j, i + 1, j + 1)), t01 = vertex(i, j + 1, topAt(i, j, i, j + 1));
            addTriangle(s, t00, t10, t11, up);
            addTriangle(s, t00, t11, t01, up);
            const std::uint32_t b00 = vertex(i, j, g.base), b10 = vertex(i + 1, j, g.base), b11 = vertex(i + 1, j + 1, g.base),
                                b01 = vertex(i, j + 1, g.base);
            addTriangle(s, b00, b11, b10, -up);
            addTriangle(s, b00, b01, b11, -up);
        }

    // A wall along the edge from node A to node B between cells P and Q (P's side faces `towardsQ`).
    const auto wall = [&](int Ia, int Ja, int Ib, int Jb, int ip, int jp, int iq, int jq, const Vec3& towardsQ) -> Status {
        if (kindAt(ip, jp) == ReliefGrid::Cell::Empty && kindAt(iq, jq) == ReliefGrid::Cell::Empty)
            return Status::success();
        const double pa = topAt(ip, jp, Ia, Ja), pb = topAt(ip, jp, Ib, Jb);
        const double qa = topAt(iq, jq, Ia, Ja), qb = topAt(iq, jq, Ib, Jb);
        const double da = pa - qa, db = pb - qb;
        if (std::abs(da) <= kSame && std::abs(db) <= kSame)
            return Status::success();
        if ((da > kSame && db < -kSame) || (da < -kSame && db > kSame))
            return Status::failure("relief '" + name + "': neighbouring tops cross along a shared edge at (" + std::to_string(g.xs[std::size_t(Ia)]) +
                                   ", " + std::to_string(g.ys[std::size_t(Ja)]) + ")");
        const Vec3 outward = da + db > 0 ? towardsQ : Vec3(-towardsQ);
        zip(s, run(Ia, Ja, std::min(pa, qa), std::max(pa, qa)), run(Ib, Jb, std::min(pb, qb), std::max(pb, qb)), outward);
        return Status::success();
    };
    // Edges along x (at y = ys[J]): the cell below (I, J-1) and the cell above (I, J).
    for (int J = 0; J <= ny; ++J)
        for (int I = 0; I < nx; ++I)
            if (Status st = wall(I, J, I + 1, J, I, J - 1, I, J, Vec3::UnitY()); !st)
                return R::failure(st.message());
    // Edges along y (at x = xs[I]): the cell to the left (I-1, J) and the cell to the right (I, J).
    for (int I = 0; I <= nx; ++I)
        for (int J = 0; J < ny; ++J)
            if (Status st = wall(I, J, I, J + 1, I - 1, J, I, J, Vec3::UnitX()); !st)
                return R::failure(st.message());

    // Drop vertices no triangle uses (a node's base under no filled cell's corner cannot occur,
    // but a top shared by no triangle can when tops coincide).
    std::vector<std::uint32_t> remap(s.positions.size(), std::numeric_limits<std::uint32_t>::max());
    std::vector<Vec3> used;
    used.reserve(s.positions.size());
    for (auto& t : s.triangles)
        for (auto& v : t) {
            if (remap[v] == std::numeric_limits<std::uint32_t>::max()) {
                remap[v] = std::uint32_t(used.size());
                used.push_back(s.positions[v]);
            }
            v = remap[v];
        }
    s.positions = std::move(used);
    return s;
}

Result<NamedSolid> buildSlab(const SlabFace& top, const SlabFace& bottom, const std::string& name, const std::string& description)
{
    using R = Result<NamedSolid>;
    if (!increasing(top.xs) || !increasing(top.ys) || !increasing(bottom.xs) || !increasing(bottom.ys))
        return R::failure("slab '" + name + "': each face needs at least two strictly increasing lines each way");
    const double tol = 1e-12;
    if (std::abs(top.xs.front() - bottom.xs.front()) > tol || std::abs(top.xs.back() - bottom.xs.back()) > tol ||
        std::abs(top.ys.front() - bottom.ys.front()) > tol || std::abs(top.ys.back() - bottom.ys.back()) > tol)
        return R::failure("slab '" + name + "': its faces cover different rectangles");
    if (!top.height || !bottom.height)
        return R::failure("slab '" + name + "': a face has no height");

    NamedSolid s;
    s.name = name;
    s.description = description;
    // Each face's vertices, row by row.
    const auto addFace = [&](const SlabFace& f, std::vector<std::uint32_t>& ids) -> Status {
        ids.clear();
        for (double y : f.ys)
            for (double x : f.xs) {
                const double z = f.height(x, y);
                if (!std::isfinite(z))
                    return Status::failure("slab '" + name + "': a face's height is not finite");
                ids.push_back(std::uint32_t(s.positions.size()));
                s.positions.emplace_back(x, y, z);
            }
        return Status::success();
    };
    std::vector<std::uint32_t> T, B;
    if (Status st = addFace(top, T); !st)
        return R::failure(st.message());
    if (Status st = addFace(bottom, B); !st)
        return R::failure(st.message());
    const std::size_t tnx = top.xs.size(), bnx = bottom.xs.size();
    // The top must be above the bottom at every vertex of either face.
    for (std::size_t k = 0; k < T.size(); ++k) {
        const Vec3& p = s.positions[T[k]];
        if (!(p.z() > bottom.height(p.x(), p.y())))
            return R::failure("slab '" + name + "': its bottom is not below its top everywhere");
    }
    for (std::size_t k = 0; k < B.size(); ++k) {
        const Vec3& p = s.positions[B[k]];
        if (!(p.z() < top.height(p.x(), p.y())))
            return R::failure("slab '" + name + "': its bottom is not below its top everywhere");
    }
    const auto grid = [&](const std::vector<std::uint32_t>& ids, std::size_t nx, std::size_t ny, const Vec3& outward) {
        for (std::size_t j = 0; j + 1 < ny; ++j)
            for (std::size_t i = 0; i + 1 < nx; ++i) {
                const std::uint32_t a = ids[j * nx + i], b = ids[j * nx + i + 1], c = ids[(j + 1) * nx + i + 1], d = ids[(j + 1) * nx + i];
                addTriangle(s, a, b, c, outward);
                addTriangle(s, a, c, d, outward);
            }
    };
    grid(T, tnx, top.ys.size(), Vec3::UnitZ());
    grid(B, bnx, bottom.ys.size(), -Vec3::UnitZ());

    // A side: the top's boundary run and the bottom's, both ordered along the side, zipped by
    // their position along it.
    const auto side = [&](std::vector<std::uint32_t> t, std::vector<std::uint32_t> b, int axis, const Vec3& outward) {
        std::size_t i = 0, j = 0;
        while (i + 1 < t.size() || j + 1 < b.size()) {
            const bool advanceTop =
                j + 1 >= b.size() || (i + 1 < t.size() && s.positions[t[i + 1]][axis] <= s.positions[b[j + 1]][axis]);
            if (advanceTop) {
                addTriangle(s, t[i], b[j], t[i + 1], outward);
                ++i;
            } else {
                addTriangle(s, t[i], b[j], b[j + 1], outward);
                ++j;
            }
        }
    };
    const std::size_t tny = top.ys.size(), bny = bottom.ys.size();
    std::vector<std::uint32_t> ts, bs;
    // y = min and y = max (along x)
    for (int sideY = 0; sideY < 2; ++sideY) {
        ts.clear();
        bs.clear();
        const std::size_t tj = sideY ? tny - 1 : 0, bj = sideY ? bny - 1 : 0;
        for (std::size_t i = 0; i < tnx; ++i)
            ts.push_back(T[tj * tnx + i]);
        for (std::size_t i = 0; i < bnx; ++i)
            bs.push_back(B[bj * bnx + i]);
        side(ts, bs, 0, sideY ? Vec3::UnitY() : Vec3(-Vec3::UnitY()));
    }
    // x = min and x = max (along y)
    for (int sideX = 0; sideX < 2; ++sideX) {
        ts.clear();
        bs.clear();
        const std::size_t ti = sideX ? tnx - 1 : 0, bi = sideX ? bnx - 1 : 0;
        for (std::size_t j = 0; j < tny; ++j)
            ts.push_back(T[j * tnx + ti]);
        for (std::size_t j = 0; j < bny; ++j)
            bs.push_back(B[j * bnx + bi]);
        side(ts, bs, 1, sideX ? Vec3::UnitX() : Vec3(-Vec3::UnitX()));
    }
    return s;
}

}  // namespace resonant::fabrication
