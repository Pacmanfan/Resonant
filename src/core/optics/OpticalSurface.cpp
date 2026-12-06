#include "optics/OpticalSurface.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace resonant::optics {

using nlohmann::json;

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kInf = std::numeric_limits<double>::infinity();

Mat3 frame(const Vec3& normal, const Vec3& up)
{
    const Vec3 w = normal.normalized();
    Vec3 v = up - w * w.dot(up);
    if (v.norm() < 1e-9) {
        const Vec3 helper = std::abs(w.x()) < 0.9 ? Vec3::UnitX() : Vec3::UnitY();
        v = helper - w * w.dot(helper);
    }
    v.normalize();
    const Vec3 u = v.cross(w).normalized();
    Mat3 m;
    m.col(0) = u;
    m.col(1) = v;
    m.col(2) = w;
    return m;
}

// Catmull-Rom weights and their derivatives at t in [0, 1].
void catmullRom(double t, double w[4], double dw[4])
{
    const double t2 = t * t, t3 = t2 * t;
    w[0] = 0.5 * (-t + 2 * t2 - t3);
    w[1] = 0.5 * (2 - 5 * t2 + 3 * t3);
    w[2] = 0.5 * (t + 4 * t2 - 3 * t3);
    w[3] = 0.5 * (-t2 + t3);
    dw[0] = 0.5 * (-1 + 4 * t - 3 * t2);
    dw[1] = 0.5 * (-10 * t + 9 * t2);
    dw[2] = 0.5 * (1 + 8 * t - 9 * t2);
    dw[3] = 0.5 * (-2 * t + 3 * t2);
}

Vec3 vec(const json& j, const char* key, const Vec3& fallback)
{
    if (!j.contains(key))
        return fallback;
    const json& a = j.at(key);
    if (!a.is_array() || a.size() != 3)
        return Vec3::Constant(std::numeric_limits<double>::quiet_NaN());
    return Vec3(a[0].get<double>(), a[1].get<double>(), a[2].get<double>());
}

json arr(const Vec3& v)
{
    return json::array({v.x(), v.y(), v.z()});
}

// The ray's parameter interval inside an axis-aligned box, or false.
bool clipBox(const Vec3& o, const Vec3& d, const Vec3& lo, const Vec3& hi, double& t0, double& t1)
{
    for (int a = 0; a < 3; ++a) {
        if (std::abs(d[a]) < 1e-300) {
            if (o[a] < lo[a] || o[a] > hi[a])
                return false;
            continue;
        }
        double ta = (lo[a] - o[a]) / d[a], tb = (hi[a] - o[a]) / d[a];
        if (ta > tb)
            std::swap(ta, tb);
        t0 = std::max(t0, ta);
        t1 = std::min(t1, tb);
        if (t0 > t1)
            return false;
    }
    return true;
}
}  // namespace

std::string toString(SurfaceShape shape)
{
    switch (shape) {
    case SurfaceShape::Plane: return "plane";
    case SurfaceShape::Sphere: return "sphere";
    case SurfaceShape::HeightField: return "height-field";
    case SurfaceShape::Mesh: return "mesh";
    }
    return "plane";
}

// --- height field ---------------------------------------------------------------------------

HeightField HeightField::flat(int nx, int ny, double width, double height)
{
    HeightField f;
    f.nx = std::max(nx, 2);
    f.ny = std::max(ny, 2);
    f.width = width;
    f.height = height;
    f.z.assign(std::size_t(f.nx) * f.ny, 0.0);
    return f;
}

double HeightField::node(int i, int j) const
{
    i = std::clamp(i, 0, nx - 1);
    j = std::clamp(j, 0, ny - 1);
    return z[std::size_t(j) * nx + i];
}

