#include "visualization/Contours.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace resonant::visualization {

namespace {

struct Corner {
    Vec3 p;
    double v = 0.0;
};

// The planar pieces a dataset is contoured on: quadrilaterals (bilinear) and triangles (linear).
struct Pieces {
    std::vector<std::array<Corner, 4>> quads;
    std::vector<std::array<Corner, 3>> triangles;
    std::size_t skipped = 0;
};

Result<Pieces> piecesOf(const FieldDataset& d, std::size_t frame)
{
    using R = Result<Pieces>;
    if (Status s = d.validate(); !s)
        return R::failure(s.message());
    if (frame >= d.frames.size())
        return R::failure("the dataset has no frame " + std::to_string(frame));
    if (d.layout.rank != 0 || d.complex)
        return R::failure("contours are drawn of a real scalar: derive one first (a magnitude, a component, a level)");
    if (d.association == Association::Cell || d.metadata.interpolation == Interpolation::CellConstant)
        return R::failure("the level sets of cell-constant values lie on the cell faces: show them with discrete colours instead");
    if (d.metadata.interpolation != Interpolation::Linear && d.metadata.interpolation != Interpolation::ElementShape)
        return R::failure("contours follow values read linearly between samples; this dataset's interpolation is '" +
                          std::string(toString(d.metadata.interpolation)) + "'");
    Pieces out;
    const Geometry& g = *d.geometry;
    const auto corner = [&](std::size_t tuple) { return Corner{g.position(tuple), d.real(frame, tuple)}; };
    if (g.kind == GeometryKind::Grid) {
        const StructuredGrid& grid = g.grid;
        if (grid.dimension() != 2)
            return R::failure(grid.dimension() == 3 ? "the contour of a volume is an isosurface (Part III.4); take a slice for contour lines"
                                                    : "contours need a two-dimensional grid");
        std::array<int, 3> n{grid.nu, grid.nv, grid.nw};
        std::array<int, 2> axes{};
        int k = 0;
        for (int a = 0; a < 3; ++a)
            if (n[static_cast<std::size_t>(a)] > 1)
                axes[static_cast<std::size_t>(k++)] = a;
        const int na = n[static_cast<std::size_t>(axes[0])], nb = n[static_cast<std::size_t>(axes[1])];
        const auto index = [&](int i, int j) {
            std::array<int, 3> c{0, 0, 0};
            c[static_cast<std::size_t>(axes[0])] = i;
            c[static_cast<std::size_t>(axes[1])] = j;
            return grid.index(c[0], c[1], c[2]);
        };
        for (int j = 0; j + 1 < nb; ++j)
            for (int i = 0; i + 1 < na; ++i) {
                const std::array<std::size_t, 4> t{index(i, j), index(i + 1, j), index(i + 1, j + 1), index(i, j + 1)};
                if (!d.valid(t[0]) || !d.valid(t[1]) || !d.valid(t[2]) || !d.valid(t[3])) {
                    ++out.skipped;
                    continue;
                }
                out.quads.push_back({corner(t[0]), corner(t[1]), corner(t[2]), corner(t[3])});
            }
        return out;
    }
    if (g.kind != GeometryKind::Mesh)
        return R::failure("contours are drawn on planar grids and surface meshes");
    const CellMesh& m = g.mesh;
    for (std::size_t c = 0; c < m.cellCount(); ++c) {
        const CellType type = m.types[c];
        if (type != CellType::Triangle && type != CellType::Quad)
            return R::failure("contours on a mesh are drawn on its triangles and quadrilaterals; it has " + std::string(toString(type)) +
                              " cells (a volume's level sets are isosurfaces)");
        bool valid = true;
        for (int k = 0; k < m.nodesOf(c); ++k)
            valid = valid && d.valid(m.node(c, k));
        if (!valid) {
            ++out.skipped;
            continue;
        }
        if (type == CellType::Triangle)
            out.triangles.push_back({corner(m.node(c, 0)), corner(m.node(c, 1)), corner(m.node(c, 2))});
        else
            out.quads.push_back({corner(m.node(c, 0)), corner(m.node(c, 1)), corner(m.node(c, 2)), corner(m.node(c, 3))});
    }
    return out;
}

Vec3 crossing(const Corner& a, const Corner& b, double level)
{
    const double t = (level - a.v) / (b.v - a.v);
    return a.p + t * (b.p - a.p);
}

void push(std::vector<std::array<Vec3, 2>>& out, const Vec3& a, const Vec3& b)
{
    if ((a - b).squaredNorm() > 0.0)
        out.push_back({a, b});
}

void quadSegments(const std::array<Corner, 4>& q, double level, std::vector<std::array<Vec3, 2>>& out)
{
    std::array<bool, 4> above{};
    int count = 0;
    for (int k = 0; k < 4; ++k) {
        above[static_cast<std::size_t>(k)] = q[static_cast<std::size_t>(k)].v >= level;
        count += above[static_cast<std::size_t>(k)];
    }
    if (count == 0 || count == 4)
        return;
    const auto edge = [&](int e) { return crossing(q[static_cast<std::size_t>(e)], q[static_cast<std::size_t>((e + 1) % 4)], level); };
    const auto crosses = [&](int e) { return above[static_cast<std::size_t>(e)] != above[static_cast<std::size_t>((e + 1) % 4)]; };
    const bool saddle = count == 2 && above[0] == above[2];
    if (saddle) {
        const bool centre = 0.25 * (q[0].v + q[1].v + q[2].v + q[3].v) >= level;
        // Corners on the other side of the level from the centre are cut off on their own.
        for (int k = 0; k < 4; ++k)
            if (above[static_cast<std::size_t>(k)] != centre)
                push(out, edge((k + 3) % 4), edge(k));
        return;
    }
    std::vector<Vec3> points;
    for (int e = 0; e < 4; ++e)
        if (crosses(e))
            points.push_back(edge(e));
    if (points.size() == 2)
        push(out, points[0], points[1]);
}

void triangleSegments(const std::array<Corner, 3>& t, double level, std::vector<std::array<Vec3, 2>>& out)
{
    std::vector<Vec3> points;
    for (int e = 0; e < 3; ++e) {
        const Corner& a = t[static_cast<std::size_t>(e)];
        const Corner& b = t[static_cast<std::size_t>((e + 1) % 3)];
        if ((a.v >= level) != (b.v >= level))
            points.push_back(crossing(a, b, level));
    }
    if (points.size() == 2)
        push(out, points[0], points[1]);
}

std::vector<double> sortedLevels(const std::vector<double>& levels)
{
    std::vector<double> l;
    for (double v : levels)
        if (std::isfinite(v))
            l.push_back(v);
    std::sort(l.begin(), l.end());
    l.erase(std::unique(l.begin(), l.end()), l.end());
    return l;
}

double extentOf(const Pieces& p)
{
    Vec3 lo = Vec3::Constant(std::numeric_limits<double>::infinity()), hi = -lo;
    const auto add = [&](const Corner& c) {
        lo = lo.cwiseMin(c.p);
        hi = hi.cwiseMax(c.p);
    };
    for (const auto& q : p.quads)
        for (const Corner& c : q)
            add(c);
    for (const auto& t : p.triangles)
        for (const Corner& c : t)
            add(c);
    return lo.allFinite() ? (hi - lo).norm() : 0.0;
}

// The part of a polygon with lower <= v <= upper, by two half-space clips.
std::vector<Corner> clip(std::vector<Corner> poly, double bound, bool keepAbove)
{
    std::vector<Corner> out;
    for (std::size_t i = 0; i < poly.size(); ++i) {
        const Corner& a = poly[i];
        const Corner& b = poly[(i + 1) % poly.size()];
        const bool ina = keepAbove ? a.v >= bound : a.v <= bound;
        const bool inb = keepAbove ? b.v >= bound : b.v <= bound;
        if (ina)
            out.push_back(a);
        if (ina != inb)
            out.push_back({crossing(a, b, bound), bound});
    }
    return out;
}

}  // namespace

