#include "metastructure/WaveLattice.h"

#include <cmath>
#include <numbers>

namespace resonant::metastructure {

namespace {
constexpr double kPi = std::numbers::pi;

nlohmann::json vecJson(const Vec3& v)
{
    return nlohmann::json::array({v.x(), v.y(), v.z()});
}
}  // namespace

std::string_view toString(LatticeKind kind)
{
    switch (kind) {
    case LatticeKind::Chain: return "chain";
    case LatticeKind::Square: return "square";
    case LatticeKind::Rectangular: return "rectangular";
    case LatticeKind::Triangular: return "triangular";
    case LatticeKind::Hexagonal: return "hexagonal";
    case LatticeKind::Cubic: return "cubic";
    case LatticeKind::Custom: return "custom";
    }
    return "custom";
}

Result<LatticeKind> latticeKindFromString(std::string_view text)
{
    for (LatticeKind k : {LatticeKind::Chain, LatticeKind::Square, LatticeKind::Rectangular, LatticeKind::Triangular, LatticeKind::Hexagonal,
                          LatticeKind::Cubic, LatticeKind::Custom})
        if (toString(k) == text)
            return k;
    return Result<LatticeKind>::failure("unknown lattice kind '" + std::string(text) +
                                        "' (chain, square, rectangular, triangular, hexagonal, cubic, custom)");
}

Lattice Lattice::chain(double a)
{
    Lattice l;
    l.kind = LatticeKind::Chain;
    l.dimensions = 1;
    l.vectors = {Vec3(a, 0, 0), Vec3(0, 1, 0), Vec3(0, 0, 1)};
    return l;
}

Lattice Lattice::square(double a)
{
    Lattice l;
    l.kind = LatticeKind::Square;
    l.dimensions = 2;
    l.vectors = {Vec3(a, 0, 0), Vec3(0, a, 0), Vec3(0, 0, 1)};
    return l;
}

Lattice Lattice::rectangular(double a, double b)
{
    Lattice l = square(a);
    l.kind = LatticeKind::Rectangular;
    l.vectors[1] = Vec3(0, b, 0);
    return l;
}

Lattice Lattice::triangular(double a)
{
    Lattice l = square(a);
    l.kind = LatticeKind::Triangular;
    l.vectors[1] = Vec3(0.5 * a, 0.5 * std::sqrt(3.0) * a, 0);
    return l;
}

Lattice Lattice::hexagonal(double a)
{
    Lattice l = triangular(a);
    l.kind = LatticeKind::Hexagonal;
    return l;
}

Lattice Lattice::cubic(double a)
{
    Lattice l;
    l.kind = LatticeKind::Cubic;
    l.dimensions = 3;
    l.vectors = {Vec3(a, 0, 0), Vec3(0, a, 0), Vec3(0, 0, a)};
    return l;
}

Result<Lattice> Lattice::custom(const std::vector<Vec3>& translations)
{
    using R = Result<Lattice>;
    if (translations.empty() || translations.size() > 3)
        return R::failure("a lattice needs one, two or three translation vectors");
    Lattice l;
    l.kind = LatticeKind::Custom;
    l.dimensions = static_cast<int>(translations.size());
    for (size_t i = 0; i < translations.size(); ++i)
        l.vectors[i] = translations[i];
    // Complete the basis with unit vectors normal to the translations.
    if (l.dimensions == 1) {
        const Vec3 a = l.vectors[0].normalized();
        Vec3 n = std::abs(a.z()) < 0.9 ? Vec3(0, 0, 1) : Vec3(1, 0, 0);
        l.vectors[1] = (n - n.dot(a) * a).normalized();
        l.vectors[2] = a.cross(l.vectors[1]).normalized();
    } else if (l.dimensions == 2) {
        const Vec3 n = l.vectors[0].cross(l.vectors[1]);
        if (n.norm() > 0.0)
            l.vectors[2] = n.normalized();
    }
    if (Status s = l.validate(); !s.ok())
        return R::failure(s.message());
    return l;
}

Status Lattice::validate() const
{
    if (dimensions < 1 || dimensions > 3)
        return Status::failure("a lattice has one, two or three dimensions");
    double shortest = 0.0, longest = 0.0;
    for (int i = 0; i < dimensions; ++i) {
        const double n = vectors[static_cast<size_t>(i)].norm();
        if (!std::isfinite(n) || !(n > 0.0))
            return Status::failure("lattice vector " + std::to_string(i + 1) + " must have a positive, finite length");
        shortest = i == 0 ? n : std::min(shortest, n);
        longest = std::max(longest, n);
    }
    Mat3 m;
    for (int i = 0; i < 3; ++i)
        m.col(i) = vectors[static_cast<size_t>(i)];
    double scale = 1.0;
    for (int i = 0; i < 3; ++i)
        scale *= vectors[static_cast<size_t>(i)].norm();
    if (!(std::abs(m.determinant()) > 1e-9 * scale))
        return Status::failure("the lattice vectors are linearly dependent");
    if (kind == LatticeKind::Chain && dimensions != 1)
        return Status::failure("a chain is a one-dimensional lattice");
    if ((kind == LatticeKind::Square || kind == LatticeKind::Rectangular || kind == LatticeKind::Triangular || kind == LatticeKind::Hexagonal) &&
        dimensions != 2)
        return Status::failure("a " + std::string(toString(kind)) + " lattice is two-dimensional");
    if (kind == LatticeKind::Cubic && dimensions != 3)
        return Status::failure("a cubic lattice is three-dimensional");
    const auto angleBetween = [&](int i, int j) {
        return std::acos(std::clamp(vectors[static_cast<size_t>(i)].normalized().dot(vectors[static_cast<size_t>(j)].normalized()), -1.0, 1.0));
    };
    const double tol = 1e-9;
    if (kind == LatticeKind::Square || kind == LatticeKind::Rectangular) {
        if (std::abs(angleBetween(0, 1) - 0.5 * kPi) > 1e-9)
            return Status::failure("the vectors of a " + std::string(toString(kind)) + " lattice are perpendicular");
        if (kind == LatticeKind::Square && std::abs(vectors[0].norm() - vectors[1].norm()) > tol * longest)
            return Status::failure("the vectors of a square lattice have equal lengths");
    }
    if (kind == LatticeKind::Triangular || kind == LatticeKind::Hexagonal) {
        if (std::abs(angleBetween(0, 1) - kPi / 3.0) > 1e-9 || std::abs(vectors[0].norm() - vectors[1].norm()) > tol * longest)
            return Status::failure("the vectors of a " + std::string(toString(kind)) + " lattice have equal lengths and enclose 60 degrees");
    }
    (void)shortest;
    return Status::success();
}

double Lattice::cellMeasure() const
{
    if (dimensions == 1)
        return vectors[0].norm();
    if (dimensions == 2)
        return vectors[0].cross(vectors[1]).norm();
    return std::abs(vectors[0].dot(vectors[1].cross(vectors[2])));
}

std::array<Vec3, 3> Lattice::reciprocal() const
{
    Mat3 a;
    for (int i = 0; i < 3; ++i)
        a.col(i) = vectors[static_cast<size_t>(i)];
    // Rows of 2 pi A^-1 satisfy b_i . a_j = 2 pi delta_ij. The completing unit
    // vectors are normal to the translations, so the reciprocal vectors of the
    // translations lie in their span.
    const Mat3 inv = 2.0 * kPi * a.inverse();
    std::array<Vec3, 3> b;
    for (int i = 0; i < 3; ++i)
        b[static_cast<size_t>(i)] = i < dimensions ? Vec3(inv.row(i).transpose()) : Vec3(Vec3::Zero());
    return b;
}

Vec3 Lattice::position(const Vec3& f) const
{
    return f.x() * vectors[0] + f.y() * vectors[1] + f.z() * vectors[2];
}

Vec3 Lattice::fractional(const Vec3& p) const
{
    Mat3 a;
    for (int i = 0; i < 3; ++i)
        a.col(i) = vectors[static_cast<size_t>(i)];
    return a.inverse() * p;
}

Vec3 Lattice::wrap(const Vec3& f) const
{
    Vec3 w = f;
    for (int i = 0; i < dimensions; ++i) {
        w[i] = f[i] - std::floor(f[i]);
        if (w[i] >= 1.0)
            w[i] = 0.0;
    }
    return w;
}

Lattice Lattice::rotated(double angle) const
{
    Lattice l = *this;
    const Eigen::AngleAxisd r(angle, Vec3::UnitZ());
    for (Vec3& v : l.vectors)
        v = r * v;
    if (std::abs(std::remainder(angle, 2.0 * kPi)) > 1e-12 && kind != LatticeKind::Custom && kind != LatticeKind::Cubic)
        l.kind = LatticeKind::Custom;  // the named kinds fix the orientation of a1
    return l;
}

Lattice Lattice::scaled(double s1, double s2, double s3) const
{
    Lattice l = *this;
    l.vectors[0] *= s1;
    if (dimensions > 1)
        l.vectors[1] *= s2;
    if (dimensions > 2)
        l.vectors[2] *= s3;
    const bool uniform = (dimensions == 1) || (dimensions == 2 && s1 == s2) || (dimensions == 3 && s1 == s2 && s2 == s3);
    if (!uniform) {
        if (kind == LatticeKind::Square)
            l.kind = LatticeKind::Rectangular;
        else if (kind != LatticeKind::Rectangular && kind != LatticeKind::Chain)
            l.kind = LatticeKind::Custom;
    }
    return l;
}

std::vector<Vec3> Lattice::sites() const
{
    if (kind == LatticeKind::Hexagonal)
        return {Vec3(1.0 / 3.0, 1.0 / 3.0, 0.0), Vec3(2.0 / 3.0, 2.0 / 3.0, 0.0)};
    Vec3 c = Vec3::Zero();
    for (int i = 0; i < dimensions; ++i)
        c[i] = 0.5;
    return {c};
}

bool Lattice::isTranslation(const Vec3& d, double tolerance) const
{
    const Vec3 f = fractional(d);
    double shortest = vectors[0].norm();
    for (int i = 1; i < dimensions; ++i)
        shortest = std::min(shortest, vectors[static_cast<size_t>(i)].norm());
    Vec3 nearest = f;
    for (int i = 0; i < dimensions; ++i)
        nearest[i] = std::round(f[i]);
    for (int i = dimensions; i < 3; ++i)
        nearest[i] = 0.0;
    return (position(f) - position(nearest)).norm() <= tolerance * std::max(1.0, shortest) + 1e-9 * shortest;
}

std::vector<int> Lattice::rotationOrders() const
{
    std::vector<int> orders;
    if (dimensions != 2 || std::abs(vectors[0].z()) > 1e-12 * vectors[0].norm() || std::abs(vectors[1].z()) > 1e-12 * vectors[1].norm())
        return orders;
    for (int n : {2, 3, 4, 6}) {
        const Eigen::AngleAxisd r(2.0 * kPi / n, Vec3::UnitZ());
        if (isTranslation(r * vectors[0]) && isTranslation(r * vectors[1]))
            orders.push_back(n);
    }
    return orders;
}

nlohmann::json Lattice::toJson() const
{
    nlohmann::json v = nlohmann::json::array();
    for (int i = 0; i < dimensions; ++i)
        v.push_back(vecJson(vectors[static_cast<size_t>(i)]));
    return {{"kind", std::string(toString(kind))}, {"dimensions", dimensions}, {"vectors", v}};
}

Result<Lattice> Lattice::fromJson(const nlohmann::json& value)
{
    using R = Result<Lattice>;
    if (!value.is_object())
        return R::failure("a lattice is an object with kind and vectors (or a, b)");
    auto kind = latticeKindFromString(value.value("kind", std::string("square")));
    if (!kind)
        return R::failure(kind.message());
    Lattice l;
    if (value.contains("vectors")) {
        const nlohmann::json& vs = value["vectors"];
        if (!vs.is_array() || vs.empty() || vs.size() > 3)
            return R::failure("lattice vectors: one to three arrays of three numbers");
        std::vector<Vec3> t;
        for (const nlohmann::json& v : vs) {
            if (!v.is_array() || v.size() != 3 || !v[0].is_number() || !v[1].is_number() || !v[2].is_number())
                return R::failure("a lattice vector is an array of three numbers (m)");
            t.emplace_back(v[0].get<double>(), v[1].get<double>(), v[2].get<double>());
        }
        auto c = custom(t);
        if (!c)
            return R::failure(c.message());
        l = c.value();
        l.kind = kind.value();
    } else {
        const double a = value.value("a", 0.0), b = value.value("b", a);
        switch (kind.value()) {
        case LatticeKind::Chain: l = chain(a); break;
        case LatticeKind::Square: l = square(a); break;
        case LatticeKind::Rectangular: l = rectangular(a, b); break;
        case LatticeKind::Triangular: l = triangular(a); break;
        case LatticeKind::Hexagonal: l = hexagonal(a); break;
        case LatticeKind::Cubic: l = cubic(a); break;
        case LatticeKind::Custom: return R::failure("a custom lattice needs its vectors");
        }
    }
    if (Status s = l.validate(); !s.ok())
        return R::failure(s.message());
    return l;
}

bool operator==(const Lattice& a, const Lattice& b)
{
    if (a.kind != b.kind || a.dimensions != b.dimensions)
        return false;
    for (int i = 0; i < a.dimensions; ++i)
        if (!a.vectors[static_cast<size_t>(i)].isApprox(b.vectors[static_cast<size_t>(i)], 1e-12))
            return false;
    return true;
}

}  // namespace resonant::metastructure
