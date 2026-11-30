#include "visualization/FieldSampling.h"

#include <Eigen/Dense>

#include <algorithm>
#include <array>
#include <cmath>

namespace resonant::visualization {

namespace {

constexpr double kParametricSlack = 1e-9;

constexpr std::array<std::array<int, 3>, 20> kHex20Xi{{{-1, -1, -1}, {1, -1, -1}, {1, 1, -1}, {-1, 1, -1},  //
                                                       {-1, -1, 1},  {1, -1, 1},  {1, 1, 1},  {-1, 1, 1},   //
                                                       {0, -1, -1},  {1, 0, -1},  {0, 1, -1}, {-1, 0, -1},  //
                                                       {0, -1, 1},   {1, 0, 1},   {0, 1, 1},  {-1, 0, 1},   //
                                                       {-1, -1, 0},  {1, -1, 0},  {1, 1, 0},  {-1, 1, 0}}};

Vec3 initialGuess(CellType type)
{
    switch (type) {
    case CellType::Line: return {0.5, 0.0, 0.0};
    case CellType::Triangle: return {1.0 / 3.0, 1.0 / 3.0, 0.0};
    case CellType::Tetra: return {0.25, 0.25, 0.25};
    default: return Vec3::Zero();
    }
}

bool insideNatural(CellType type, const Vec3& xi)
{
    const double e = kParametricSlack;
    switch (type) {
    case CellType::Vertex: return true;
    case CellType::Line: return xi(0) >= -e && xi(0) <= 1.0 + e;
    case CellType::Triangle: return xi(0) >= -e && xi(1) >= -e && xi(0) + xi(1) <= 1.0 + e;
    case CellType::Tetra: return xi(0) >= -e && xi(1) >= -e && xi(2) >= -e && xi.sum() <= 1.0 + e;
    case CellType::Quad: return std::abs(xi(0)) <= 1.0 + e && std::abs(xi(1)) <= 1.0 + e;
    case CellType::Hexa:
    case CellType::Hexa20: return xi.cwiseAbs().maxCoeff() <= 1.0 + e;
    }
    return false;
}

struct Location {
    bool inside = false;
    Vec3 xi = Vec3::Zero();
    double distance = 0.0;
};

// Inverse of the cell's map at p: Newton (Gauss-Newton for lines and surfaces) from the centre.
Location locate(const CellMesh& mesh, std::size_t cell, const Vec3& p, double tolerance)
{
    const CellType type = mesh.types[cell];
    const int nodes = mesh.nodesOf(cell);
    Location out;
    if (type == CellType::Vertex) {
        out.distance = (p - (*mesh.points)[mesh.node(cell, 0)]).norm();
        out.inside = out.distance <= tolerance;
        return out;
    }
    Eigen::MatrixXd x(nodes, 3);
    Vec3 lo = Vec3::Constant(std::numeric_limits<double>::infinity()), hi = -lo;
    for (int k = 0; k < nodes; ++k) {
        const Vec3& q = (*mesh.points)[mesh.node(cell, k)];
        x.row(k) = q.transpose();
        lo = lo.cwiseMin(q);
        hi = hi.cwiseMax(q);
    }
    const double slack = tolerance + 1e-9 * (hi - lo).norm();
    if ((p.array() < lo.array() - slack).any() || (p.array() > hi.array() + slack).any())
        return out;
    const int d = dimensionOf(type);
    Vec3 xi = initialGuess(type);
    Eigen::VectorXd n;
    Eigen::MatrixXd dn;
    Vec3 residual = Vec3::Zero();
    for (int iteration = 0; iteration < 40; ++iteration) {
        shapeFunctions(type, xi, n, dn);
        const Vec3 at = x.transpose() * n;
        residual = p - at;
        const Eigen::MatrixXd j = x.transpose() * dn.leftCols(d);  // 3 x d
        const Eigen::VectorXd step = j.colPivHouseholderQr().solve(residual);
        xi.head(d) += step;
        if (step.norm() < 1e-13)
            break;
    }
    shapeFunctions(type, xi, n, dn);
    out.xi = xi;
    out.distance = (p - Vec3(x.transpose() * n)).norm();
    out.inside = insideNatural(type, xi) && out.distance <= tolerance;
    return out;
}

FieldSample notValid(FieldSample s, std::string reason)
{
    s.valid = false;
    s.values.clear();
    s.reason = std::move(reason);
    return s;
}

// Reads the weighted tuples; refuses when any tuple with weight is masked.
FieldSample finish(const FieldDataset& d, std::size_t frame, FieldSample s)
{
    for (const auto& [tuple, weight] : s.weights)
        if (weight != 0.0 && !d.valid(tuple)) {
            const std::string reason =
                (s.weights.size() == 1 ? "the sample is masked: " : "a sample it would be interpolated from is masked: ") + d.mask->reason;
            return notValid(std::move(s), reason);
        }
    s.values.assign(static_cast<std::size_t>(d.layout.components()), std::complex<double>(0.0, 0.0));
    for (const auto& [tuple, weight] : s.weights)
        for (int c = 0; c < d.layout.components(); ++c)
            s.values[static_cast<std::size_t>(c)] += weight * d.value(frame, tuple, c);
    s.valid = true;
    return s;
}

Result<FieldSample> sampleGrid(const FieldDataset& d, std::size_t frame, const Vec3& p, double tolerance)
{
    const StructuredGrid& g = d.geometry->grid;
    FieldSample s;
    s.interpolation = d.metadata.interpolation;
    std::array<int, 3> counts{g.nu, g.nv, g.nw};
    std::array<Vec3, 3> axes{g.axisU, g.axisV, g.axisW};
    std::array<int, 3> sampled{};
    int k = 0;
    for (int a = 0; a < 3; ++a)
        if (counts[static_cast<std::size_t>(a)] > 1)
            sampled[static_cast<std::size_t>(k++)] = a;
    // Parametric coordinates in sample units along the sampled axes.
    std::array<double, 3> coord{0.0, 0.0, 0.0};
    const Vec3 rel = p - g.origin;
    if (k > 0) {
        Eigen::MatrixXd m(3, k);
        for (int c = 0; c < k; ++c) {
            const auto a = static_cast<std::size_t>(sampled[static_cast<std::size_t>(c)]);
            m.col(c) = axes[a] / (counts[a] - 1);
        }
        const Eigen::VectorXd sol = m.colPivHouseholderQr().solve(rel);
        s.distance = (rel - m * sol).norm();
        for (int c = 0; c < k; ++c)
            coord[static_cast<std::size_t>(sampled[static_cast<std::size_t>(c)])] = sol(c);
    } else {
        s.distance = rel.norm();
    }
    if (s.distance > tolerance)
        return notValid(s, "off the grid (" + std::to_string(s.distance) + " m from its " + (k == 2 ? "plane" : k == 1 ? "line" : "point") + ")");
    for (int a = 0; a < 3; ++a) {
        const double top = counts[static_cast<std::size_t>(a)] - 1;
        double& c = coord[static_cast<std::size_t>(a)];
        if (c < -kParametricSlack * std::max(1.0, top) || c > top + kParametricSlack * std::max(1.0, top))
            return notValid(s, "outside the grid");
        c = std::clamp(c, 0.0, top);
    }
    s.inside = true;
    const auto index = [&](const std::array<int, 3>& i) { return g.index(i[0], i[1], i[2]); };
    const Interpolation in = d.metadata.interpolation;
    if (d.association == Association::Cell) {
        std::array<int, 3> c{};
        for (int a = 0; a < 3; ++a) {
            const int n = counts[static_cast<std::size_t>(a)];
            c[static_cast<std::size_t>(a)] = n > 1 ? std::min(static_cast<int>(std::floor(coord[static_cast<std::size_t>(a)])), n - 2) : 0;
        }
        const std::size_t cu = static_cast<std::size_t>(std::max(g.nu - 1, 1)), cv = static_cast<std::size_t>(std::max(g.nv - 1, 1));
        s.cell = static_cast<std::size_t>(c[0]) + cu * (static_cast<std::size_t>(c[1]) + cv * static_cast<std::size_t>(c[2]));
        if (in == Interpolation::None)
            return notValid(s, "cell values without interpolation are not read at a position");
        s.weights = {{s.cell, 1.0}};
        return finish(d, frame, s);
    }
    switch (in) {
    case Interpolation::None:
    case Interpolation::Nearest: {
        std::array<int, 3> i{};
        bool onSample = true;
        for (int a = 0; a < 3; ++a) {
            i[static_cast<std::size_t>(a)] = static_cast<int>(std::lround(coord[static_cast<std::size_t>(a)]));
            onSample = onSample && std::abs(coord[static_cast<std::size_t>(a)] - i[static_cast<std::size_t>(a)]) <= 1e-9;
        }
        if (in == Interpolation::None && !onSample)
            return notValid(s, "between samples: the dataset has values only at its samples");
        s.weights = {{index(i), 1.0}};
        return finish(d, frame, s);
    }
    case Interpolation::Linear: {
        std::array<int, 3> base{};
        std::array<double, 3> frac{};
        for (int a = 0; a < 3; ++a) {
            const int n = counts[static_cast<std::size_t>(a)];
            if (n > 1) {
                base[static_cast<std::size_t>(a)] = std::min(static_cast<int>(std::floor(coord[static_cast<std::size_t>(a)])), n - 2);
                frac[static_cast<std::size_t>(a)] = coord[static_cast<std::size_t>(a)] - base[static_cast<std::size_t>(a)];
            }
        }
        for (int corner = 0; corner < 8; ++corner) {
            std::array<int, 3> i = base;
            double w = 1.0;
            bool used = true;
            for (int a = 0; a < 3; ++a) {
                const int bit = (corner >> a) & 1;
                if (counts[static_cast<std::size_t>(a)] == 1) {
                    used = used && bit == 0;
                    continue;
                }
                i[static_cast<std::size_t>(a)] += bit;
                w *= bit ? frac[static_cast<std::size_t>(a)] : 1.0 - frac[static_cast<std::size_t>(a)];
            }
            if (used && w != 0.0)
                s.weights.push_back({index(i), w});
        }
        return finish(d, frame, s);
    }
    default: return Result<FieldSample>::failure("the interpolation does not apply to a grid");
    }
}

Result<FieldSample> sampleMesh(const FieldDataset& d, std::size_t frame, const Vec3& p, double tolerance)
{
    const CellMesh& m = d.geometry->mesh;
    FieldSample s;
    s.interpolation = d.metadata.interpolation;
    Location best;
    std::size_t bestCell = std::numeric_limits<std::size_t>::max();
    for (std::size_t c = 0; c < m.cellCount(); ++c) {
        const Location l = locate(m, c, p, tolerance);
        if (l.inside && (bestCell == std::numeric_limits<std::size_t>::max() || l.distance < best.distance)) {
            best = l;
            bestCell = c;
            if (dimensionOf(m.types[c]) == 3)
                break;  // inside a solid: the first containing cell is the cell (lower index on a shared face)
        }
    }
    if (bestCell == std::numeric_limits<std::size_t>::max())
        return notValid(s, "not in any cell of the mesh");
    s.inside = true;
    s.cell = bestCell;
    s.distance = best.distance;
    const Interpolation in = d.metadata.interpolation;
    if (d.association == Association::Cell) {
        if (in == Interpolation::None)
            return notValid(s, "cell values without interpolation are not read at a position");
        s.weights = {{bestCell, 1.0}};
        return finish(d, frame, s);
    }
    Eigen::VectorXd n;
    Eigen::MatrixXd dn;
    shapeFunctions(m.types[bestCell], best.xi, n, dn);
    const int nodes = m.nodesOf(bestCell);
    if (in == Interpolation::None || in == Interpolation::Nearest) {
        int nearest = 0;
        double distance = std::numeric_limits<double>::infinity();
        for (int k = 0; k < nodes; ++k) {
            const double dk = ((*m.points)[m.node(bestCell, k)] - p).norm();
            if (dk < distance) {
                distance = dk;
                nearest = k;
            }
        }
        if (in == Interpolation::None && distance > tolerance)
            return notValid(s, "between nodes: the dataset has values only at its nodes");
        s.weights = {{m.node(bestCell, nearest), 1.0}};
        return finish(d, frame, s);
    }
    for (int k = 0; k < nodes; ++k)
        if (n(k) != 0.0)
            s.weights.push_back({m.node(bestCell, k), n(k)});
    return finish(d, frame, s);
}

}  // namespace

void shapeFunctions(CellType type, const Vec3& xi, Eigen::VectorXd& n, Eigen::MatrixXd& dn)
{
    const int count = nodeCount(type);
    n.setZero(count);
    dn.setZero(count, 3);
    const double u = xi(0), v = xi(1), w = xi(2);
    switch (type) {
    case CellType::Vertex: n(0) = 1.0; break;
    case CellType::Line:
        n << 1.0 - u, u;
        dn(0, 0) = -1.0;
        dn(1, 0) = 1.0;
        break;
    case CellType::Triangle:
        n << 1.0 - u - v, u, v;
        dn.row(0) << -1, -1, 0;
        dn.row(1) << 1, 0, 0;
        dn.row(2) << 0, 1, 0;
        break;
    case CellType::Tetra:
        n << 1.0 - u - v - w, u, v, w;
        dn.row(0) << -1, -1, -1;
        dn.row(1) << 1, 0, 0;
        dn.row(2) << 0, 1, 0;
        dn.row(3) << 0, 0, 1;
        break;
    case CellType::Quad:
        for (int k = 0; k < 4; ++k) {
            const double xk = kHex20Xi[static_cast<std::size_t>(k)][0], yk = kHex20Xi[static_cast<std::size_t>(k)][1];
            const double a = 1.0 + u * xk, b = 1.0 + v * yk;
            n(k) = 0.25 * a * b;
            dn(k, 0) = 0.25 * xk * b;
            dn(k, 1) = 0.25 * yk * a;
        }
        break;
    case CellType::Hexa:
        for (int k = 0; k < 8; ++k) {
            const auto& c = kHex20Xi[static_cast<std::size_t>(k)];
            const double a = 1.0 + u * c[0], b = 1.0 + v * c[1], e = 1.0 + w * c[2];
            n(k) = 0.125 * a * b * e;
            dn(k, 0) = 0.125 * c[0] * b * e;
            dn(k, 1) = 0.125 * c[1] * a * e;
            dn(k, 2) = 0.125 * c[2] * a * b;
        }
        break;
    case CellType::Hexa20:
        for (int k = 0; k < 20; ++k) {
            const auto& c = kHex20Xi[static_cast<std::size_t>(k)];
            const double a = 1.0 + u * c[0], b = 1.0 + v * c[1], e = 1.0 + w * c[2];
            if (k < 8) {
                const double s = u * c[0] + v * c[1] + w * c[2] - 2.0;
                n(k) = 0.125 * a * b * e * s;
                dn(k, 0) = 0.125 * c[0] * b * e * (s + a);
                dn(k, 1) = 0.125 * c[1] * a * e * (s + b);
                dn(k, 2) = 0.125 * c[2] * a * b * (s + e);
            } else if (c[0] == 0) {
                n(k) = 0.25 * (1.0 - u * u) * b * e;
                dn(k, 0) = -0.5 * u * b * e;
                dn(k, 1) = 0.25 * (1.0 - u * u) * c[1] * e;
                dn(k, 2) = 0.25 * (1.0 - u * u) * b * c[2];
            } else if (c[1] == 0) {
                n(k) = 0.25 * a * (1.0 - v * v) * e;
                dn(k, 0) = 0.25 * c[0] * (1.0 - v * v) * e;
                dn(k, 1) = -0.5 * v * a * e;
                dn(k, 2) = 0.25 * a * (1.0 - v * v) * c[2];
            } else {
                n(k) = 0.25 * a * b * (1.0 - w * w);
                dn(k, 0) = 0.25 * c[0] * b * (1.0 - w * w);
                dn(k, 1) = 0.25 * a * c[1] * (1.0 - w * w);
                dn(k, 2) = -0.5 * w * a * b;
            }
        }
        break;
    }
}

Result<FieldSample> sampleAt(const FieldDataset& d, std::size_t frame, const Vec3& position, double tolerance)
{
    if (Status v = d.validate(); !v)
        return Result<FieldSample>::failure(v.message());
    return sampleValidated(d, frame, position, tolerance);
}

Result<FieldSample> sampleValidated(const FieldDataset& d, std::size_t frame, const Vec3& position, double tolerance)
{
    if (frame >= d.frames.size())
        return Result<FieldSample>::failure("the dataset has " + std::to_string(d.frames.size()) + " frame(s)");
    if (tolerance <= 0.0)
        tolerance = std::max(1e-6 * d.geometry->characteristicSpacing(), 1e-12);
    switch (d.geometry->kind) {
    case GeometryKind::Grid: return sampleGrid(d, frame, position, tolerance);
    case GeometryKind::Mesh: return sampleMesh(d, frame, position, tolerance);
    case GeometryKind::Points: {
        FieldSample s;
        s.interpolation = d.metadata.interpolation;
        const auto& points = *d.geometry->points;
        std::size_t nearest = 0;
        double distance = std::numeric_limits<double>::infinity();
        for (std::size_t i = 0; i < points.size(); ++i)
            if (const double di = (points[i] - position).norm(); di < distance) {
                distance = di;
                nearest = i;
            }
        s.distance = distance;
        if (points.empty() || (d.metadata.interpolation == Interpolation::None && distance > tolerance))
            return notValid(s, "not at a point of the set");
        s.inside = true;
        s.weights = {{nearest, 1.0}};
        return finish(d, frame, s);
    }
    case GeometryKind::Axis: return Result<FieldSample>::failure("a dataset on a sampled axis is read at an axis coordinate (sampleAxisAt)");
    }
    return Result<FieldSample>::failure("unknown geometry");
}

Result<FieldSample> sampleAxisAt(const FieldDataset& d, std::size_t frame, double x)
{
    if (Status v = d.validate(); !v)
        return Result<FieldSample>::failure(v.message());
    if (d.geometry->kind != GeometryKind::Axis)
        return Result<FieldSample>::failure("the dataset is not on a sampled axis");
    if (frame >= d.frames.size())
        return Result<FieldSample>::failure("the dataset has " + std::to_string(d.frames.size()) + " frame(s)");
    const SampledAxis& axis = d.geometry->axis;
    FieldSample s;
    s.interpolation = d.metadata.interpolation;
    if (axis.count == 0 || !(x >= axis.at(0) - 1e-12 * std::abs(axis.at(0))) || !(x <= axis.at(axis.count - 1) + 1e-12 * std::abs(axis.at(axis.count - 1))))
        return notValid(s, "outside the axis");
    s.inside = true;
    // The interval [i, i + 1] that holds x.
    std::size_t lo = 0, hi = axis.count - 1;
    while (hi - lo > 1) {
        const std::size_t mid = (lo + hi) / 2;
        (axis.at(mid) <= x ? lo : hi) = mid;
    }
    const double a = axis.at(lo), b = axis.count > 1 ? axis.at(hi) : a;
    const double scale = std::max({std::abs(a), std::abs(b), 1e-300});
    const bool atLo = std::abs(x - a) <= 1e-12 * scale, atHi = std::abs(x - b) <= 1e-12 * scale;
    if (d.association == Association::Cell) {
        s.cell = lo;
        s.weights = {{lo, 1.0}};
        return finish(d, frame, s);
    }
    switch (d.metadata.interpolation) {
    case Interpolation::None:
        if (!atLo && !atHi)
            return notValid(s, "between samples: nothing was sampled there");
        s.weights = {{atLo ? lo : hi, 1.0}};
        break;
    case Interpolation::Nearest: s.weights = {{(x - a) <= (b - x) ? lo : hi, 1.0}}; break;
    case Interpolation::Linear: {
        const double t = b > a ? (x - a) / (b - a) : 0.0;
        s.weights = {{lo, 1.0 - t}};
        if (t > 0.0)
            s.weights.push_back({hi, t});
        break;
    }
    default: return Result<FieldSample>::failure("the interpolation does not apply to an axis");
    }
    return finish(d, frame, s);
}

}  // namespace resonant::visualization