std::vector<double> automaticLevels(double minimum, double maximum, int count, Scaling scaling)
{
    std::vector<double> levels;
    if (!(maximum > minimum) || count < 1)
        return levels;
    for (double v : niceTicks(minimum, maximum, count + 1, scaling))
        if (v > minimum && v < maximum)
            levels.push_back(v);
    if (levels.empty())
        levels.push_back(0.5 * (minimum + maximum));
    return levels;
}

Result<ContourSet> contourLines(const FieldDataset& d, std::size_t frame, const std::vector<double>& requested, double labelSpacing)
{
    auto pieces = piecesOf(d, frame);
    if (!pieces)
        return Result<ContourSet>::failure(pieces.message());
    const std::vector<double> levels = sortedLevels(requested);
    if (levels.empty())
        return Result<ContourSet>::failure("no finite contour level");
    ContourSet set;
    set.skippedCells = pieces.value().skipped;
    if (labelSpacing <= 0.0)
        labelSpacing = 0.2 * extentOf(pieces.value());
    double step = std::numeric_limits<double>::infinity();
    for (std::size_t i = 1; i < levels.size(); ++i)
        step = std::min(step, levels[i] - levels[i - 1]);
    if (!std::isfinite(step))
        step = std::max(std::abs(levels.front()), 1e-300);
    const std::string unit = d.metadata.quantity.unit == "1" ? std::string() : " " + d.metadata.quantity.unit;
    for (double level : levels) {
        ContourLine line;
        line.level = level;
        line.label = formatTick(level, step) + unit;
        for (const auto& q : pieces.value().quads)
            quadSegments(q, level, line.segments);
        for (const auto& t : pieces.value().triangles)
            triangleSegments(t, level, line.segments);
        for (const auto& s : line.segments) {
            const Vec3 mid = 0.5 * (s[0] + s[1]);
            bool far = true;
            for (const Vec3& a : line.labelAnchors)
                far = far && (a - mid).norm() >= labelSpacing;
            if (far)
                line.labelAnchors.push_back(mid);
        }
        set.lines.push_back(std::move(line));
    }
    if (set.skippedCells > 0)
        set.notes.push_back(std::to_string(set.skippedCells) + " cell(s) with a masked sample are not contoured (" + d.mask->reason + ")");
    if (!pieces.value().quads.empty())
        set.notes.push_back("lines are straight between their crossings of the cell edges (the bilinear level set is curved inside a cell)");
    return set;
}

