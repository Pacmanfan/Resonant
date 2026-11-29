#include "metastructure/UnitCell.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <set>

namespace resonant::metastructure {

namespace {
constexpr double kPi = std::numbers::pi;
using json = nlohmann::json;

json vecJson(const Vec3& v)
{
    return json::array({v.x(), v.y(), v.z()});
}

bool readVec(const json& v, Vec3& out)
{
    if (!v.is_array() || v.size() != 3 || !v[0].is_number() || !v[1].is_number() || !v[2].is_number())
        return false;
    out = Vec3(v[0].get<double>(), v[1].get<double>(), v[2].get<double>());
    return true;
}

// Distance between the lattice planes normal to reciprocal vector `axis`: the cell's width in that direction.
double planeSpacing(const Lattice& l, int axis)
{
    const double b = l.reciprocal()[static_cast<size_t>(axis)].norm();
    return b > 0.0 ? 2.0 * kPi / b : 0.0;
}

double shortestSpacing(const Lattice& l)
{
    double s = planeSpacing(l, 0);
    for (int i = 1; i < l.dimensions; ++i)
        s = std::min(s, planeSpacing(l, i));
    return s;
}

int defaultSamples(const Lattice& l, int requested)
{
    if (requested > 0)
        return requested;
    return l.dimensions == 1 ? 4000 : l.dimensions == 2 ? 400 : 60;
}

// Half-extent of a shape along a unit direction (its support function), for wall and image checks.
double halfExtent(const Shape& s, const Vec3& n)
{
    switch (s.kind) {
    case ShapeKind::Circle:
    case ShapeKind::Annulus:
        return s.radius;
    case ShapeKind::Rectangle: {
        const Eigen::AngleAxisd r(s.rotation, Vec3::UnitZ());
        return std::abs(n.dot(r * Vec3::UnitX())) * s.halfSize.x() + std::abs(n.dot(r * Vec3::UnitY())) * s.halfSize.y() +
               std::abs(n.dot(Vec3::UnitZ())) * s.halfSize.z();
    }
    case ShapeKind::Ellipse: {
        const Eigen::AngleAxisd r(s.rotation, Vec3::UnitZ());
        const double x = n.dot(r * Vec3::UnitX()) * s.halfSize.x(), y = n.dot(r * Vec3::UnitY()) * s.halfSize.y(),
                     z = n.dot(Vec3::UnitZ()) * s.halfSize.z();
        return std::sqrt(x * x + y * y + z * z);
    }
    case ShapeKind::Polygon: {
        double e = 0.0;
        for (const Vec3& v : s.vertices)
            e = std::max(e, std::abs(n.dot(v)));
        return e;
    }
    case ShapeKind::Slab:
        return 0.0;
    }
    return 0.0;
}

template <typename F>
void forEachSample(const Lattice& l, int n, F&& f)
{
    const int n1 = n, n2 = l.dimensions > 1 ? n : 1, n3 = l.dimensions > 2 ? n : 1;
    for (int k = 0; k < n3; ++k)
        for (int j = 0; j < n2; ++j)
            for (int i = 0; i < n1; ++i)
                f(Vec3((i + 0.5) / n1, l.dimensions > 1 ? (j + 0.5) / n2 : 0.0, l.dimensions > 2 ? (k + 0.5) / n3 : 0.0));
}

const std::map<std::string, std::vector<std::string>, std::less<>>& resonatorParameters()
{
    static const std::map<std::string, std::vector<std::string>, std::less<>> m{
        {"mass-spring", {"mass", "stiffness"}},
        {"helmholtz", {"cavityVolume", "neckArea", "neckLength"}},
        {"membrane", {"mass", "stiffness", "area"}},
        {"side-branch", {"length", "area"}}};
    return m;
}
}  // namespace

std::string_view toString(ShapeKind kind)
{
    switch (kind) {
    case ShapeKind::Circle: return "circle";
    case ShapeKind::Rectangle: return "rectangle";
    case ShapeKind::Ellipse: return "ellipse";
    case ShapeKind::Polygon: return "polygon";
    case ShapeKind::Slab: return "slab";
    case ShapeKind::Annulus: return "annulus";
    }
    return "circle";
}

Result<ShapeKind> shapeKindFromString(std::string_view text)
{
    for (ShapeKind k : {ShapeKind::Circle, ShapeKind::Rectangle, ShapeKind::Ellipse, ShapeKind::Polygon, ShapeKind::Slab, ShapeKind::Annulus})
        if (toString(k) == text)
            return k;
    return Result<ShapeKind>::failure("unknown shape '" + std::string(text) + "' (circle, rectangle, ellipse, polygon, slab, annulus)");
}

std::string_view toString(RegionRole role)
{
    switch (role) {
    case RegionRole::Inclusion: return "inclusion";
    case RegionRole::Void: return "void";
    case RegionRole::Channel: return "channel";
    case RegionRole::Cavity: return "cavity";
    case RegionRole::Layer: return "layer";
    case RegionRole::Wall: return "wall";
    case RegionRole::Resonator: return "resonator";
    }
    return "inclusion";
}

Result<RegionRole> regionRoleFromString(std::string_view text)
{
    for (RegionRole r : {RegionRole::Inclusion, RegionRole::Void, RegionRole::Channel, RegionRole::Cavity, RegionRole::Layer, RegionRole::Wall,
                         RegionRole::Resonator})
        if (toString(r) == text)
            return r;
    return Result<RegionRole>::failure("unknown region role '" + std::string(text) +
                                       "' (inclusion, void, channel, cavity, layer, wall, resonator)");
}

bool Shape::contains(const Vec3& point, const Lattice& lattice) const
{
    if (kind == ShapeKind::Slab) {
        double f = lattice.fractional(point)[axis];
        f -= std::floor(f);
        return from <= to ? (f >= from && f < to) : (f >= from || f < to);  // from > to: the layer wraps around the cell
    }
    const auto inside = [&](const Vec3& d0) {
        const Vec3 d = Eigen::AngleAxisd(-rotation, Vec3::UnitZ()) * d0;
        switch (kind) {
        case ShapeKind::Circle:
            return d.squaredNorm() <= radius * radius;
        case ShapeKind::Rectangle:
            return std::abs(d.x()) <= halfSize.x() && (lattice.dimensions < 2 || std::abs(d.y()) <= halfSize.y()) &&
                   (lattice.dimensions < 3 || std::abs(d.z()) <= halfSize.z());
        case ShapeKind::Ellipse: {
            double q = d.x() * d.x() / (halfSize.x() * halfSize.x());
            if (lattice.dimensions > 1)
                q += d.y() * d.y() / (halfSize.y() * halfSize.y());
            if (lattice.dimensions > 2)
                q += d.z() * d.z() / (halfSize.z() * halfSize.z());
            return q <= 1.0;
        }
        case ShapeKind::Polygon: {
            bool in = false;
            for (size_t i = 0, j = vertices.size() - 1; i < vertices.size(); j = i++) {
                const Vec3 &a = vertices[i], &b = vertices[j];
                if ((a.y() > d.y()) != (b.y() > d.y()) && d.x() < (b.x() - a.x()) * (d.y() - a.y()) / (b.y() - a.y()) + a.x())
                    in = !in;
            }
            return in;
        }
        case ShapeKind::Annulus: {
            const double r2 = d.x() * d.x() + d.y() * d.y();
            if (r2 > radius * radius || r2 < innerRadius * innerRadius)
                return false;
            if (openingAngle > 0.0) {
                // `d` is already turned back by the rotation; the gap direction is given in the shape's own frame.
                const double a = std::remainder(std::atan2(d.y(), d.x()) - openingDirection, 2.0 * kPi);
                if (std::abs(a) < 0.5 * openingAngle)
                    return false;
            }
            return true;
        }
        case ShapeKind::Slab:
            return false;
        }
        return false;
    };
    // The shape and its periodic images in the neighbouring cells.
    const int r1 = 1, r2 = lattice.dimensions > 1 ? 1 : 0, r3 = lattice.dimensions > 2 ? 1 : 0;
    for (int k = -r3; k <= r3; ++k)
        for (int j = -r2; j <= r2; ++j)
            for (int i = -r1; i <= r1; ++i)
                if (inside(point - centre - i * lattice.vectors[0] - j * lattice.vectors[1] - k * lattice.vectors[2]))
                    return true;
    return false;
}

double Shape::measure(const Lattice& lattice) const
{
    const int d = lattice.dimensions;
    switch (kind) {
    case ShapeKind::Circle:
        return d == 1 ? 2.0 * radius : d == 2 ? kPi * radius * radius : 4.0 / 3.0 * kPi * radius * radius * radius;
    case ShapeKind::Rectangle:
        return d == 1 ? 2.0 * halfSize.x() : d == 2 ? 4.0 * halfSize.x() * halfSize.y() : 8.0 * halfSize.x() * halfSize.y() * halfSize.z();
    case ShapeKind::Ellipse:
        return d == 1 ? 2.0 * halfSize.x() : d == 2 ? kPi * halfSize.x() * halfSize.y() : 4.0 / 3.0 * kPi * halfSize.x() * halfSize.y() * halfSize.z();
    case ShapeKind::Polygon: {
        double a = 0.0;
        for (size_t i = 0, j = vertices.size() - 1; i < vertices.size(); j = i++)
            a += vertices[j].x() * vertices[i].y() - vertices[i].x() * vertices[j].y();
        return 0.5 * std::abs(a);
    }
    case ShapeKind::Slab: {
        const double f = from <= to ? to - from : 1.0 - from + to;
        return f * lattice.cellMeasure();
    }
    case ShapeKind::Annulus:
        return (kPi - 0.5 * openingAngle) * (radius * radius - innerRadius * innerRadius);
    }
    return 0.0;
}

double Shape::smallestFeature(const Lattice& lattice) const
{
    const int d = lattice.dimensions;
    switch (kind) {
    case ShapeKind::Circle:
        return 2.0 * radius;
    case ShapeKind::Rectangle:
    case ShapeKind::Ellipse: {
        double s = 2.0 * halfSize.x();
        if (d > 1)
            s = std::min(s, 2.0 * halfSize.y());
        if (d > 2)
            s = std::min(s, 2.0 * halfSize.z());
        return s;
    }
    case ShapeKind::Polygon: {
        double s = std::numeric_limits<double>::infinity();
        for (size_t i = 0, j = vertices.size() - 1; i < vertices.size(); j = i++)
            s = std::min(s, (vertices[i] - vertices[j]).norm());
        return std::isfinite(s) ? s : 0.0;
    }
    case ShapeKind::Slab:
        return (from <= to ? to - from : 1.0 - from + to) * planeSpacing(lattice, axis);
    case ShapeKind::Annulus: {
        double s = radius - innerRadius;
        if (openingAngle > 0.0)
            s = std::min(s, 2.0 * innerRadius * std::sin(0.5 * std::min(openingAngle, kPi)));
        return s;
    }
    }
    return 0.0;
}

const CellRegion* UnitCell::regionAt(const Vec3& point) const
{
    Vec3 p = lattice.position(lattice.wrap(lattice.fractional(point)));
    if (orientation != 0.0) {
        Vec3 half = Vec3::Zero();
        for (int i = 0; i < lattice.dimensions; ++i)
            half[i] = 0.5;
        const Vec3 c = lattice.position(half);
        p = c + Eigen::AngleAxisd(-orientation, Vec3::UnitZ()) * (p - c);
    }
    for (auto it = regions.rbegin(); it != regions.rend(); ++it)
        if (it->shape.contains(p, lattice))
            return &*it;
    return nullptr;
}

const CellRegion* UnitCell::region(std::string_view rid) const
{
    for (const CellRegion& r : regions)
        if (r.id == rid)
            return &r;
    return nullptr;
}

CellRegion* UnitCell::region(std::string_view rid)
{
    for (CellRegion& r : regions)
        if (r.id == rid)
            return &r;
    return nullptr;
}

const EmbeddedResonator* UnitCell::resonator(std::string_view rid) const
{
    for (const EmbeddedResonator& r : resonators)
        if (r.id == rid)
            return &r;
    return nullptr;
}

double UnitCell::fillFraction(std::string_view regionId, int samplesPerAxis) const
{
    // One region that fits the cell without meeting its own image: the exact measure.
    if (regions.size() == 1 && samplesPerAxis <= 0) {
        const Shape& s = regions[0].shape;
        bool fits = s.measure(lattice) <= lattice.cellMeasure();
        if (s.kind != ShapeKind::Slab)
            for (int i = 0; i < lattice.dimensions && fits; ++i)
                fits = 2.0 * halfExtent(s, lattice.reciprocal()[static_cast<size_t>(i)].normalized()) <= planeSpacing(lattice, i);
        if (fits) {
            const double f = s.measure(lattice) / lattice.cellMeasure();
            return regionId.empty() ? 1.0 - f : (regions[0].id == regionId ? f : 0.0);
        }
    }
    const int n = defaultSamples(lattice, samplesPerAxis);
    size_t hit = 0, total = 0;
    forEachSample(lattice, n, [&](const Vec3& f) {
        const CellRegion* r = regionAt(lattice.position(f));
        ++total;
        if (regionId.empty() ? r == nullptr : (r && r->id == regionId))
            ++hit;
    });
    return total ? static_cast<double>(hit) / static_cast<double>(total) : 0.0;
}

double UnitCell::voidFraction(int samplesPerAxis) const
{
    const auto isVoid = [](const CellRegion& r) { return r.role == RegionRole::Void || (r.materialId.empty() && r.treatment == "material"); };
    if (regions.size() == 1 && samplesPerAxis <= 0)
        return isVoid(regions[0]) ? fillFraction(regions[0].id) : 0.0;
    const int n = defaultSamples(lattice, samplesPerAxis);
    size_t hit = 0, total = 0;
    forEachSample(lattice, n, [&](const Vec3& f) {
        const CellRegion* r = regionAt(lattice.position(f));
        ++total;
        if (r && isVoid(*r))
            ++hit;
    });
    return total ? static_cast<double>(hit) / static_cast<double>(total) : 0.0;
}

std::vector<std::string> UnitCell::parameterKeys() const
{
    std::vector<std::string> keys{"lattice.a"};
    if (lattice.dimensions > 1)
        keys.push_back("lattice.b");
    keys.push_back("orientation");
    keys.push_back("thickness");
    for (const CellRegion& r : regions) {
        const std::string p = "region/" + r.id + "/";
        switch (r.shape.kind) {
        case ShapeKind::Circle: keys.push_back(p + "radius"); break;
        case ShapeKind::Annulus:
            for (const char* k : {"radius", "innerRadius", "openingAngle", "rotation"})
                keys.push_back(p + k);
            break;
        case ShapeKind::Rectangle:
        case ShapeKind::Ellipse:
            for (const char* k : {"width", "height", "rotation"})
                keys.push_back(p + k);
            break;
        case ShapeKind::Polygon: keys.push_back(p + "rotation"); break;
        case ShapeKind::Slab:
            keys.push_back(p + "from");
            keys.push_back(p + "to");
            break;
        }
        if (r.shape.kind != ShapeKind::Slab)
            for (const char* k : {"x", "y", "z"})
                keys.push_back(p + k);
    }
    for (const EmbeddedResonator& r : resonators)
        for (const auto& [k, v] : r.parameters)
            keys.push_back("resonator/" + r.id + "/" + k);
    for (const CellInterface& i : interfaces)
        for (const auto& [k, v] : i.parameters)
            keys.push_back("interface/" + i.id + "/" + k);
    return keys;
}

namespace {
// Splits "kind/id/name" into its three parts; false when it is not of that form.
bool splitKey(std::string_view key, std::string_view& kind, std::string_view& id, std::string_view& name)
{
    const size_t a = key.find('/');
    if (a == std::string_view::npos)
        return false;
    const size_t b = key.rfind('/');
    if (b == a)
        return false;
    kind = key.substr(0, a);
    id = key.substr(a + 1, b - a - 1);
    name = key.substr(b + 1);
    return !id.empty() && !name.empty();
}

double* shapeField(Shape& s, std::string_view name, double& scale)
{
    scale = 1.0;
    if (name == "radius") return &s.radius;
    if (name == "innerRadius") return &s.innerRadius;
    if (name == "openingAngle") return &s.openingAngle;
    if (name == "rotation") return &s.rotation;
    if (name == "from") return &s.from;
    if (name == "to") return &s.to;
    if (name == "x") return &s.centre.x();
    if (name == "y") return &s.centre.y();
    if (name == "z") return &s.centre.z();
    if (name == "width") { scale = 2.0; return &s.halfSize.x(); }
    if (name == "height") { scale = 2.0; return &s.halfSize.y(); }
    return nullptr;
}
}  // namespace

Result<double> UnitCell::parameter(std::string_view key) const
{
    using R = Result<double>;
    if (key == "lattice.a") return lattice.vectors[0].norm();
    if (key == "lattice.b" && lattice.dimensions > 1) return lattice.vectors[1].norm();
    if (key == "orientation") return orientation;
    if (key == "thickness") return thickness;
    std::string_view kind, rid, name;
    if (splitKey(key, kind, rid, name)) {
        if (kind == "region") {
            if (const CellRegion* r = region(rid)) {
                double scale = 1.0;
                Shape copy = r->shape;
                if (const double* f = shapeField(copy, name, scale))
                    return *f * scale;
            }
        } else if (kind == "resonator") {
            if (const EmbeddedResonator* r = resonator(rid))
                if (auto it = r->parameters.find(std::string(name)); it != r->parameters.end())
                    return it->second;
        } else if (kind == "interface") {
            for (const CellInterface& i : interfaces)
                if (i.id == rid)
                    if (auto it = i.parameters.find(std::string(name)); it != i.parameters.end())
                        return it->second;
        }
    }
    return R::failure("the unit cell has no parameter '" + std::string(key) + "'");
}

Status UnitCell::setParameter(std::string_view key, double value)
{
    if (!std::isfinite(value))
        return Status::failure("parameter '" + std::string(key) + "' needs a finite value");
    if (key == "lattice.a" || key == "lattice.b") {
        const int i = key == "lattice.a" ? 0 : 1;
        if (i >= lattice.dimensions)
            return Status::failure("the lattice has no second translation");
        if (!(value > 0.0))
            return Status::failure("a lattice length must be positive");
        const double old = lattice.vectors[static_cast<size_t>(i)].norm();
        // The named two-dimensional kinds with equal lengths keep their shape: both translations scale.
        const bool together = lattice.kind == LatticeKind::Square || lattice.kind == LatticeKind::Triangular ||
                              lattice.kind == LatticeKind::Hexagonal || lattice.kind == LatticeKind::Cubic;
        const double s = value / old;
        if (together)
            for (int j = 0; j < lattice.dimensions; ++j)
                lattice.vectors[static_cast<size_t>(j)] *= s;
        else
            lattice.vectors[static_cast<size_t>(i)] *= s;
        // Region centres keep their fractional position; their sizes are their own parameters.
        for (CellRegion& r : regions)
            if (r.shape.kind != ShapeKind::Slab) {
                Lattice before = lattice;
                if (together)
                    for (int j = 0; j < lattice.dimensions; ++j)
                        before.vectors[static_cast<size_t>(j)] /= s;
                else
                    before.vectors[static_cast<size_t>(i)] /= s;
                r.shape.centre = lattice.position(before.fractional(r.shape.centre));
            }
        for (EmbeddedResonator& r : resonators) {
            Lattice before = lattice;
            if (together)
                for (int j = 0; j < lattice.dimensions; ++j)
                    before.vectors[static_cast<size_t>(j)] /= s;
            else
                before.vectors[static_cast<size_t>(i)] /= s;
            r.position = lattice.position(before.fractional(r.position));
        }
        return Status::success();
    }
    if (key == "orientation") {
        orientation = value;
        return Status::success();
    }
    if (key == "thickness") {
        if (value < 0.0)
            return Status::failure("the thickness cannot be negative");
        thickness = value;
        return Status::success();
    }
    std::string_view kind, rid, name;
    if (splitKey(key, kind, rid, name)) {
        if (kind == "region") {
            if (CellRegion* r = region(rid)) {
                double scale = 1.0;
                if (double* f = shapeField(r->shape, name, scale)) {
                    const bool length = name == "radius" || name == "innerRadius" || name == "width" || name == "height";
                    if (length && value < 0.0)
                        return Status::failure("'" + std::string(key) + "' cannot be negative");
                    *f = value / scale;
                    return Status::success();
                }
            }
        } else if (kind == "resonator") {
            for (EmbeddedResonator& r : resonators)
                if (r.id == rid)
                    if (auto it = r.parameters.find(std::string(name)); it != r.parameters.end()) {
                        it->second = value;
                        return Status::success();
                    }
        } else if (kind == "interface") {
            for (CellInterface& i : interfaces)
                if (i.id == rid)
                    if (auto it = i.parameters.find(std::string(name)); it != i.parameters.end()) {
                        it->second = value;
                        return Status::success();
                    }
        }
    }
    return Status::failure("the unit cell has no parameter '" + std::string(key) + "'");
}

std::string UnitCell::parameterUnit(std::string_view key) const
{
    if (key == "lattice.a" || key == "lattice.b" || key == "thickness")
        return "m";
    if (key == "orientation")
        return "rad";
    std::string_view kind, rid, name;
    if (!splitKey(key, kind, rid, name))
        return "";
    if (kind == "region") {
        if (name == "rotation" || name == "openingAngle")
            return "rad";
        if (name == "from" || name == "to")
            return "1";
        return "m";
    }
    static const std::map<std::string, std::string, std::less<>> units{
        {"mass", "kg"}, {"stiffness", "N/m"}, {"damping", "N s/m"}, {"cavityVolume", "m^3"}, {"neckArea", "m^2"}, {"neckLength", "m"},
        {"area", "m^2"}, {"length", "m"}, {"impedance", "Pa s/m"}, {"lossFactor", "1"}};
    const auto it = units.find(name);
    return it == units.end() ? "" : it->second;
}

std::vector<std::string> UnitCell::symmetries(int samplesPerAxis) const
{
    std::vector<std::string> found;
    if (lattice.dimensions != 2)
        return found;
    const int n = std::max(8, samplesPerAxis);
    const Vec3 c = lattice.position(Vec3(0.5, 0.5, 0.0));
    const auto holds = [&](const Mat3& m) {
        if (!lattice.isTranslation(m * lattice.vectors[0], 1e-9) || !lattice.isTranslation(m * lattice.vectors[1], 1e-9))
            return false;
        size_t mismatch = 0, total = 0;
        forEachSample(lattice, n, [&](const Vec3& f) {
            const Vec3 p = lattice.position(f);
            const CellRegion* a = regionAt(p);
            const CellRegion* b = regionAt(c + m * (p - c));
            ++total;
            // Two regions of the same material and treatment are the same to a wave, whatever their ids.
            const auto what = [](const CellRegion* r) { return r ? r->materialId + "|" + r->treatment : std::string("matrix"); };
            if (what(a) != what(b))
                ++mismatch;
        });
        return mismatch * 100 <= total;  // boundary samples may fall on either side
    };
    Mat3 mx = Mat3::Identity(), my = Mat3::Identity();
    mx(0, 0) = -1.0;
    my(1, 1) = -1.0;
    if (holds(mx)) found.push_back("mirror-x");
    if (holds(my)) found.push_back("mirror-y");
    if (holds(Eigen::AngleAxisd(kPi, Vec3::UnitZ()).toRotationMatrix())) found.push_back("inversion");
    for (int order : {3, 4, 6})
        if (holds(Eigen::AngleAxisd(2.0 * kPi / order, Vec3::UnitZ()).toRotationMatrix()))
            found.push_back("C" + std::to_string(order));
    return found;
}

std::vector<CellIssue> UnitCell::validate() const
{
    std::vector<CellIssue> issues;
    const auto error = [&](std::string code, std::string message) { issues.push_back({"error", std::move(code), std::move(message)}); };
    const auto warning = [&](std::string code, std::string message) { issues.push_back({"warning", std::move(code), std::move(message)}); };
    if (Status s = lattice.validate(); !s.ok()) {
        error("lattice", s.message());
        return issues;
    }
    if (matrixMaterialId.empty())
        warning("matrix.material", "the cell has no background material");
    std::set<std::string> ids;
    for (const CellRegion& r : regions) {
        const std::string where = "region '" + r.id + "'";
        if (r.id.empty() || r.id.find('/') != std::string::npos)
            error("region.id", "a region needs an id without '/'");
        else if (!ids.insert(r.id).second)
            error("region.id", where + " is defined twice");
        if (r.treatment != "material" && r.treatment != "rigid" && r.treatment != "pressure-release")
            error("region.treatment", where + ": treatment must be material, rigid or pressure-release");
        const Shape& s = r.shape;
        bool shapeOk = true;
        switch (s.kind) {
        case ShapeKind::Circle: shapeOk = s.radius > 0.0; break;
        case ShapeKind::Annulus:
            shapeOk = s.radius > 0.0 && s.innerRadius >= 0.0 && s.innerRadius < s.radius && s.openingAngle >= 0.0 && s.openingAngle < 2.0 * kPi;
            break;
        case ShapeKind::Rectangle:
        case ShapeKind::Ellipse:
            shapeOk = s.halfSize.x() > 0.0 && (lattice.dimensions < 2 || s.halfSize.y() > 0.0) && (lattice.dimensions < 3 || s.halfSize.z() > 0.0);
            break;
        case ShapeKind::Polygon: shapeOk = s.vertices.size() >= 3 && s.measure(lattice) > 0.0; break;
        case ShapeKind::Slab:
            shapeOk = s.axis >= 0 && s.axis < lattice.dimensions && s.from >= 0.0 && s.from <= 1.0 && s.to >= 0.0 && s.to <= 1.0 && s.from != s.to;
            break;
        }
        if ((s.kind == ShapeKind::Polygon || s.kind == ShapeKind::Annulus) && lattice.dimensions != 2) {
            error("region.shape", where + ": a " + std::string(toString(s.kind)) + " needs a two-dimensional cell");
            continue;
        }
        if (!shapeOk) {
            error("region.shape", where + ": the " + std::string(toString(s.kind)) + " has no valid size");
            continue;
        }
        if (s.kind != ShapeKind::Slab) {
            for (int i = 0; i < lattice.dimensions; ++i) {
                const Vec3 nrm = lattice.reciprocal()[static_cast<size_t>(i)].normalized();
                const double gap = planeSpacing(lattice, i) - 2.0 * halfExtent(s, nrm);
                if (gap < 0.0) {
                    error("region.image", where + " is wider than the cell along translation " + std::to_string(i + 1) +
                                              ": it would overlap its own periodic image");
                    break;
                }
                if (manufacturing.minimumWall > 0.0 && gap < manufacturing.minimumWall) {
                    error("manufacturing.wall", where + ": " + std::to_string(gap) + " m is left between it and its periodic image, below the " +
                                                    std::to_string(manufacturing.minimumWall) + " m that can be made");
                    break;
                }
            }
        }
        if (manufacturing.minimumFeature > 0.0 && s.smallestFeature(lattice) < manufacturing.minimumFeature)
            error("manufacturing.feature", where + ": its smallest dimension, " + std::to_string(s.smallestFeature(lattice)) +
                                               " m, is below the " + std::to_string(manufacturing.minimumFeature) + " m that can be made");
        if (r.materialId.empty() && r.treatment == "material" && r.role != RegionRole::Void)
            warning("region.material", where + " has no material and is not a void");
    }
    // Overlaps: the later region wins; say so.
    if (regions.size() > 1 && issues.empty()) {
        const int n = lattice.dimensions == 1 ? 400 : lattice.dimensions == 2 ? 60 : 16;
        std::set<std::pair<std::string, std::string>> pairs;
        forEachSample(lattice, n, [&](const Vec3& f) {
            const Vec3 p = lattice.position(f);
            const CellRegion* first = nullptr;
            for (const CellRegion& r : regions)
                if (r.shape.contains(p, lattice)) {
                    if (first)
                        pairs.emplace(first->id, r.id);
                    first = &r;
                }
        });
        for (const auto& [a, b] : pairs)
            warning("region.overlap", "regions '" + a + "' and '" + b + "' overlap; '" + b + "' is used where they do");
    }
    std::set<std::string> rids;
    for (const EmbeddedResonator& r : resonators) {
        const std::string where = "resonator '" + r.id + "'";
        if (r.id.empty() || r.id.find('/') != std::string::npos || !rids.insert(r.id).second)
            error("resonator.id", "a resonator needs a unique id without '/'");
        const auto it = resonatorParameters().find(r.kind);
        if (it == resonatorParameters().end()) {
            error("resonator.kind", where + ": unknown kind '" + r.kind + "' (mass-spring, helmholtz, membrane, side-branch)");
            continue;
        }
        for (const std::string& k : it->second) {
            const auto p = r.parameters.find(k);
            if (p == r.parameters.end() || !(p->second > 0.0))
                error("resonator.parameter", where + " needs a positive '" + k + "'");
        }
    }
    std::set<std::string> iids;
    for (const CellInterface& i : interfaces) {
        if (i.id.empty() || i.id.find('/') != std::string::npos || !iids.insert(i.id).second)
            error("interface.id", "an interface needs a unique id without '/'");
        for (const std::string* side : {&i.regionA, &i.regionB})
            if (!side->empty() && !region(*side))
                error("interface.region", "interface '" + i.id + "' names the unknown region '" + *side + "'");
        if (i.regionA == i.regionB)
            error("interface.region", "interface '" + i.id + "' needs two different sides");
        static const std::set<std::string> conditions{"continuous", "rigid", "impedance", "sliding", "spring"};
        if (!conditions.count(i.condition))
            error("interface.condition", "interface '" + i.id + "': unknown condition '" + i.condition + "'");
    }
    if (thickness < 0.0)
        error("thickness", "the thickness cannot be negative");
    return issues;
}

bool UnitCell::valid() const
{
    for (const CellIssue& i : validate())
        if (i.severity == "error")
            return false;
    return true;
}

json UnitCell::toJson() const
{
    json rs = json::array();
    for (const CellRegion& r : regions) {
        const Shape& s = r.shape;
        json sh{{"kind", std::string(toString(s.kind))}};
        if (s.kind == ShapeKind::Slab) {
            sh["axis"] = s.axis;
            sh["from"] = s.from;
            sh["to"] = s.to;
        } else {
            sh["centre"] = vecJson(s.centre);
            if (s.rotation != 0.0)
                sh["rotation"] = s.rotation;
        }
        if (s.kind == ShapeKind::Circle || s.kind == ShapeKind::Annulus)
            sh["radius"] = s.radius;
        if (s.kind == ShapeKind::Annulus) {
            sh["innerRadius"] = s.innerRadius;
            sh["openingAngle"] = s.openingAngle;
            sh["openingDirection"] = s.openingDirection;
        }
        if (s.kind == ShapeKind::Rectangle || s.kind == ShapeKind::Ellipse)
            sh["halfSize"] = vecJson(s.halfSize);
        if (s.kind == ShapeKind::Polygon) {
            json vs = json::array();
            for (const Vec3& v : s.vertices)
                vs.push_back(vecJson(v));
            sh["vertices"] = vs;
        }
        rs.push_back({{"id", r.id}, {"role", std::string(toString(r.role))}, {"shape", sh}, {"material", r.materialId}, {"treatment", r.treatment}});
    }
    json res = json::array();
    for (const EmbeddedResonator& r : resonators)
        res.push_back({{"id", r.id}, {"kind", r.kind}, {"position", vecJson(r.position)}, {"parameters", r.parameters}});
    json ifs = json::array();
    for (const CellInterface& i : interfaces)
        ifs.push_back({{"id", i.id}, {"regionA", i.regionA}, {"regionB", i.regionB}, {"condition", i.condition}, {"parameters", i.parameters},
                       {"material", i.materialId}});
    return {{"id", id}, {"name", name}, {"lattice", lattice.toJson()}, {"matrixMaterial", matrixMaterialId}, {"regions", rs},
            {"resonators", res}, {"interfaces", ifs}, {"orientation", orientation}, {"thickness", thickness},
            {"manufacturing", {{"minimumFeature", manufacturing.minimumFeature}, {"minimumWall", manufacturing.minimumWall}}}};
}

Result<UnitCell> UnitCell::fromJson(const json& value)
{
    using R = Result<UnitCell>;
    if (!value.is_object() || !value.contains("lattice"))
        return R::failure("a unit cell is an object with a lattice");
    try {
        UnitCell c;
        c.id = value.value("id", std::string());
        c.name = value.value("name", std::string());
        auto l = Lattice::fromJson(value["lattice"]);
        if (!l)
            return R::failure("unit cell: " + l.message());
        c.lattice = l.value();
        c.matrixMaterialId = value.value("matrixMaterial", std::string());
        c.orientation = value.value("orientation", 0.0);
        c.thickness = value.value("thickness", 0.0);
        const json manufacturing = value.value("manufacturing", json::object());
        c.manufacturing.minimumFeature = manufacturing.value("minimumFeature", 0.0);
        c.manufacturing.minimumWall = manufacturing.value("minimumWall", 0.0);
        const json regions = value.value("regions", json::array());
        for (const json& r : regions) {
            CellRegion region;
            region.id = r.value("id", std::string());
            auto role = regionRoleFromString(r.value("role", std::string("inclusion")));
            if (!role)
                return R::failure("region '" + region.id + "': " + role.message());
            region.role = role.value();
            region.materialId = r.value("material", std::string());
            region.treatment = r.value("treatment", std::string("material"));
            const json sh = r.value("shape", json::object());
            auto kind = shapeKindFromString(sh.value("kind", std::string("circle")));
            if (!kind)
                return R::failure("region '" + region.id + "': " + kind.message());
            Shape& s = region.shape;
            s.kind = kind.value();
            if (sh.contains("centre") && !readVec(sh["centre"], s.centre))
                return R::failure("region '" + region.id + "': centre is an array of three numbers");
            if (sh.contains("halfSize") && !readVec(sh["halfSize"], s.halfSize))
                return R::failure("region '" + region.id + "': halfSize is an array of three numbers");
            s.radius = sh.value("radius", 0.0);
            s.innerRadius = sh.value("innerRadius", 0.0);
            s.openingAngle = sh.value("openingAngle", 0.0);
            s.openingDirection = sh.value("openingDirection", 0.0);
            s.rotation = sh.value("rotation", 0.0);
            s.axis = sh.value("axis", 0);
            s.from = sh.value("from", 0.0);
            s.to = sh.value("to", 0.0);
            const json vertices = sh.value("vertices", json::array());
            for (const json& v : vertices) {
                Vec3 p;
                if (!readVec(v, p))
                    return R::failure("region '" + region.id + "': a vertex is an array of three numbers");
                s.vertices.push_back(p);
            }
            c.regions.push_back(std::move(region));
        }
        const json resonators = value.value("resonators", json::array());
        for (const json& r : resonators) {
            EmbeddedResonator e;
            e.id = r.value("id", std::string());
            e.kind = r.value("kind", std::string());
            if (r.contains("position") && !readVec(r["position"], e.position))
                return R::failure("resonator '" + e.id + "': position is an array of three numbers");
            e.parameters = r.value("parameters", std::map<std::string, double>{});
            c.resonators.push_back(std::move(e));
        }
        const json interfaces = value.value("interfaces", json::array());
        for (const json& i : interfaces) {
            CellInterface f;
            f.id = i.value("id", std::string());
            f.regionA = i.value("regionA", std::string());
            f.regionB = i.value("regionB", std::string());
            f.condition = i.value("condition", std::string("continuous"));
            f.parameters = i.value("parameters", std::map<std::string, double>{});
            f.materialId = i.value("material", std::string());
            c.interfaces.push_back(std::move(f));
        }
        return c;
    } catch (const json::exception& e) {
        return R::failure(std::string("unit cell: ") + e.what());
    }
}

UnitCell circularInclusionCell(const Lattice& lattice, double radius, std::string matrixMaterialId, std::string inclusionMaterialId)
{
    UnitCell c;
    c.id = "cell";
    c.name = "Circular inclusion";
    c.lattice = lattice;
    c.matrixMaterialId = std::move(matrixMaterialId);
    int n = 0;
    for (const Vec3& site : lattice.sites()) {
        CellRegion r;
        r.id = lattice.sites().size() == 1 ? "inclusion" : "inclusion" + std::to_string(++n);
        r.role = RegionRole::Inclusion;
        r.shape.kind = ShapeKind::Circle;
        r.shape.centre = lattice.position(site);
        r.shape.radius = radius;
        r.materialId = inclusionMaterialId;
        c.regions.push_back(std::move(r));
    }
    return c;
}

UnitCell layeredCell(double thicknessA, double thicknessB, std::string materialA, std::string materialB)
{
    UnitCell c;
    c.id = "cell";
    c.name = "Two layers";
    c.lattice = Lattice::chain(thicknessA + thicknessB);
    c.matrixMaterialId = std::move(materialA);
    CellRegion r;
    r.id = "layerB";
    r.role = RegionRole::Layer;
    r.shape.kind = ShapeKind::Slab;
    r.shape.axis = 0;
    r.shape.from = thicknessA / (thicknessA + thicknessB);
    r.shape.to = 1.0;
    r.materialId = std::move(materialB);
    c.regions.push_back(std::move(r));
    return c;
}

}  // namespace resonant::metastructure
