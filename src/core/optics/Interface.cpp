#include "optics/Interface.h"

#include <algorithm>
#include <cmath>

namespace resonant::optics {

Vec3 reflect(const Vec3& d, const Vec3& n)
{
    return (d - 2.0 * d.dot(n) * n).normalized();
}

std::optional<Vec3> refract(const Vec3& d, const Vec3& n, double n1, double n2)
{
    Vec3 normal = n;
    double c = -d.dot(normal);
    if (c < 0) {  // the normal must face the incident ray
        normal = -normal;
        c = -c;
    }
    const double eta = n1 / n2;
    const double sin2t = eta * eta * std::max(0.0, 1.0 - c * c);
    if (sin2t > 1.0)
        return std::nullopt;
    const double cosT = std::sqrt(1.0 - sin2t);
    return (eta * d + (eta * c - cosT) * normal).normalized();
}

FresnelResult fresnel(double cosIncidence, double n1, std::complex<double> n2)
{
    FresnelResult r;
    const double ci = std::clamp(std::abs(cosIncidence), 0.0, 1.0);
    const double sin2i = 1.0 - ci * ci;
    if (n2.imag() == 0.0) {
        const double eta = n1 / n2.real();
        const double sin2t = eta * eta * sin2i;
        if (sin2t >= 1.0) {
            r.rs = r.rp = r.reflectance = 1.0;
            r.totalInternalReflection = true;
            return r;
        }
    }
    const std::complex<double> one(1.0, 0.0), m1(n1, 0.0);
    const std::complex<double> ratio = m1 / n2;
    const std::complex<double> cosT = std::sqrt(one - ratio * ratio * sin2i);
    const std::complex<double> rs = (m1 * ci - n2 * cosT) / (m1 * ci + n2 * cosT);
    const std::complex<double> rp = (n2 * ci - m1 * cosT) / (n2 * ci + m1 * cosT);
    r.rs = std::norm(rs);
    r.rp = std::norm(rp);
    r.reflectance = std::clamp(0.5 * (r.rs + r.rp), 0.0, 1.0);
    return r;
}

std::optional<double> criticalAngle(double n1, double n2)
{
    if (n2 >= n1)
        return std::nullopt;
    return std::asin(n2 / n1);
}

double brewsterAngle(double n1, double n2)
{
    return std::atan2(n2, n1);
}

}  // namespace resonant::optics
