#include "mechanics/PlateOutline.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <numbers>
#include <sstream>
#include <tuple>

namespace resonant::mechanics {
namespace {

double cross(const Eigen::Vector2d& a, const Eigen::Vector2d& b)
{
    return a.x() * b.y() - a.y() * b.x();
}

double polygonSignedArea(const std::vector<Eigen::Vector2d>& v)
{
    double a = 0.0;
    for (size_t i = 0; i < v.size(); ++i)
        a += cross(v[i], v[(i + 1) % v.size()]);
    return 0.5 * a;
}

Eigen::Vector2d polygonCentroid(const std::vector<Eigen::Vector2d>& v)
{
    const double a = polygonSignedArea(v);
    Eigen::Vector2d c = Eigen::Vector2d::Zero();
    for (size_t i = 0; i < v.size(); ++i) {
        const Eigen::Vector2d& p = v[i];
        const Eigen::Vector2d& q = v[(i + 1) % v.size()];
        c += (p + q) * cross(p, q);
    }
    return c / (6.0 * a);
}

std::string number(double x)
{
    std::ostringstream s;
    s.precision(4);
    s << x;
    return s.str();
}

int strength(EdgeCondition c)
{
    return c == EdgeCondition::Clamped ? 2 : c == EdgeCondition::SimplySupported ? 1 : 0;
}

void hold(StructuralModel& model, size_t node, EdgeCondition c)
{
    if (c == EdgeCondition::Free)
        return;
    model.fix(node, 0);
    if (c == EdgeCondition::Clamped) {
        model.fix(node, 1);
        model.fix(node, 2);
    }
}

}  // namespace

PlateOutline discOutline(double radius)
{
    PlateOutline o;
    o.shape = PlateOutline::Shape::Disc;
    o.name = "disc";
    o.radius = radius;
    return o;
}

PlateOutline rectangleOutline(double sideA, double sideB)
{
    PlateOutline o;
    o.name = sideA == sideB ? "square" : "rectangle";
    o.vertices = {{-sideA / 2, -sideB / 2}, {sideA / 2, -sideB / 2}, {sideA / 2, sideB / 2}, {-sideA / 2, sideB / 2}};
    return o;
}

PlateOutline regularPolygonOutline(int sides, double circumradius)
{
    PlateOutline o;
    o.name = "regular polygon of " + std::to_string(sides) + " sides";
    for (int k = 0; k < sides; ++k) {
        const double a = 2.0 * std::numbers::pi * k / sides;
        o.vertices.emplace_back(circumradius * std::cos(a), circumradius * std::sin(a));
    }
    return o;
}

PlateOutline equilateralTriangleOutline(double side)
{
    PlateOutline o;
    o.name = "equilateral triangle";
    const double r = side / std::sqrt(3.0);
    o.vertices = {{-side / 2, -r / 2}, {side / 2, -r / 2}, {0.0, r}};
    return o;
}

PlateOutline polygonOutline(std::vector<Eigen::Vector2d> vertices, std::string name)
{
    PlateOutline o;
    o.name = std::move(name);
    o.vertices = std::move(vertices);
    return o;
}

Status validateOutline(const PlateOutline& outline)
{
    if (outline.shape == PlateOutline::Shape::Disc) {
        if (!(outline.radius > 0.0) || !std::isfinite(outline.radius))
            return Status::failure("a disc needs a positive, finite radius");
        return Status::success();
    }
    const std::vector<Eigen::Vector2d>& v = outline.vertices;
    if (v.size() < 3)
        return Status::failure("a polygon outline needs at least three vertices");
    for (const Eigen::Vector2d& p : v)
        if (!p.allFinite())
            return Status::failure("a polygon vertex is not finite");
    const double area = polygonSignedArea(v);
    if (!(area > 0.0))
        return Status::failure("the polygon's vertices must run counter-clockwise and enclose an area");
    double size = 0.0;
    for (size_t i = 0; i < v.size(); ++i)
        size = std::max(size, (v[(i + 1) % v.size()] - v[i]).norm());
    for (size_t i = 0; i < v.size(); ++i)
        if (!((v[(i + 1) % v.size()] - v[i]).norm() > 1e-9 * size))
            return Status::failure("the polygon has two coincident consecutive vertices");
    // Star-shaped about the centroid: every fan triangle positive and the fan turning once.
    const Eigen::Vector2d c = polygonCentroid(v);
    double turn = 0.0;
    for (size_t i = 0; i < v.size(); ++i) {
        const Eigen::Vector2d a = v[i] - c, b = v[(i + 1) % v.size()] - c;
        if (!(cross(a, b) > 1e-9 * area))
            return Status::failure("the polygon is not star-shaped about its centroid (edge " + std::to_string(i) +
                                   " is not seen from it): the fan triangulation cannot mesh it; split it or give a star-shaped outline");
        turn += std::atan2(cross(a, b), a.dot(b));
    }
    if (std::abs(turn - 2.0 * std::numbers::pi) > 1e-6)
        return Status::failure("the polygon winds more than once around its centroid (it intersects itself)");
    return Status::success();
}

double outlineArea(const PlateOutline& outline)
{
    if (outline.shape == PlateOutline::Shape::Disc)
        return std::numbers::pi * outline.radius * outline.radius;
    return polygonSignedArea(outline.vertices);
}

Eigen::Vector2d outlineCentroid(const PlateOutline& outline)
{
    if (outline.shape == PlateOutline::Shape::Disc)
        return Eigen::Vector2d::Zero();
    return polygonCentroid(outline.vertices);
}

Result<TriangulatedOutline> triangulateOutline(const PlateOutline& outline, int divisions)
{
    if (Status s = validateOutline(outline); !s)
        return Result<TriangulatedOutline>::failure(s.message());
    if (divisions < 1 || divisions > 400)
        return Result<TriangulatedOutline>::failure("the mesh divisions must be between 1 and 400");
    TriangulatedOutline t;
    if (outline.shape == PlateOutline::Shape::Disc) {
        const int n = divisions;
        t.points.emplace_back(0.0, 0.0);
        std::vector<int> ringStart(static_cast<size_t>(n) + 1, 0);
        for (int k = 1; k <= n; ++k) {
            ringStart[static_cast<size_t>(k)] = static_cast<int>(t.points.size());
            const double r = outline.radius * k / n;
            for (int j = 0; j < 6 * k; ++j) {
                const double a = 2.0 * std::numbers::pi * j / (6.0 * k);
                t.points.emplace_back(r * std::cos(a), r * std::sin(a));
            }
        }
        auto ring = [&](int k, int j) {  // node j (mod count) of ring k
            if (k == 0)
                return 0;
            return ringStart[static_cast<size_t>(k)] + ((j % (6 * k)) + 6 * k) % (6 * k);
        };
        for (int k = 1; k <= n; ++k)
            for (int s = 0; s < 6; ++s) {
                // Sector s: ring k has nodes s k .. s k + k, ring k - 1 has s (k - 1) .. s (k - 1) + k - 1.
                for (int i = 0; i < k; ++i)
                    t.triangles.push_back({ring(k, s * k + i), ring(k, s * k + i + 1), ring(k - 1, s * (k - 1) + i)});
                for (int i = 0; i + 1 < k; ++i)
                    t.triangles.push_back({ring(k - 1, s * (k - 1) + i), ring(k, s * k + i + 1), ring(k - 1, s * (k - 1) + i + 1)});
            }
        for (int j = 0; j < 6 * n; ++j) {
            t.boundary.push_back(ring(n, j));
            t.boundaryEdge.push_back(-1);
        }
        const double polygonArea = 0.5 * 6 * n * outline.radius * outline.radius * std::sin(2.0 * std::numbers::pi / (6.0 * n));
        t.description = "disc of " + std::to_string(n) + " rings (" + std::to_string(t.triangles.size()) + " triangles): its edge is the "
                        "inscribed polygon of " + std::to_string(6 * n) + " sides, " +
                        number(100.0 * (1.0 - polygonArea / outlineArea(outline))) + " % less area than the circle";
    } else {
        const std::vector<Eigen::Vector2d>& v = outline.vertices;
        const int nv = static_cast<int>(v.size()), N = divisions;
        const Eigen::Vector2d c = polygonCentroid(v);
        std::map<std::tuple<int, int, int, int>, int> index;
        auto node = [&](int fan, int beta, int gamma) {
            const int alpha = N - beta - gamma;
            std::tuple<int, int, int, int> key;
            if (alpha == N)
                key = {0, 0, 0, 0};
            else if (gamma == 0)
                key = {1, fan, beta, 0};  // on spoke `fan` (from the centroid to vertex `fan`)
            else if (beta == 0)
                key = {1, (fan + 1) % nv, gamma, 0};
            else if (alpha == 0)
                key = {2, fan, gamma, 0};  // inside polygon edge `fan`
            else
                key = {3, fan, beta, gamma};
            const auto found = index.find(key);
            if (found != index.end())
                return found->second;
            const Eigen::Vector2d p = (alpha * c + beta * v[static_cast<size_t>(fan)] + gamma * v[static_cast<size_t>((fan + 1) % nv)]) / N;
            t.points.push_back(p);
            index.emplace(key, static_cast<int>(t.points.size()) - 1);
            return static_cast<int>(t.points.size()) - 1;
        };
        for (int f = 0; f < nv; ++f) {
            for (int b = 0; b < N; ++b)
                for (int g = 0; b + g <= N - 1; ++g) {
                    t.triangles.push_back({node(f, b, g), node(f, b + 1, g), node(f, b, g + 1)});
                    if (b + g <= N - 2)
                        t.triangles.push_back({node(f, b + 1, g), node(f, b + 1, g + 1), node(f, b, g + 1)});
                }
        }
        for (int f = 0; f < nv; ++f)
            for (int k = 0; k < N; ++k) {
                t.boundary.push_back(node(f, N - k, k));
                t.boundaryEdge.push_back(k == 0 ? -1 : f);
            }
        t.description = outline.name + ": fan of " + std::to_string(nv) + " triangles from the centroid, each divided " + std::to_string(N) +
                        " x " + std::to_string(N) + " (" + std::to_string(t.triangles.size()) + " triangles)";
    }
    for (const auto& tri : t.triangles) {
        const PlaneTriangle p{t.points[static_cast<size_t>(tri[0])], t.points[static_cast<size_t>(tri[1])], t.points[static_cast<size_t>(tri[2])]};
        const double a = triangleSignedArea(p);
        if (!(a > 0.0))
            return Result<TriangulatedOutline>::failure("the triangulation produced a degenerate element (internal error)");
        t.meshArea += a;
    }
    return t;
}

std::string_view toString(EdgeCondition condition)
{
    switch (condition) {
    case EdgeCondition::Free: return "free";
    case EdgeCondition::SimplySupported: return "simply supported";
    case EdgeCondition::Clamped: return "clamped";
    }
    return "";
}

Result<PlateModel> buildPlate(const PlateSpec& spec)
{
    if (!(spec.thickness > 0.0) || !std::isfinite(spec.thickness))
        return Result<PlateModel>::failure("the plate needs a positive thickness");
    if (Status s = spec.material.validate(); !s)
        return Result<PlateModel>::failure(s.message());
    if (std::abs(spec.axis1.norm() - 1.0) > 1e-9 || std::abs(spec.axis2.norm() - 1.0) > 1e-9 || std::abs(spec.axis1.dot(spec.axis2)) > 1e-9)
        return Result<PlateModel>::failure("the plate's axes must be orthonormal");
    if (spec.outline.shape == PlateOutline::Shape::Polygon && !spec.polygonEdges.empty()
        && spec.polygonEdges.size() != spec.outline.vertices.size())
        return Result<PlateModel>::failure("one edge condition per polygon edge, or none");
    auto mesh = triangulateOutline(spec.outline, spec.divisions);
    if (!mesh)
        return Result<PlateModel>::failure(mesh.message());
    PlateModel plate;
    plate.mesh = std::move(mesh.value());
    StructuralModel& m = plate.model;
    m.kind = ElementKind::PlateTriangle;
    m.axis1 = spec.axis1;
    m.axis2 = spec.axis2;
    m.normal = spec.axis1.cross(spec.axis2);
    m.materials = {spec.material};
    for (const Eigen::Vector2d& p : plate.mesh.points)
        m.nodes.push_back(spec.origin + p.x() * spec.axis1 + p.y() * spec.axis2);
    m.fixed.assign(m.nodes.size(), 0);
    for (const auto& tri : plate.mesh.triangles) {
        Element e;
        e.nodes[0] = tri[0];
        e.nodes[1] = tri[1];
        e.nodes[2] = tri[2];
        e.thickness = spec.thickness;
        m.elements.push_back(e);
    }
    // Edge conditions: a polygon vertex takes the stronger of its two edges' conditions.
    const size_t nv = spec.outline.vertices.size();
    for (size_t b = 0; b < plate.mesh.boundary.size(); ++b) {
        EdgeCondition c = spec.edge;
        if (!spec.polygonEdges.empty()) {
            const int edge = plate.mesh.boundaryEdge[b];
            if (edge >= 0)
                c = spec.polygonEdges[static_cast<size_t>(edge)];
            else {
                const size_t vertex = b / (plate.mesh.boundary.size() / nv);
                const EdgeCondition before = spec.polygonEdges[(vertex + nv - 1) % nv], after = spec.polygonEdges[vertex];
                c = strength(before) >= strength(after) ? before : after;
            }
        }
        hold(m, static_cast<size_t>(plate.mesh.boundary[b]), c);
    }
    for (const PointSupport& s : spec.supports) {
        size_t best = 0;
        double distance = std::numeric_limits<double>::infinity();
        for (size_t n = 0; n < plate.mesh.points.size(); ++n)
            if (const double d = (plate.mesh.points[n] - s.position).norm(); d < distance) {
                distance = d;
                best = n;
            }
        hold(m, best, s.clamped ? EdgeCondition::Clamped : EdgeCondition::SimplySupported);
        plate.supportNodes.push_back(best);
        plate.notes.push_back((s.label.empty() ? std::string("point support") : s.label) + (s.clamped ? " (clamped)" : " (pinned)") +
                              " at the node " + number(distance * 1e3) + " mm from the requested position");
    }
    plate.notes.push_back(plate.mesh.description);
    plate.notes.push_back(std::string("edge: ") + std::string(toString(spec.edge)) +
                          (spec.polygonEdges.empty() ? "" : " (per-edge conditions given)"));
    if (Status s = m.validate(); !s)
        return Result<PlateModel>::failure(s.message());
    return plate;
}

PlateDeflectionSampler::PlateDeflectionSampler(const PlateModel& plate) : plate_(&plate)
{
    const StructuralModel& m = plate.model;
    lower_ = Eigen::Vector2d::Constant(std::numeric_limits<double>::infinity());
    upper_ = -lower_;
    for (const Eigen::Vector2d& p : plate.mesh.points) {
        lower_ = lower_.cwiseMin(p);
        upper_ = upper_.cwiseMax(p);
    }
    // In the outline's coordinates (the mesh points), which differ from the projections of the
    // world nodes by the plate's origin only.
    for (const Element& e : m.elements) {
        PlaneTriangle p;
        for (size_t q = 0; q < 3; ++q)
            p[q] = plate.mesh.points[static_cast<size_t>(e.nodes[q])];
        corners_.push_back(p);
        interpolation_.push_back(plateTriangleInterpolation(p));
    }
    bins_ = std::max(1, static_cast<int>(std::sqrt(static_cast<double>(m.elements.size()))));
    binSize_ = std::max(upper_.x() - lower_.x(), upper_.y() - lower_.y()) / bins_ * (1.0 + 1e-9);
    buckets_.assign(static_cast<size_t>(bins_ * bins_), {});
    auto bin = [&](double v, double lo) { return std::clamp(static_cast<int>((v - lo) / binSize_), 0, bins_ - 1); };
    for (size_t e = 0; e < corners_.size(); ++e) {
        Eigen::Vector2d lo = corners_[e][0].cwiseMin(corners_[e][1]).cwiseMin(corners_[e][2]);
        Eigen::Vector2d hi = corners_[e][0].cwiseMax(corners_[e][1]).cwiseMax(corners_[e][2]);
        for (int i = bin(lo.x(), lower_.x()); i <= bin(hi.x(), lower_.x()); ++i)
            for (int j = bin(lo.y(), lower_.y()); j <= bin(hi.y(), lower_.y()); ++j)
                buckets_[static_cast<size_t>(i * bins_ + j)].push_back(static_cast<int>(e));
    }
    for (const int n : plate.mesh.boundary)
        edge_.push_back(plate.mesh.points[static_cast<size_t>(n)]);
}

bool PlateDeflectionSampler::locate(const Eigen::Vector2d& point, int& element) const
{
    const int i = static_cast<int>(std::floor((point.x() - lower_.x()) / binSize_));
    const int j = static_cast<int>(std::floor((point.y() - lower_.y()) / binSize_));
    if (i < 0 || j < 0 || i >= bins_ || j >= bins_)
        return false;
    for (const int e : buckets_[static_cast<size_t>(i * bins_ + j)]) {
        const PlaneTriangle& p = corners_[static_cast<size_t>(e)];
        const double a = triangleSignedArea(p);
        const double l1 = triangleSignedArea({p[0], point, p[2]}) / a, l2 = triangleSignedArea({p[0], p[1], point}) / a;
        const double tol = -1e-10;
        if (l1 >= tol && l2 >= tol && 1.0 - l1 - l2 >= tol) {
            element = e;
            return true;
        }
    }
    return false;
}

template <typename V, typename S>
bool PlateDeflectionSampler::sample(const V& u, const Eigen::Vector2d& point, S& w) const
{
    int e = 0;
    if (!locate(point, e))
        return false;
    const StructuralModel& m = plate_->model;
    const Element& el = m.elements[static_cast<size_t>(e)];
    Eigen::Matrix<S, 9, 1> ue;
    for (int q = 0; q < 3; ++q)
        for (int d = 0; d < 3; ++d)
            ue(3 * q + d) = u(static_cast<Eigen::Index>(m.dof(static_cast<size_t>(el.nodes[static_cast<size_t>(q)]), d)));
    const Eigen::Matrix<double, 1, 9> n = interpolation_[static_cast<size_t>(e)].at(point);
    w = n.template cast<S>() * ue;
    return true;
}

bool PlateDeflectionSampler::deflection(const Eigen::VectorXd& u, const Eigen::Vector2d& point, double& w) const
{
    return sample(u, point, w);
}

bool PlateDeflectionSampler::deflection(const Eigen::VectorXcd& u, const Eigen::Vector2d& point, std::complex<double>& w) const
{
    return sample(u, point, w);
}

bool PlateDeflectionSampler::inside(const Eigen::Vector2d& point) const
{
    bool in = false;
    for (size_t i = 0, j = edge_.size() - 1; i < edge_.size(); j = i++) {
        const Eigen::Vector2d& a = edge_[i];
        const Eigen::Vector2d& b = edge_[j];
        if ((a.y() > point.y()) != (b.y() > point.y()) && point.x() < (b.x() - a.x()) * (point.y() - a.y()) / (b.y() - a.y()) + a.x())
            in = !in;
    }
    return in;
}

Eigen::Vector2d PlateDeflectionSampler::nearestEdgePoint(const Eigen::Vector2d& point) const
{
    Eigen::Vector2d best = edge_.front();
    double distance = std::numeric_limits<double>::infinity();
    for (size_t i = 0; i < edge_.size(); ++i) {
        const Eigen::Vector2d& a = edge_[i];
        const Eigen::Vector2d& b = edge_[(i + 1) % edge_.size()];
        const Eigen::Vector2d d = b - a;
        const double s = std::clamp((point - a).dot(d) / d.squaredNorm(), 0.0, 1.0);
        const Eigen::Vector2d q = a + s * d;
        if (const double r = (point - q).norm(); r < distance) {
            distance = r;
            best = q;
        }
    }
    return best;
}

}  // namespace resonant::mechanics