double HeightField::at(double x, double y) const
{
    const double dx = width / (nx - 1), dy = height / (ny - 1);
    const double gx = std::clamp((x + 0.5 * width) / dx, 0.0, double(nx - 1));
    const double gy = std::clamp((y + 0.5 * height) / dy, 0.0, double(ny - 1));
    const int i = std::min(int(gx), nx - 2), j = std::min(int(gy), ny - 2);
    double wx[4], dwx[4], wy[4], dwy[4];
    catmullRom(gx - i, wx, dwx);
    catmullRom(gy - j, wy, dwy);
    double h = 0;
    for (int b = 0; b < 4; ++b)
        for (int a = 0; a < 4; ++a)
            h += wx[a] * wy[b] * node(i - 1 + a, j - 1 + b);
    return h;
}

void HeightField::gradient(double x, double y, double& dzdx, double& dzdy) const
{
    const double dx = width / (nx - 1), dy = height / (ny - 1);
    const double gx = std::clamp((x + 0.5 * width) / dx, 0.0, double(nx - 1));
    const double gy = std::clamp((y + 0.5 * height) / dy, 0.0, double(ny - 1));
    const int i = std::min(int(gx), nx - 2), j = std::min(int(gy), ny - 2);
    double wx[4], dwx[4], wy[4], dwy[4];
    catmullRom(gx - i, wx, dwx);
    catmullRom(gy - j, wy, dwy);
    dzdx = dzdy = 0;
    for (int b = 0; b < 4; ++b)
        for (int a = 0; a < 4; ++a) {
            const double p = node(i - 1 + a, j - 1 + b);
            dzdx += dwx[a] * wy[b] * p;
            dzdy += wx[a] * dwy[b] * p;
        }
    dzdx /= dx;
    dzdy /= dy;
}

double HeightField::minZ() const
{
    return z.empty() ? 0.0 : *std::min_element(z.begin(), z.end());
}

double HeightField::maxZ() const
{
    return z.empty() ? 0.0 : *std::max_element(z.begin(), z.end());
}

double HeightField::lowerBound() const
{
    const double lo = minZ();
    return lo - 0.28125 * (maxZ() - lo);
}

double HeightField::upperBound() const
{
    const double hi = maxZ();
    return hi + 0.28125 * (hi - minZ());
}

// --- construction -----------------------------------------------------------------------------

OpticalSurface OpticalSurface::plane(const Vec3& center, const Vec3& normal, const Vec3& up, double width, double height,
                                     const std::string& aperture)
{
    OpticalSurface s;
    s.shape_ = SurfaceShape::Plane;
    s.center_ = center;
    s.axes_ = frame(normal, up);
    s.width_ = width;
    s.height_ = aperture == "disc" ? width : height;
    s.aperture_ = aperture;
    return s;
}

OpticalSurface OpticalSurface::sphere(const Vec3& center, const Vec3& normal, const Vec3& up, double radius, double width, double height,
                                      const std::string& aperture)
{
    OpticalSurface s = plane(center, normal, up, width, height, aperture);
    s.shape_ = SurfaceShape::Sphere;
    s.radius_ = radius;
    return s;
}

OpticalSurface OpticalSurface::heightField(const Vec3& center, const Vec3& normal, const Vec3& up, HeightField field)
{
    OpticalSurface s = plane(center, normal, up, field.width, field.height, "rectangle");
    s.shape_ = SurfaceShape::HeightField;
    s.setField(std::move(field));
    return s;
}

void OpticalSurface::setField(HeightField field)
{
    field_ = std::move(field);
    fieldLo_ = field_.lowerBound();
    fieldHi_ = field_.upperBound();
}

OpticalSurface OpticalSurface::mesh(const TriangleMesh& triangles, const Mat4& model)
{
    OpticalSurface s;
    s.shape_ = SurfaceShape::Mesh;
    s.aperture_ = "mesh";
    for (std::size_t t = 0; t < triangles.triangleCount(); ++t) {
        std::array<Vec3, 3> v;
        for (int k = 0; k < 3; ++k) {
            const Eigen::Vector3f& p = triangles.positions[triangles.indices[3 * t + k]];
            const Eigen::Vector4d h = model * Eigen::Vector4d(p.x(), p.y(), p.z(), 1.0);
            v[k] = h.head<3>();
        }
        s.tri_.push_back(v);
    }
    s.buildHierarchy();
    return s;
}

