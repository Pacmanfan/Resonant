#include "optics/SurfaceDesign.h"

#include "optics/NeumannPoisson.h"

#include <algorithm>
#include <cmath>

namespace resonant::optics {

using nlohmann::json;
using V2 = Eigen::Vector2d;

std::optional<Vec3> refractDirection(const Vec3& d, const Vec3& n, double n1, double n2)
{
    const double eta = n1 / n2, cosi = -n.dot(d);
    const double k = 1 - eta * eta * (1 - cosi * cosi);
    if (k < 0)
        return std::nullopt;
    return Vec3((eta * d + (eta * cosi - std::sqrt(k)) * n).normalized());
}

V2 AxisAlignment::toTarget(const V2& a) const
{
    const double p = flipA ? 1 - a.x() : a.x(), q = flipB ? 1 - a.y() : a.y();
    return swap ? V2(q, p) : V2(p, q);
}

Raster AxisAlignment::alignTarget(const Raster& t) const
{
    const int ax = swap ? t.ny : t.nx, ay = swap ? t.nx : t.ny;
    Raster out(ax, ay);
    for (int j = 0; j < ay; ++j)
        for (int i = 0; i < ax; ++i) {
            const int p = flipA ? ax - 1 - i : i, q = flipB ? ay - 1 - j : j;
            out.at(i, j) = swap ? t.at(q, p) : t.at(p, q);
        }
    return out;
}

json AxisAlignment::toJson() const
{
    return {{"swap", swap}, {"reverseFirst", flipA}, {"reverseSecond", flipB}};
}

namespace {
// Where the ray leaving local (x, y) of a flat surface lands on the target, in target-local (x, y).
std::optional<V2> flatImage(const SurfaceGeometry& g, double x, double y)
{
    const Vec3 p = g.base.toWorld(Vec3(x, y, 0));
    const Vec3 din = g.incoming(p), n = g.base.normal();
    Vec3 dout;
    if (g.reflective) {
        dout = din - 2 * din.dot(n) * n;
    } else {
        auto r = refractDirection(din, -n, g.nIn, g.nOut);  // leaves through the +w side
        if (!r)
            return std::nullopt;
        dout = *r;
    }
    const Vec3 tn = g.target.normal();
    const double den = dout.dot(tn);
    if (std::abs(den) < 1e-12)
        return std::nullopt;
    const double t = (g.target.center() - p).dot(tn) / den;
    if (!(t > 0))
        return std::nullopt;
    const Vec3 local = g.target.toLocal(p + t * dout);
    return V2(local.x(), local.y());
}
}  // namespace

AxisAlignment alignAxes(const SurfaceGeometry& g)
{
    AxisAlignment a;
    const double hx = 0.1 * g.base.width(), hy = 0.1 * g.base.height();
    auto c = flatImage(g, 0, 0), px = flatImage(g, hx, 0), py = flatImage(g, 0, hy);
    if (!c || !px || !py)
        return a;  // no image: keep the axes as they are
    const V2 jx = (*px - *c) / hx, jy = (*py - *c) / hy;  // columns: d(target)/dx, d(target)/dy
    if (std::abs(jx.x()) + std::abs(jy.y()) >= std::abs(jx.y()) + std::abs(jy.x())) {
        a.flipA = jx.x() < 0;
        a.flipB = jy.y() < 0;
    } else {
        a.swap = true;
        a.flipA = jx.y() < 0;  // aligned a follows the target's t along the aperture's x
        a.flipB = jy.x() < 0;
    }
    return a;
}

json SurfaceResult::summary() const
{
    json h = json::array();
    for (const auto& it : history)
        h.push_back({it.iteration, it.maxChange, it.slopeResidual, it.invalid});
    return {{"method", "normals from Snell's law / the law of reflection, least-squares (Poisson) integration, alternated"},
            {"nodes", {field.nx, field.ny}},
            {"sag", sag},
            {"maxSlope", maxSlope},
            {"slopeResidual", slopeResidual},
            {"limitedSlopes", limitedSlopes},
            {"invalidNodes", invalidNodes},
            {"history", {{"columns", {"iteration", "maxChange", "slopeResidual", "invalid"}}, {"rows", h}}}};
}

Result<SurfaceResult> constructSurface(const TransportMap& map, const AxisAlignment& alignment, const SurfaceGeometry& g,
                                       const SurfaceSettings& s, const HeightField* initial)
{
    using R = Result<SurfaceResult>;
    const int mx = s.nodesX, my = s.nodesY;
    if (mx < 3 || my < 3 || map.map.empty())
        return R::failure("a surface needs at least 3 x 3 nodes and a transport map");
    const std::size_t N = std::size_t(mx) * my;
    // The target point of every node.
    const std::vector<V2> aligned = map.resample(mx, my);
    std::vector<Vec3> targets(N);
    for (std::size_t k = 0; k < N; ++k) {
        const V2 st = alignment.toTarget(aligned[k]);
        const double X = -0.5 * g.target.width() + st.x() * g.target.width(), Y = -0.5 * g.target.height() + st.y() * g.target.height();
        targets[k] = g.target.toWorld(Vec3(X, Y, 0));
    }
    return constructSurfaceToPoints(targets, g, s, initial);
}

Result<SurfaceResult> constructSurfaceToPoints(const std::vector<Vec3>& targets, const SurfaceGeometry& g, const SurfaceSettings& s,
                                               const HeightField* initial)
{
    using R = Result<SurfaceResult>;
    const int mx = s.nodesX, my = s.nodesY;
    const std::size_t N = std::size_t(mx) * my;
    if (mx < 3 || my < 3 || targets.size() != N)
        return R::failure("a surface needs at least 3 x 3 nodes and one target point for each");
    const double W = g.base.width(), H = g.base.height(), hx = W / (mx - 1), hy = H / (my - 1);
    SurfaceResult out;
    out.field = HeightField::flat(mx, my, W, H);
    if (initial && initial->nx == mx && initial->ny == my)
        out.field.z = initial->z;
    const Mat3 axes = g.base.axes();
    const NeumannPoisson poisson(mx, my, hx, hy);
    std::vector<double> gx(N), gy(N), rhs(N);
    for (int it = 0; it < std::max(1, s.iterations); ++it) {
        int invalid = 0, limited = 0;
        for (int j = 0; j < my; ++j)
            for (int i = 0; i < mx; ++i) {
                const std::size_t k = std::size_t(j) * mx + i;
                const double x = -0.5 * W + i * hx, y = -0.5 * H + j * hy;
                const Vec3 p = g.base.toWorld(Vec3(x, y, out.field.z[k]));
                const Vec3 din = g.incoming(p), dout = (targets[k] - p).normalized();
                const Vec3 N3 = g.reflective ? Vec3(dout - din) : Vec3(g.nIn * din - g.nOut * dout);
                const Vec3 n = axes.transpose() * N3;
                if (!(n.z() > 1e-9 * N3.norm())) {
                    // No surface facing this way sends the ray there; keep the node level.
                    ++invalid;
                    gx[k] = gy[k] = 0;
                    continue;
                }
                double sx = -n.x() / n.z(), sy = -n.y() / n.z();
                if (s.maxSlope > 0) {
                    const double m = std::hypot(sx, sy);
                    if (m > s.maxSlope) {
                        sx *= s.maxSlope / m;
                        sy *= s.maxSlope / m;
                        ++limited;
                    }
                }
                gx[k] = sx;
                gy[k] = sy;
            }
        // Least squares over the edges: each edge wants the mean of its two nodes' slopes.
        std::fill(rhs.begin(), rhs.end(), 0.0);
        for (int j = 0; j < my; ++j)
            for (int i = 0; i < mx; ++i) {
                const std::size_t k = std::size_t(j) * mx + i;
                if (i + 1 < mx) {
                    const double e = 0.5 * (gx[k] + gx[k + 1]);
                    rhs[k] += e / hx;
                    rhs[k + 1] -= e / hx;
                }
                if (j + 1 < my) {
                    const double e = 0.5 * (gy[k] + gy[k + mx]);
                    rhs[k] += e / hy;
                    rhs[k + std::size_t(mx)] -= e / hy;
                }
            }
        std::vector<double> h = poisson.solve(rhs, s.smoothing * hx * hy);
        const double lo = *std::min_element(h.begin(), h.end());
        for (double& v : h)
            v -= lo;  // the relief stands on the base plane
        double change = 0, res = 0;
        int edges = 0;
        for (std::size_t k = 0; k < N; ++k)
            change = std::max(change, std::abs(h[k] - out.field.z[k]));
        out.field.z = h;
        for (int j = 0; j < my; ++j)
            for (int i = 0; i < mx; ++i) {
                const std::size_t k = std::size_t(j) * mx + i;
                if (i + 1 < mx) {
                    const double d = (h[k + 1] - h[k]) / hx - 0.5 * (gx[k] + gx[k + 1]);
                    res += d * d;
                    ++edges;
                }
                if (j + 1 < my) {
                    const double d = (h[k + mx] - h[k]) / hy - 0.5 * (gy[k] + gy[k + mx]);
                    res += d * d;
                    ++edges;
                }
            }
        out.slopeResidual = std::sqrt(res / std::max(1, edges));
        out.invalidNodes = invalid;
        out.limitedSlopes = limited;
        out.history.push_back({it, change, out.slopeResidual, invalid});
        if (change < s.tolerance)
            break;
    }
    // The surface's own slopes and sag.
    double maxSlope = 0;
    for (int j = 0; j < my; ++j)
        for (int i = 0; i < mx; ++i) {
            const std::size_t k = std::size_t(j) * mx + i;
            const double sx = (out.field.z[std::size_t(j) * mx + std::min(i + 1, mx - 1)] - out.field.z[std::size_t(j) * mx + std::max(i - 1, 0)]) /
                              (hx * (std::min(i + 1, mx - 1) - std::max(i - 1, 0)));
            const double sy = (out.field.z[std::size_t(std::min(j + 1, my - 1)) * mx + i] - out.field.z[std::size_t(std::max(j - 1, 0)) * mx + i]) /
                              (hy * (std::min(j + 1, my - 1) - std::max(j - 1, 0)));
            maxSlope = std::max(maxSlope, std::hypot(sx, sy));
            (void)k;
        }
    out.maxSlope = maxSlope;
    out.sag = out.field.maxZ() - out.field.minZ();
    return out;
}

}  // namespace resonant::optics
