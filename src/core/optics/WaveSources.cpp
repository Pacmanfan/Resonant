#include "optics/WaveSources.h"

#include <algorithm>
#include <cmath>

namespace resonant::optics {

namespace {
constexpr double kPi = 3.141592653589793238462643383280;
constexpr double kTwoPi = 2.0 * kPi;

Result<WaveField> emptyField(const WaveGrid& g) {
    return WaveField::zeros(g.nx, g.ny, g.dx, g.dy, g.wavelength, g.index);
}

// The part of [x − h, x + h] inside [lo, hi], as a fraction of 2h.
double overlap(double x, double h, double lo, double hi) {
    return std::max(0.0, std::min(x + h, hi) - std::max(x - h, lo)) / (2.0 * h);
}
}  // namespace

Result<WaveField> planeWave(const WaveGrid& grid, double irradiance, double alpha, double beta) {
    if (!(irradiance >= 0.0)) return Result<WaveField>::failure("the irradiance must not be negative");
    if (alpha * alpha + beta * beta >= 1.0) return Result<WaveField>::failure("a plane wave's direction cosines must satisfy α² + β² < 1");
    auto made = emptyField(grid);
    if (!made) return made;
    WaveField f = made.take();
    const double k = f.wavenumber();
    const double a = std::sqrt(irradiance);
    for (std::size_t j = 0; j < f.ny; ++j)
        for (std::size_t i = 0; i < f.nx; ++i) f.at(i, j) = std::polar(a, k * (alpha * f.x(i) + beta * f.y(j)));
    return f;
}

double gaussianRadius(const GaussianBeam& beam, double lambda, double z) {
    const double zR = kPi * beam.waist * beam.waist / (beam.beamQuality * lambda);
    return beam.waist * std::sqrt(1.0 + (z / zR) * (z / zR));
}

Result<WaveField> gaussianBeam(const WaveGrid& grid, const GaussianBeam& beam) {
    if (!(beam.waist > 0.0) || !(beam.power >= 0.0) || !(beam.beamQuality >= 1.0))
        return Result<WaveField>::failure("a Gaussian beam needs a positive waist, a power and M² ≥ 1");
    auto made = emptyField(grid);
    if (!made) return made;
    WaveField f = made.take();
    const double lambda = f.wavelengthInMedium() * beam.beamQuality;  // the embedded Gaussian's spreading
    const double k = kTwoPi / lambda;
    const double zR = kPi * beam.waist * beam.waist / lambda;
    // The plane lies at z = −waistDistance from the waist.
    const double z = -beam.waistDistance;
    const double w = beam.waist * std::sqrt(1.0 + (z / zR) * (z / zR));
    const double inverseR = z / (z * z + zR * zR);  // 1/R(z), 0 at the waist
    const double gouy = std::atan(z / zR);
    const double amplitude = std::sqrt(2.0 * beam.power / kPi) / w;
    for (std::size_t j = 0; j < f.ny; ++j)
        for (std::size_t i = 0; i < f.nx; ++i) {
            const double x = f.x(i) - beam.centreX, y = f.y(j) - beam.centreY;
            const double r2 = x * x + y * y;
            f.at(i, j) = std::polar(amplitude * std::exp(-r2 / (w * w)), k * r2 * inverseR / 2.0 - gouy);
        }
    return f;
}

double laguerrePolynomial(int p, double a, double x) {
    if (p <= 0) return 1.0;
    double previous = 1.0, current = 1.0 + a - x;
    for (int k = 1; k < p; ++k) {
        const double next = ((2.0 * k + 1.0 + a - x) * current - (k + a) * previous) / (k + 1.0);
        previous = current;
        current = next;
    }
    return current;
}

Result<WaveField> laguerreGaussBeam(const WaveGrid& grid, const LaguerreGaussBeam& beam) {
    if (!(beam.waist > 0.0) || !(beam.power >= 0.0))
        return Result<WaveField>::failure("a Laguerre-Gaussian beam needs a positive waist and a power");
    if (beam.radialIndex < 0 || beam.radialIndex > 20 || std::abs(beam.azimuthalIndex) > 50)
        return Result<WaveField>::failure("a Laguerre-Gaussian beam takes p = 0..20 and |l| ≤ 50");
    auto made = emptyField(grid);
    if (!made) return made;
    WaveField f = made.take();
    const double lambda = f.wavelengthInMedium();
    const double k = kTwoPi / lambda;
    const double zR = kPi * beam.waist * beam.waist / lambda;
    const double z = -beam.waistDistance;  // the plane's position relative to the waist
    const double w = beam.waist * std::sqrt(1.0 + (z / zR) * (z / zR));
    const double inverseR = z / (z * z + zR * zR);
    const int p = beam.radialIndex, l = beam.azimuthalIndex, al = std::abs(l);
    const double gouy = (2.0 * p + al + 1.0) * std::atan(z / zR);
    // √(2 p! / (π (p+|l|)!)) through lgamma, stable for large indices.
    const double norm = std::sqrt(beam.power) *
                        std::exp(0.5 * (std::log(2.0 / kPi) + std::lgamma(p + 1.0) - std::lgamma(p + al + 1.0))) / w;
    for (std::size_t j = 0; j < f.ny; ++j)
        for (std::size_t i = 0; i < f.nx; ++i) {
            const double x = f.x(i) - beam.centreX, y = f.y(j) - beam.centreY;
            const double r2 = x * x + y * y, s = 2.0 * r2 / (w * w);
            const double radial = std::pow(std::sqrt(s), al) * laguerrePolynomial(p, al, s) * std::exp(-r2 / (w * w));
            // (the polynomial changes sign between the rings: the amplitude is real, signed)
            f.at(i, j) = (norm * radial) * std::polar(1.0, l * std::atan2(y, x) + k * r2 * inverseR / 2.0 - gouy);
        }
    return f;
}

void applyAperture(WaveField& f, const Aperture& a) {
    for (std::size_t j = 0; j < f.ny; ++j)
        for (std::size_t i = 0; i < f.nx; ++i) {
            const double x = f.x(i), y = f.y(j);
            double t = 0.0;
            switch (a.shape) {
            case ApertureShape::Disc: {
                int inside = 0;
                for (int p = 0; p < 4; ++p)
                    for (int q = 0; q < 4; ++q) {
                        const double px = x + (p - 1.5) * f.dx / 4.0, py = y + (q - 1.5) * f.dy / 4.0;
                        if (px * px + py * py <= a.width * a.width / 4.0) ++inside;
                    }
                t = inside / 16.0;
                break;
            }
            case ApertureShape::Rectangle:
                t = overlap(x, f.dx / 2.0, -a.width / 2.0, a.width / 2.0) * overlap(y, f.dy / 2.0, -a.height / 2.0, a.height / 2.0);
                break;
            case ApertureShape::Slit:
                t = overlap(x, f.dx / 2.0, -a.width / 2.0, a.width / 2.0);
                break;
            }
            f.at(i, j) *= t;
        }
}

std::vector<SpectralSample> spectralSamples(const Spectrum& spectrum, std::size_t n) {
    std::vector<SpectralSample> out;
    if (spectrum.isDiscrete()) {
        for (const auto& [wavelength, share] : spectrum.discreteLines()) out.push_back({wavelength, share});
        return out;
    }
    n = std::max<std::size_t>(n, 1);
    for (std::size_t k = 0; k < n; ++k)
        out.push_back({spectrum.sample((static_cast<double>(k) + 0.5) / static_cast<double>(n)), 1.0 / static_cast<double>(n)});
    return out;
}

}  // namespace resonant::optics