void OpticalSurface::buildHierarchy()
{
    nodes_.clear();
    order_.resize(tri_.size());
    for (std::size_t i = 0; i < tri_.size(); ++i)
        order_[i] = int(i);
    if (tri_.empty())
        return;
    std::vector<Vec3> centroid(tri_.size());
    for (std::size_t i = 0; i < tri_.size(); ++i)
        centroid[i] = (tri_[i][0] + tri_[i][1] + tri_[i][2]) / 3.0;
    // Iterative median split: (node, first, count).
    struct Task {
        int node, first, count;
    };
    nodes_.push_back(Node());
    std::vector<Task> stack = {{0, 0, int(tri_.size())}};
    while (!stack.empty()) {
        const Task task = stack.back();
        stack.pop_back();
        Vec3 lo = Vec3::Constant(kInf), hi = Vec3::Constant(-kInf);
        for (int k = task.first; k < task.first + task.count; ++k)
            for (const Vec3& p : tri_[order_[k]]) {
                lo = lo.cwiseMin(p);
                hi = hi.cwiseMax(p);
            }
        nodes_[task.node].lo = lo;
        nodes_[task.node].hi = hi;
        if (task.count <= 4) {
            nodes_[task.node].first = task.first;
            nodes_[task.node].count = task.count;
            continue;
        }
        int axis = 0;
        const Vec3 extent = hi - lo;
        if (extent.y() > extent[axis])
            axis = 1;
        if (extent.z() > extent[axis])
            axis = 2;
        const int mid = task.first + task.count / 2;
        std::nth_element(order_.begin() + task.first, order_.begin() + mid, order_.begin() + task.first + task.count,
                         [&](int a, int b) { return centroid[a][axis] < centroid[b][axis]; });
        const int left = int(nodes_.size());
        nodes_.push_back(Node());
        nodes_.push_back(Node());
        nodes_[task.node].left = left;
        nodes_[task.node].right = left + 1;
        stack.push_back({left, task.first, mid - task.first});
        stack.push_back({left + 1, mid, task.first + task.count - mid});
    }
}

// --- geometry ---------------------------------------------------------------------------------

bool OpticalSurface::inside(double x, double y) const
{
    if (aperture_ == "disc")
        return x * x + y * y <= 0.25 * width_ * width_ * (1 + 1e-12);
    if (!(std::abs(x) <= 0.5 * width_ * (1 + 1e-12) && std::abs(y) <= 0.5 * height_ * (1 + 1e-12)))
        return false;
    if (!profiled_)
        return true;
    const double tol = 1e-12 * height_;
    return y >= profileLow(x) - tol && y <= profileHigh(x) + tol;
}

void OpticalSurface::setProfile(const std::vector<double>& first, const std::vector<double>& second)
{
    auto curve = [&](const std::vector<double>& h) {
        HeightField f = HeightField::flat(int(h.size()), 2, width_, 1.0);
        for (std::size_t i = 0; i < h.size(); ++i)
            f.z[i] = f.z[h.size() + i] = h[i];
        return f;
    };
    profiled_ = first.size() >= 2 && second.size() >= 2;
    if (profiled_) {
        profileFirst_ = curve(first);
        profileSecond_ = curve(second);
    }
}

double OpticalSurface::profileLow(double x) const
{
    return profiled_ ? std::min(profileFirst_.at(x, 0.0), profileSecond_.at(x, 0.0)) : -0.5 * height_;
}

double OpticalSurface::profileHigh(double x) const
{
    return profiled_ ? std::max(profileFirst_.at(x, 0.0), profileSecond_.at(x, 0.0)) : 0.5 * height_;
}

Vec3 OpticalSurface::normalAt(double x, double y) const
{
    switch (shape_) {
    case SurfaceShape::Sphere: {
        const double r2 = x * x + y * y, R = radius_;
        const double z = R - (R > 0 ? 1 : -1) * std::sqrt(std::max(R * R - r2, 0.0));
        const Vec3 p(x, y, z), c(0, 0, R);
        return (axes_ * ((R > 0 ? 1.0 : -1.0) * (c - p) / std::abs(R))).normalized();
    }
    case SurfaceShape::HeightField: {
        double gx, gy;
        field_.gradient(x, y, gx, gy);
        return (axes_ * Vec3(-gx, -gy, 1.0)).normalized();
    }
    default: return axes_.col(2);
    }
}

