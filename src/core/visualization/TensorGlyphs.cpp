#include "visualization/TensorGlyphs.h"

#include <Eigen/Dense>
#include <Eigen/Eigenvalues>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <map>

namespace resonant::visualization {

namespace {

std::string number(double v)
{
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.4g", v);
    return buffer;
}

Vec3 cellCentre(const Geometry& g, std::size_t cell)
{
    if (g.kind == GeometryKind::Grid) {
        const StructuredGrid& s = g.grid;
        const std::size_t cu = static_cast<std::size_t>(std::max(s.nu - 1, 1)), cv = static_cast<std::size_t>(std::max(s.nv - 1, 1));
        const auto iu = static_cast<int>(cell % cu), iv = static_cast<int>((cell / cu) % cv), iw = static_cast<int>(cell / (cu * cv));
        Vec3 c = Vec3::Zero();
        int n = 0;
        for (int du = 0; du <= (s.nu > 1); ++du)
            for (int dv = 0; dv <= (s.nv > 1); ++dv)
                for (int dw = 0; dw <= (s.nw > 1); ++dw) {
                    c += s.point(iu + du, iv + dv, iw + dw);
                    ++n;
                }
        return c / n;
    }
    const CellMesh& m = g.mesh;
    const int corners = m.types[cell] == CellType::Hexa20 ? 8 : m.nodesOf(cell);
    Vec3 c = Vec3::Zero();
    for (int k = 0; k < corners; ++k)
        c += (*m.points)[m.node(cell, k)];
    return c / corners;
}

// An icosahedron refined `n` times, projected on the unit sphere.
void icosphere(int n, std::vector<Vec3>& points, std::vector<std::array<std::uint32_t, 3>>& triangles)
{
    const double t = (1.0 + std::sqrt(5.0)) / 2.0;
    points = {{-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t}, {0, -1, -t}, {0, 1, -t}, {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1}};
    for (Vec3& p : points)
        p.normalize();
    triangles = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
                 {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
    for (int level = 0; level < n; ++level) {
        std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint32_t> middle;
        const auto mid = [&](std::uint32_t a, std::uint32_t b) {
            const auto key = std::minmax(a, b);
            auto it = middle.find(key);
            if (it != middle.end())
                return it->second;
            points.push_back((points[a] + points[b]).normalized());
            const auto index = static_cast<std::uint32_t>(points.size() - 1);
            middle.emplace(key, index);
            return index;
        };
        std::vector<std::array<std::uint32_t, 3>> next;
        for (const auto& tr : triangles) {
            const std::uint32_t a = mid(tr[0], tr[1]), b = mid(tr[1], tr[2]), c = mid(tr[2], tr[0]);
            next.push_back({tr[0], a, c});
            next.push_back({tr[1], b, a});
            next.push_back({tr[2], c, b});
            next.push_back({a, b, c});
        }
        triangles = std::move(next);
    }
}

Result<DirectionalSurface> surfaceOf(const std::function<double(const Vec3&)>& value, int subdivisions)
{
    if (subdivisions < 0 || subdivisions > 6)
        return Result<DirectionalSurface>::failure("0 to 6 subdivisions of the icosahedron");
    DirectionalSurface s;
    std::vector<Vec3> directions;
    icosphere(subdivisions, directions, s.triangles);
    s.minimum = std::numeric_limits<double>::infinity();
    s.maximum = -s.minimum;
    for (const Vec3& n : directions) {
        const double r = value(n);
        s.values.push_back(r);
        s.positions.push_back(std::abs(r) * n);
        if (r < s.minimum) {
            s.minimum = r;
            s.minimumDirection = n;
        }
        if (r > s.maximum) {
            s.maximum = r;
            s.maximumDirection = n;
        }
    }
    return s;
}

}  // namespace

Result<TensorGlyphSet> tensorGlyphs(const FieldDataset& d, std::size_t frame, const TensorGlyphOptions& o)
{
    using R = Result<TensorGlyphSet>;
    if (Status s = d.validate(); !s)
        return R::failure(s.message());
    if (d.layout.rank != 2 || !d.layout.symmetric)
        return R::failure("tensor glyphs show a symmetric second-order tensor");
    if (d.complex)
        return R::failure("tensor glyphs of harmonic phasors are not defined: take an instant or a part first");
    if (frame >= d.frames.size())
        return R::failure("the dataset has no frame " + std::to_string(frame));
    if (o.stride < 1 || !(o.scale >= 0.0) || !(o.minimumFraction >= 0.0 && o.minimumFraction < 1.0))
        return R::failure("glyph options: a stride of at least 1, a non-negative scale, a minimum fraction in [0, 1)");
    if (d.geometry->kind == GeometryKind::Axis)
        return R::failure("a dataset on a non-spatial axis has no positions for glyphs");
    TensorGlyphSet set;
    set.shape = o.shape;
    set.unit = d.metadata.quantity.unit;
    set.frame = d.metadata.frame;
    const Geometry& g = *d.geometry;
    std::vector<std::pair<Vec3, std::size_t>> samples;
    if (g.kind == GeometryKind::Grid && d.association == Association::Point) {
        const StructuredGrid& s = g.grid;
        for (int iw = 0; iw < s.nw; iw += o.stride)
            for (int iv = 0; iv < s.nv; iv += o.stride)
                for (int iu = 0; iu < s.nu; iu += o.stride)
                    samples.push_back({s.point(iu, iv, iw), s.index(iu, iv, iw)});
    } else {
        for (std::size_t t = 0; t < d.tupleCount(); t += static_cast<std::size_t>(o.stride))
            samples.push_back({d.association == Association::Point ? g.position(t) : cellCentre(g, t), t});
    }
    double spacing = g.characteristicSpacing() * o.stride;
    if (!(spacing > 0.0) && samples.size() > 1) {
        // A point set: the mean distance to the nearest other point (a box estimate for many points).
        if (samples.size() <= 2000) {
            double sum = 0.0;
            for (const auto& [p, t] : samples) {
                double nearest = std::numeric_limits<double>::infinity();
                for (const auto& [q, u] : samples)
                    if (u != t)
                        nearest = std::min(nearest, (p - q).norm());
                sum += nearest;
            }
            spacing = sum / static_cast<double>(samples.size());
        } else {
            Vec3 lo = samples.front().first, hi = lo;
            for (const auto& [p, t] : samples) {
                lo = lo.cwiseMin(p);
                hi = hi.cwiseMax(p);
            }
            spacing = (hi - lo).norm() / std::cbrt(static_cast<double>(samples.size()));
        }
    }
    spacing = std::max(spacing, 1e-300);
    std::vector<TensorGlyph> glyphs;
    for (const auto& [p, t] : samples) {
        if (!d.valid(t)) {
            ++set.leftOut;
            continue;
        }
        Eigen::SelfAdjointEigenSolver<Eigen::Matrix3d> solver(d.tensor(frame, t).real());
        TensorGlyph glyph;
        glyph.centre = p;
        glyph.values = solver.eigenvalues().reverse();
        glyph.axes = solver.eigenvectors().rowwise().reverse();
        if (glyph.axes.determinant() < 0.0)
            glyph.axes.col(2) *= -1.0;  // a right-handed frame (an eigenvector's sign is arbitrary)
        set.largest = std::max(set.largest, glyph.values.cwiseAbs().maxCoeff());
        glyphs.push_back(glyph);
    }
    set.scale = o.scale > 0.0 ? o.scale : (set.largest > 0.0 ? 0.5 * spacing / set.largest : 0.0);
    for (TensorGlyph& glyph : glyphs) {
        if (glyph.values.cwiseAbs().maxCoeff() < o.minimumFraction * set.largest || !(glyph.values.cwiseAbs().maxCoeff() > 0.0)) {
            ++set.leftOut;
            continue;
        }
        glyph.radii = glyph.values.cwiseAbs() * set.scale;
        set.glyphs.push_back(glyph);
    }
    const std::string unit = set.unit == "1" ? std::string() : " " + set.unit;
    set.notes.push_back(std::string(o.shape == TensorGlyphShape::Ellipsoid ? "ellipsoids" : "principal axes") +
                        " along the eigenvectors in the frame '" + set.frame + "'; half-axis " + number(set.scale) + " m per" + unit +
                        " of |principal value|; signs kept (colour: the normal component n^T T n on the glyph)");
    if (set.leftOut > 0)
        set.notes.push_back(std::to_string(set.leftOut) + " point(s) left out (masked, zero, or below " + number(o.minimumFraction * 100.0) +
                            " % of the largest)");
    return set;
}

Result<DirectionalSurface> directionalSurface(const Eigen::Matrix3d& k, int subdivisions)
{
    if (!k.allFinite() || (k - k.transpose()).cwiseAbs().maxCoeff() > 1e-9 * std::max(1e-300, k.cwiseAbs().maxCoeff()))
        return Result<DirectionalSurface>::failure("a directional surface needs a finite symmetric tensor");
    return surfaceOf([&](const Vec3& n) { return n.dot(k * n); }, subdivisions);
}

Result<DirectionalSurface> youngsModulusSurface(const Eigen::Matrix<double, 6, 6>& c, VoigtOrder order, int subdivisions)
{
    if (!c.allFinite() || (c - c.transpose()).cwiseAbs().maxCoeff() > 1e-9 * std::max(1e-300, c.cwiseAbs().maxCoeff()))
        return Result<DirectionalSurface>::failure("a stiffness matrix is finite and symmetric");
    Eigen::LLT<Eigen::Matrix<double, 6, 6>> llt(c);
    if (llt.info() != Eigen::Success)
        return Result<DirectionalSurface>::failure("the stiffness is not positive definite: no stable material has it");
    const Eigen::Matrix<double, 6, 6> s = llt.solve(Eigen::Matrix<double, 6, 6>::Identity());
    // Uniaxial stress along n: 1 / E(n) = a^T S a with a the Voigt vector of n n (engineering shear).
    return surfaceOf(
        [&](const Vec3& n) {
            Eigen::Matrix<double, 6, 1> a;
            if (order == VoigtOrder::XxYyZzYzZxXy)
                a << n.x() * n.x(), n.y() * n.y(), n.z() * n.z(), n.y() * n.z(), n.z() * n.x(), n.x() * n.y();
            else
                a << n.x() * n.x(), n.y() * n.y(), n.z() * n.z(), n.x() * n.y(), n.y() * n.z(), n.z() * n.x();
            return 1.0 / a.dot(s * a);
        },
        subdivisions);
}

}  // namespace resonant::visualization
