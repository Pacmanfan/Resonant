#include "optics/ZonePlate.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace resonant::optics {

namespace {
constexpr double kPi = 3.141592653589793238462643383280;
constexpr double kTwoPi = 2.0 * kPi;

double sinc(double x) { return std::abs(x) < 1e-12 ? 1.0 : std::sin(kPi * x) / (kPi * x); }

int positiveModulo(int a, int n) { return ((a % n) + n) % n; }
}  // namespace

std::string zonePlateTypeId(ZonePlateType type) {
    switch (type) {
    case ZonePlateType::BinaryAmplitude: return "binary-amplitude";
    case ZonePlateType::BinaryPhase: return "binary-phase";
    case ZonePlateType::Multilevel: return "multilevel";
    case ZonePlateType::Kinoform: return "kinoform";
    }
    return "binary-phase";
}

Result<ZonePlateType> zonePlateTypeFromId(const std::string& id) {
    for (ZonePlateType t : {ZonePlateType::BinaryAmplitude, ZonePlateType::BinaryPhase, ZonePlateType::Multilevel,
                            ZonePlateType::Kinoform})
        if (zonePlateTypeId(t) == id) return t;
    return Result<ZonePlateType>::failure("unknown zone plate type '" + id +
                                          "' (binary-amplitude, binary-phase, multilevel, kinoform)");
}

double zoneRadius(int n, double lambda, double f) {
    const double nl = static_cast<double>(n) * lambda;
    return std::sqrt(nl * f + nl * nl / 4.0);
}

int zoneCount(const ZonePlateDesign& d) {
    if (d.zoneCount > 0) return d.zoneCount;
    const double lambda = d.wavelength / d.index;
    const double a = d.aperture / 2.0;
    // Path difference at the rim in half wavelengths.
    return std::max(1, static_cast<int>(std::floor((std::sqrt(a * a + d.focalLength * d.focalLength) - d.focalLength) /
                                                   (lambda / 2.0))));
}

std::vector<double> zoneRadii(const ZonePlateDesign& d) {
    std::vector<double> r;
    const int n = zoneCount(d);
    for (int k = 1; k <= n; ++k) r.push_back(zoneRadius(k, d.wavelength / d.index, d.focalLength));
    return r;
}

double apertureDiameter(const ZonePlateDesign& d) {
    if (d.zoneCount > 0) return 2.0 * zoneRadius(d.zoneCount, d.wavelength / d.index, d.focalLength);
    return d.aperture;
}

double outermostZoneWidth(const ZonePlateDesign& d) {
    const int n = zoneCount(d);
    const double lambda = d.wavelength / d.index;
    return zoneRadius(n, lambda, d.focalLength) - (n > 1 ? zoneRadius(n - 1, lambda, d.focalLength) : 0.0);
}

std::vector<ZonePlateFocus> zonePlateFoci(const ZonePlateDesign& d, int maxOrder) {
    std::vector<ZonePlateFocus> out;
    for (int m = -maxOrder; m <= maxOrder; ++m) {
        double eta = 0.0;
        switch (d.type) {
        case ZonePlateType::BinaryAmplitude:
            eta = m == 0 ? 0.25 : (std::abs(m) % 2 == 1 ? 1.0 / (m * m * kPi * kPi) : 0.0);
            break;
        case ZonePlateType::BinaryPhase:
            eta = m == 0 ? 0.0 : (std::abs(m) % 2 == 1 ? 4.0 / (m * m * kPi * kPi) : 0.0);
            break;
        case ZonePlateType::Multilevel: {
            const int n = std::max(2, d.levels);
            eta = positiveModulo(m - 1, n) == 0 ? std::pow(sinc(static_cast<double>(m) / n), 2.0) : 0.0;
            break;
        }
        case ZonePlateType::Kinoform:
            eta = m == 1 ? 1.0 : 0.0;
            break;
        }
        if (eta <= 0.0) continue;
        ZonePlateFocus focus;
        focus.order = m;
        focus.focalLength = m == 0 ? HUGE_VAL : d.focalLength / m;
        focus.efficiency = eta;
        out.push_back(focus);
    }
    return out;
}

std::complex<double> zonePlateTransmission(const ZonePlateDesign& d, double r) {
    const double aperture = apertureDiameter(d);
    if (r > aperture / 2.0) return 0.0;
    const double lambda = d.wavelength / d.index;
    // The path difference to the focus, in radians: p = (2π/λ)(√(r² + f²) − f).
    const double p = kTwoPi / lambda * (std::hypot(r, d.focalLength) - d.focalLength);
    const int zone = static_cast<int>(std::floor(p / kPi));
    switch (d.type) {
    case ZonePlateType::BinaryAmplitude: return zone % 2 == 0 ? 1.0 : 0.0;
    case ZonePlateType::BinaryPhase: return zone % 2 == 0 ? std::complex<double>(1.0) : std::complex<double>(-1.0);
    case ZonePlateType::Multilevel: {
        const int n = std::max(2, d.levels);
        const double wrapped = std::fmod(p, kTwoPi);
        const int level = std::min(n - 1, static_cast<int>(std::floor(wrapped / kTwoPi * n)));
        return std::polar(1.0, -kTwoPi * level / n);
    }
    case ZonePlateType::Kinoform: return std::polar(1.0, -std::fmod(p, kTwoPi));
    }
    return 0.0;
}

Result<WaveField> zonePlateField(const ZonePlateDesign& d, std::size_t n, double dx) {
    if (!(d.wavelength > 0.0) || !(d.focalLength > 0.0) || !(d.index > 0.0))
        return Result<WaveField>::failure("a zone plate needs a positive wavelength, focal length and index");
    if (d.zoneCount <= 0 && !(d.aperture > 0.0))
        return Result<WaveField>::failure("a zone plate needs an aperture or a zone count");
    const double aperture = apertureDiameter(d);
    char text[300];
    if (aperture > static_cast<double>(n) * dx) {
        std::snprintf(text, sizeof text, "the %.4g mm aperture does not fit the %.4g mm grid", aperture * 1e3,
                      static_cast<double>(n) * dx * 1e3);
        return Result<WaveField>::failure(text);
    }
    const double width = outermostZoneWidth(d);
    const double needed = (d.type == ZonePlateType::BinaryAmplitude || d.type == ZonePlateType::BinaryPhase)
                              ? 2.0
                              : std::max(2.0, static_cast<double>(d.type == ZonePlateType::Kinoform ? 4 : d.levels) / 2.0);
    if (width < needed * dx) {
        std::snprintf(text, sizeof text,
                      "the outermost zone is %.3g µm wide, fewer than %.0f samples of %.3g µm: sample at %.3g µm or "
                      "finer, or use fewer zones",
                      width * 1e6, needed, dx * 1e6, width / needed * 1e6);
        return Result<WaveField>::failure(text);
    }
    auto made = WaveField::zeros(n, n, dx, dx, d.wavelength, d.index);
    if (!made) return made;
    WaveField f = made.take();
    for (std::size_t j = 0; j < n; ++j)
        for (std::size_t i = 0; i < n; ++i) {
            const double x = f.x(i), y = f.y(j);
            if (std::hypot(x, y) > aperture / 2.0 + dx) continue;
            std::complex<double> sum(0.0, 0.0);
            for (int a = 0; a < 4; ++a)
                for (int b = 0; b < 4; ++b)
                    sum += zonePlateTransmission(d, std::hypot(x + (a - 1.5) * dx / 4.0, y + (b - 1.5) * dx / 4.0));
            f.at(i, j) = sum / 16.0;
        }
    return f;
}

}  // namespace resonant::optics