std::optional<SurfaceHit> OpticalSurface::intersect(const Vec3& origin, const Vec3& direction, double tMin, double tMax) const
{
    if (shape_ == SurfaceShape::Mesh)
        return intersectMesh(origin, direction, tMin, tMax);
    const Vec3 o = toLocal(origin);
    const Vec3 d = axes_.transpose() * direction;
    if (shape_ == SurfaceShape::HeightField)
        return intersectField(o, d, tMin, tMax);
    SurfaceHit hit;
    if (shape_ == SurfaceShape::Plane) {
        if (std::abs(d.z()) < 1e-300)
            return std::nullopt;
        const double t = -o.z() / d.z();
        if (!(t > tMin && t < tMax))
            return std::nullopt;
        const Vec3 p = o + t * d;
        if (!inside(p.x(), p.y()))
            return std::nullopt;
        hit.t = t;
        hit.x = p.x();
        hit.y = p.y();
        hit.point = toWorld(Vec3(p.x(), p.y(), 0.0));
        hit.normal = axes_.col(2);
        return hit;
    }
    // Sphere: |o + t d - c|^2 = R^2 with c = (0, 0, R).
    const double R = radius_;
    if (R == 0.0)
        return std::nullopt;
    const Vec3 c(0, 0, R);
    const Vec3 oc = o - c;
    const double b = oc.dot(d), cc = oc.squaredNorm() - R * R;
    const double disc = b * b - cc;
    if (disc < 0)
        return std::nullopt;
    const double sq = std::sqrt(disc);
    for (double t : {-b - sq, -b + sq}) {
        if (!(t > tMin && t < tMax))
            continue;
        const Vec3 p = o + t * d;
        if ((R > 0 ? 1.0 : -1.0) * (p - c).z() >= 0)  // the far hemisphere
            continue;
        if (!inside(p.x(), p.y()))
            continue;
        hit.t = t;
        hit.x = p.x();
        hit.y = p.y();
        hit.point = toWorld(p);
        hit.normal = (axes_ * ((R > 0 ? 1.0 : -1.0) * (c - p) / std::abs(R))).normalized();
        return hit;
    }
    return std::nullopt;
}

std::optional<SurfaceHit> OpticalSurface::intersectField(const Vec3& o, const Vec3& d, double tMin, double tMax) const
{
    const double pad = 1e-9 + 1e-9 * std::max(width_, height_);
    const Vec3 lo(-0.5 * width_, -0.5 * height_, fieldLo_ - pad), hi(0.5 * width_, 0.5 * height_, fieldHi_ + pad);
    double t0 = tMin, t1 = tMax;
    if (!clipBox(o, d, lo, hi, t0, t1))
        return std::nullopt;
    auto f = [&](double t) {
        const Vec3 p = o + t * d;
        return p.z() - field_.at(p.x(), p.y());
    };
    const double cell = std::min(width_ / (field_.nx - 1), height_ / (field_.ny - 1));
    const double dxy = std::hypot(d.x(), d.y());
    int steps = 8;
    if (dxy > 1e-12)
        steps = std::max(steps, int(std::ceil((t1 - t0) * dxy / (0.5 * cell))));
    steps = std::min(steps, 8192);
    double ta = t0, fa = f(ta);
    for (int s = 1; s <= steps; ++s) {
        const double tb = t0 + (t1 - t0) * s / steps;
        const double fb = f(tb);
        if ((fa <= 0 && fb > 0) || (fa >= 0 && fb < 0) || fb == 0.0) {
            double a = ta, b = tb, fA = fa;
            for (int it = 0; it < 60 && b - a > 1e-15 * (1 + std::abs(b)); ++it) {
                const double m = 0.5 * (a + b);
                const double fm = f(m);
                if ((fA <= 0) == (fm <= 0)) {
                    a = m;
                    fA = fm;
                } else {
                    b = m;
                }
            }
            const double t = 0.5 * (a + b);
            if (!(t > tMin && t < tMax))
                return std::nullopt;
            const Vec3 p = o + t * d;
            if (!inside(p.x(), p.y()))
                return std::nullopt;
            SurfaceHit hit;
            hit.t = t;
            hit.x = p.x();
            hit.y = p.y();
            hit.point = toWorld(Vec3(p.x(), p.y(), field_.at(p.x(), p.y())));
            hit.normal = normalAt(p.x(), p.y());
            return hit;
        }
        ta = tb;
        fa = fb;
    }
    return std::nullopt;
}

