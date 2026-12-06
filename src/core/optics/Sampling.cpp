#include "optics/Sampling.h"

#include <algorithm>
#include <cmath>

namespace resonant::optics {

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr std::uint32_t kPrimes[] = {2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37};
}  // namespace

std::uint64_t mix64(std::uint64_t x)
{
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

double hashUniform(std::uint64_t seed, std::uint64_t index, std::uint32_t dimension)
{
    const std::uint64_t h = mix64(mix64(seed ^ 0xA0761D6478BD642Full) ^ mix64(index) ^ (std::uint64_t(dimension) * 0xE7037ED1A0B428DBull));
    return double(h >> 11) * (1.0 / 9007199254740992.0);  // 53 bits
}

double radicalInverse(std::uint64_t index, std::uint32_t base)
{
    const double inverse = 1.0 / base;
    double factor = inverse, value = 0.0;
    while (index > 0) {
        value += double(index % base) * factor;
        index /= base;
        factor *= inverse;
    }
    return value;
}

double haltonUniform(std::uint64_t seed, std::uint64_t index, std::uint32_t dimension)
{
    const std::uint32_t base = kPrimes[dimension % 12];
    // Index + 1: the sequence's first point (0) would put every first ray on an edge.
    const double offset = hashUniform(seed, 0xFFFFFFFFull, dimension);
    double v = radicalInverse(index + 1, base) + offset;
    v -= std::floor(v);
    return std::min(v, std::nextafter(1.0, 0.0));
}

void orthonormalBasis(const Vec3& axis, Vec3& u, Vec3& v)
{
    const Vec3 helper = std::abs(axis.x()) < 0.9 ? Vec3::UnitX() : Vec3::UnitY();
    u = axis.cross(helper).normalized();
    v = axis.cross(u);
}

Vec3 uniformCone(const Vec3& axis, double halfAngle, double u1, double u2)
{
    const double cosMax = std::cos(halfAngle);
    const double cosT = 1.0 - u1 * (1.0 - cosMax);
    const double sinT = std::sqrt(std::max(0.0, 1.0 - cosT * cosT));
    const double phi = 2.0 * kPi * u2;
    Vec3 a, b;
    orthonormalBasis(axis, a, b);
    return (axis * cosT + a * (sinT * std::cos(phi)) + b * (sinT * std::sin(phi))).normalized();
}

Vec3 cosinePowerCone(const Vec3& axis, double m, double halfAngle, double u1, double u2)
{
    // pdf(theta) ~ cos^m(theta) sin(theta): the cumulative in c = cos(theta) is
    // (1 - c^{m+1}) / (1 - cmin^{m+1}); invert it.
    const double cosMax = std::cos(std::min(halfAngle, kPi / 2));
    const double e = m + 1.0;
    const double cosT = std::pow(1.0 - u1 * (1.0 - std::pow(std::max(cosMax, 0.0), e)), 1.0 / e);
    const double sinT = std::sqrt(std::max(0.0, 1.0 - cosT * cosT));
    const double phi = 2.0 * kPi * u2;
    Vec3 a, b;
    orthonormalBasis(axis, a, b);
    return (axis * cosT + a * (sinT * std::cos(phi)) + b * (sinT * std::sin(phi))).normalized();
}

void uniformDisc(double u1, double u2, double& x, double& y)
{
    const double a = 2.0 * u1 - 1.0, b = 2.0 * u2 - 1.0;
    if (a == 0.0 && b == 0.0) {
        x = y = 0.0;
        return;
    }
    double r, phi;
    if (std::abs(a) > std::abs(b)) {
        r = a;
        phi = (kPi / 4) * (b / a);
    } else {
        r = b;
        phi = (kPi / 2) - (kPi / 4) * (a / b);
    }
    x = r * std::cos(phi);
    y = r * std::sin(phi);
}

void standardNormalPair(double u1, double u2, double& z1, double& z2)
{
    const double r = std::sqrt(-2.0 * std::log(std::max(u1, 1e-300)));
    z1 = r * std::cos(2.0 * kPi * u2);
    z2 = r * std::sin(2.0 * kPi * u2);
}

}  // namespace resonant::optics