Result<ContourSet> filledContours(const FieldDataset& d, std::size_t frame, const std::vector<double>& requested)
{
    auto pieces = piecesOf(d, frame);
    if (!pieces)
        return Result<ContourSet>::failure(pieces.message());
    const std::vector<double> levels = sortedLevels(requested);
    if (levels.empty())
        return Result<ContourSet>::failure("no finite contour level");
    std::vector<std::array<Corner, 3>> triangles = pieces.value().triangles;
    for (const auto& q : pieces.value().quads) {
        const Corner centre{0.25 * (q[0].p + q[1].p + q[2].p + q[3].p), 0.25 * (q[0].v + q[1].v + q[2].v + q[3].v)};
        for (int k = 0; k < 4; ++k)
            triangles.push_back({q[static_cast<std::size_t>(k)], q[static_cast<std::size_t>((k + 1) % 4)], centre});
    }
    ContourSet set;
    set.skippedCells = pieces.value().skipped;
    const double inf = std::numeric_limits<double>::infinity();
    for (std::size_t b = 0; b <= levels.size(); ++b) {
        ContourBand band;
        band.lower = b == 0 ? -inf : levels[b - 1];
        band.upper = b == levels.size() ? inf : levels[b];
        for (const auto& t : triangles) {
            const double lo = std::min({t[0].v, t[1].v, t[2].v}), hi = std::max({t[0].v, t[1].v, t[2].v});
            if (hi < band.lower || lo > band.upper)
                continue;
            std::vector<Corner> poly{t[0], t[1], t[2]};
            if (std::isfinite(band.lower))
                poly = clip(poly, band.lower, true);
            if (poly.size() >= 3 && std::isfinite(band.upper))
                poly = clip(poly, band.upper, false);
            for (std::size_t k = 1; k + 1 < poly.size(); ++k) {
                const std::array<Vec3, 3> tri{poly[0].p, poly[k].p, poly[k + 1].p};
                const double area = 0.5 * (tri[1] - tri[0]).cross(tri[2] - tri[0]).norm();
                if (area > 0.0) {
                    band.triangles.push_back(tri);
                    band.area += area;
                }
            }
        }
        set.bands.push_back(std::move(band));
    }
    if (set.skippedCells > 0)
        set.notes.push_back(std::to_string(set.skippedCells) + " cell(s) with a masked sample are not filled (" + d.mask->reason + ")");
    if (!pieces.value().quads.empty())
        set.notes.push_back("grid cells are filled as four triangles about the cell centre (the mean of its corners): band edges inside a cell are "
                            "piecewise linear");
    return set;
}

}  // namespace resonant::visualization