std::optional<SurfaceHit> OpticalSurface::intersectMesh(const Vec3& o, const Vec3& d, double tMin, double tMax) const
{
    if (nodes_.empty())
        return std::nullopt;
    std::optional<SurfaceHit> best;
    double bestT = tMax;
    int stack[128];
    int top = 0;
    stack[top++] = 0;
    while (top > 0) {
        const Node& n = nodes_[stack[--top]];
        double t0 = tMin, t1 = bestT;
        if (!clipBox(o, d, n.lo, n.hi, t0, t1))
            continue;
        if (n.left < 0) {
            for (int k = n.first; k < n.first + n.count; ++k) {
                const auto& v = tri_[order_[k]];
                const Vec3 e1 = v[1] - v[0], e2 = v[2] - v[0];
                const Vec3 p = d.cross(e2);
                const double det = e1.dot(p);
                if (std::abs(det) < 1e-300)
                    continue;
                const double inv = 1.0 / det;
                const Vec3 s = o - v[0];
                const double u = s.dot(p) * inv;
                if (u < 0 || u > 1)
                    continue;
                const Vec3 q = s.cross(e1);
                const double w = d.dot(q) * inv;
                if (w < 0 || u + w > 1)
                    continue;
                const double t = e2.dot(q) * inv;
                if (t > tMin && t < bestT) {
                    bestT = t;
                    SurfaceHit h;
                    h.t = t;
                    h.point = o + t * d;
                    h.normal = e1.cross(e2).normalized();
                    h.x = u;
                    h.y = w;
                    h.triangle = order_[k];
                    best = h;
                }
            }
        } else if (top + 2 <= 128) {
            stack[top++] = n.left;
            stack[top++] = n.right;
        }
    }
    return best;
}

std::vector<double> OpticalSurface::triangleAreas() const
{
    std::vector<double> a;
    for (const auto& v : tri_)
        a.push_back(0.5 * (v[1] - v[0]).cross(v[2] - v[0]).norm());
    return a;
}

double OpticalSurface::area() const
{
    if (shape_ == SurfaceShape::Plane && profiled_) {
        constexpr int n = 4096;  // midpoint rule across x
        double a = 0;
        for (int i = 0; i < n; ++i) {
            const double x = -0.5 * width_ + width_ * (i + 0.5) / n;
            a += std::clamp(profileHigh(x), -0.5 * height_, 0.5 * height_) - std::clamp(profileLow(x), -0.5 * height_, 0.5 * height_);
        }
        return a * width_ / n;
    }
    if (shape_ == SurfaceShape::Plane)
        return aperture_ == "disc" ? kPi * 0.25 * width_ * width_ : width_ * height_;
    if (shape_ == SurfaceShape::Mesh) {
        double a = 0;
        for (const auto& v : tri_)
            a += 0.5 * (v[1] - v[0]).cross(v[2] - v[0]).norm();
        return a;
    }
    const TriangleMesh m = tessellate(129);
    double a = 0;
    for (std::size_t t = 0; t < m.triangleCount(); ++t) {
        const Eigen::Vector3f& p0 = m.positions[m.indices[3 * t]];
        const Eigen::Vector3f& p1 = m.positions[m.indices[3 * t + 1]];
        const Eigen::Vector3f& p2 = m.positions[m.indices[3 * t + 2]];
        a += 0.5 * (p1 - p0).cast<double>().cross((p2 - p0).cast<double>()).norm();
    }
    return a;
}

TriangleMesh OpticalSurface::tessellate(int resolution) const
{
    TriangleMesh m;
    if (shape_ == SurfaceShape::Mesh) {
        for (const auto& v : tri_) {
            const Vec3 n = (v[1] - v[0]).cross(v[2] - v[0]).normalized();
            const auto a = m.addVertex(v[0], n), b = m.addVertex(v[1], n), c = m.addVertex(v[2], n);
            m.addTriangle(a, b, c);
        }
        return m;
    }
    const int n = std::max(resolution, 2);
    auto point = [&](double x, double y) {
        double z = 0;
        if (shape_ == SurfaceShape::HeightField)
            z = field_.at(x, y);
        else if (shape_ == SurfaceShape::Sphere)
            z = radius_ - (radius_ > 0 ? 1 : -1) * std::sqrt(std::max(radius_ * radius_ - x * x - y * y, 0.0));
        return Vec3(x, y, z);
    };
    std::vector<std::uint32_t> idx(std::size_t(n) * n);
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
            double x, y;
            if (aperture_ == "disc") {
                // A polar grid: rings (j) by segments (i), the last segment closing the ring.
                const double r = 0.5 * width_ * j / (n - 1), phi = 2 * kPi * i / (n - 1);
                x = r * std::cos(phi);
                y = r * std::sin(phi);
            } else {
                x = -0.5 * width_ + width_ * i / (n - 1);
                y = -0.5 * height_ + height_ * j / (n - 1);
                if (profiled_) {
                    const double lo = profileLow(x), hi = profileHigh(x);
                    y = lo + (hi - lo) * j / (n - 1);
                }
            }
            idx[std::size_t(j) * n + i] = m.addVertex(toWorld(point(x, y)), normalAt(x, y));
        }
    for (int j = 0; j + 1 < n; ++j)
        for (int i = 0; i + 1 < n; ++i) {
            const auto a = idx[std::size_t(j) * n + i], b = idx[std::size_t(j) * n + i + 1];
            const auto c = idx[std::size_t(j + 1) * n + i + 1], e = idx[std::size_t(j + 1) * n + i];
            m.addTriangle(a, b, c);
            m.addTriangle(a, c, e);
        }
    return m;
}

// --- JSON -------------------------------------------------------------------------------------

json OpticalSurface::toJson() const
{
    json j = {{"shape", toString(shape_)}};
    if (shape_ == SurfaceShape::Mesh) {
        json pos = json::array(), tri = json::array();
        for (std::size_t t = 0; t < tri_.size(); ++t) {
            for (const Vec3& p : tri_[t])
                pos.push_back(arr(p));
            tri.push_back({3 * t, 3 * t + 1, 3 * t + 2});
        }
        j["positions"] = pos;
        j["triangles"] = tri;
        return j;
    }
    j["center"] = arr(center_);
    j["normal"] = arr(axes_.col(2));
    j["up"] = arr(axes_.col(1));
    j["aperture"] = aperture_;
    j["width"] = width_;
    j["height"] = height_;
    if (shape_ == SurfaceShape::Sphere)
        j["radius"] = radius_;
    if (profiled_) {
        auto row = [](const HeightField& f) { return std::vector<double>(f.z.begin(), f.z.begin() + f.nx); };
        j["profile"] = {row(profileFirst_), row(profileSecond_)};
    }
    if (shape_ == SurfaceShape::HeightField) {
        j["nx"] = field_.nx;
        j["ny"] = field_.ny;
        j["heights"] = field_.z;
    }
    return j;
}

Result<OpticalSurface> OpticalSurface::fromJson(const json& j)
{
    using R = Result<OpticalSurface>;
    if (!j.is_object())
        return R::failure("a surface is an object");
    const std::string shape = j.value("shape", std::string("plane"));
    if (shape == "mesh") {
        TriangleMesh m;
        const json pos = j.value("positions", json::array()), tri = j.value("triangles", json::array());
        std::vector<Vec3> p;
        for (const json& e : pos) {
            if (!e.is_array() || e.size() != 3)
                return R::failure("a mesh position is [x, y, z]");
            p.push_back(Vec3(e[0].get<double>(), e[1].get<double>(), e[2].get<double>()));
        }
        for (const json& t : tri) {
            if (!t.is_array() || t.size() != 3)
                return R::failure("a mesh triangle is [i, j, k]");
            std::array<std::size_t, 3> k{t[0].get<std::size_t>(), t[1].get<std::size_t>(), t[2].get<std::size_t>()};
            for (std::size_t i : k)
                if (i >= p.size())
                    return R::failure("a mesh triangle names a position that does not exist");
            // Keep the given winding: add each triangle's own vertices.
            const Vec3 n = (p[k[1]] - p[k[0]]).cross(p[k[2]] - p[k[0]]);
            if (n.norm() == 0)
                continue;
            const auto a = m.addVertex(p[k[0]], n.normalized()), b = m.addVertex(p[k[1]], n.normalized()),
                       c = m.addVertex(p[k[2]], n.normalized());
            m.addTriangle(a, b, c);
        }
        if (m.empty())
            return R::failure("a mesh surface needs triangles");
        return mesh(m, Mat4::Identity());
    }
    const Vec3 center = vec(j, "center", Vec3::Zero()), normal = vec(j, "normal", Vec3::UnitZ()), up = vec(j, "up", Vec3::UnitY());
    if (!center.allFinite() || !normal.allFinite() || !up.allFinite() || normal.norm() < 1e-12)
        return R::failure("a surface needs a finite centre, a non-zero normal and an up vector");
    const std::string aperture = j.value("aperture", std::string(shape == "sphere" ? "disc" : "rectangle"));
    if (aperture != "rectangle" && aperture != "disc")
        return R::failure("a surface's aperture is a rectangle or a disc");
    const double width = j.value("width", 0.1), height = j.value("height", width);
    if (!(width > 0) || !(height > 0))
        return R::failure("a surface needs a positive width and height");
    if (shape == "plane") {
        OpticalSurface s = plane(center, normal, up, width, height, aperture);
        if (j.contains("profile")) {
            const json& pr = j["profile"];
            if (aperture != "rectangle" || !pr.is_array() || pr.size() != 2 || !pr[0].is_array() || !pr[1].is_array() ||
                pr[0].size() < 2 || pr[1].size() < 2)
                return R::failure("a plane's profile is two arrays of at least two heights, on a rectangle");
            std::vector<double> curves[2];
            for (int c = 0; c < 2; ++c)
                for (const json& e : pr[c]) {
                    if (!e.is_number() || !std::isfinite(e.get<double>()))
                        return R::failure("a plane's profile heights must be finite numbers");
                    curves[c].push_back(e.get<double>());
                }
            s.setProfile(curves[0], curves[1]);
        }
        return s;
    }
    if (shape == "sphere") {
        const double r = j.value("radius", 0.0);
        if (r == 0.0 || !std::isfinite(r))
            return R::failure("a spherical surface needs a non-zero radius");
        if (0.5 * std::max(width, height) > std::abs(r))
            return R::failure("a spherical surface's aperture is wider than its sphere");
        return sphere(center, normal, up, r, width, height, aperture);
    }
    if (shape == "height-field") {
        HeightField f;
        f.nx = j.value("nx", 2);
        f.ny = j.value("ny", 2);
        f.width = width;
        f.height = height;
        if (f.nx < 2 || f.ny < 2)
            return R::failure("a height field needs at least 2 x 2 nodes");
        f.z = j.value("heights", std::vector<double>());
        if (f.z.empty())
            f.z.assign(std::size_t(f.nx) * f.ny, 0.0);
        if (f.z.size() != std::size_t(f.nx) * f.ny)
            return R::failure("a height field's heights must number nx * ny");
        for (double z : f.z)
            if (!std::isfinite(z))
                return R::failure("a height field's heights must be finite");
        return heightField(center, normal, up, std::move(f));
    }
    return R::failure("unknown surface shape '" + shape + "' (plane, sphere, height-field, mesh)");
}

}  // namespace resonant::optics
