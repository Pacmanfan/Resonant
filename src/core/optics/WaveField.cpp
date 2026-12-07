#include "optics/WaveField.h"

#include <algorithm>
#include <cmath>

namespace resonant::optics {

namespace {
constexpr double kTwoPi = 6.283185307179586476925286766559;
}

Result<WaveField> WaveField::zeros(std::size_t nx, std::size_t ny, double dx, double dy, double wavelength,
                                   double index) {
    if (nx == 0 || ny == 0) return Result<WaveField>::failure("a field needs at least one sample in each direction");
    if (!(dx > 0.0) || !(dy > 0.0)) return Result<WaveField>::failure("a field's pitch must be positive");
    if (!(wavelength > 0.0)) return Result<WaveField>::failure("a field's wavelength must be positive");
    if (!(index > 0.0)) return Result<WaveField>::failure("the medium's refractive index must be positive");
    WaveField f;
    f.nx = nx;
    f.ny = ny;
    f.dx = dx;
    f.dy = dy;
    f.wavelength = wavelength;
    f.index = index;
    f.u.assign(nx * ny, Amplitude(0.0, 0.0));
    return f;
}

double WaveField::x(std::size_t i) const {
    return centreX + (static_cast<double>(i) - static_cast<double>(nx / 2)) * dx;
}

double WaveField::y(std::size_t j) const {
    return centreY + (static_cast<double>(j) - static_cast<double>(ny / 2)) * dy;
}

double WaveField::wavenumber() const { return kTwoPi * index / wavelength; }

double WaveField::power() const {
    double sum = 0.0;
    for (const Amplitude& a : u) sum += std::norm(a);
    return sum * dx * dy;
}

double WaveField::peakIrradiance() const {
    double peak = 0.0;
    for (const Amplitude& a : u) peak = std::max(peak, std::norm(a));
    return peak;
}

std::vector<double> WaveField::irradiance() const {
    std::vector<double> out(u.size());
    for (std::size_t k = 0; k < u.size(); ++k) out[k] = std::norm(u[k]);
    return out;
}

std::vector<double> WaveField::phase() const {
    std::vector<double> out(u.size());
    for (std::size_t k = 0; k < u.size(); ++k) out[k] = u[k] == Amplitude(0.0, 0.0) ? 0.0 : std::arg(u[k]);
    return out;
}

Result<WaveField> WaveField::padded(std::size_t nx2, std::size_t ny2) const {
    if (nx2 < nx || ny2 < ny) return Result<WaveField>::failure("padding cannot make a field smaller");
    WaveField out = *this;
    out.nx = nx2;
    out.ny = ny2;
    out.u.assign(nx2 * ny2, Amplitude(0.0, 0.0));
    // The centre sample (nx/2) goes to the new centre sample (nx2/2), so positions are kept.
    const std::size_t ox = nx2 / 2 - nx / 2, oy = ny2 / 2 - ny / 2;
    for (std::size_t j = 0; j < ny; ++j)
        std::copy(u.begin() + static_cast<std::ptrdiff_t>(j * nx), u.begin() + static_cast<std::ptrdiff_t>((j + 1) * nx),
                  out.u.begin() + static_cast<std::ptrdiff_t>((j + oy) * nx2 + ox));
    return out;
}

Result<WaveField> WaveField::cropped(std::size_t nx2, std::size_t ny2, double* removed) const {
    if (nx2 > nx || ny2 > ny || nx2 == 0 || ny2 == 0)
        return Result<WaveField>::failure("cropping needs a smaller, non-empty grid");
    WaveField out = *this;
    out.nx = nx2;
    out.ny = ny2;
    out.u.assign(nx2 * ny2, Amplitude(0.0, 0.0));
    const std::size_t ox = nx / 2 - nx2 / 2, oy = ny / 2 - ny2 / 2;
    for (std::size_t j = 0; j < ny2; ++j)
        for (std::size_t i = 0; i < nx2; ++i) out.u[i + nx2 * j] = u[(i + ox) + nx * (j + oy)];
    if (removed) *removed = power() - out.power();
    return out;
}

void WaveField::support(double fraction, double& halfWidthX, double& halfWidthY) const {
    // Marginal power profiles, grown symmetrically about the centre until they hold 1 − fraction.
    std::vector<double> px(nx, 0.0), py(ny, 0.0);
    double total = 0.0;
    for (std::size_t j = 0; j < ny; ++j)
        for (std::size_t i = 0; i < nx; ++i) {
            const double p = std::norm(u[i + nx * j]);
            px[i] += p;
            py[j] += p;
            total += p;
        }
    const auto grow = [&](const std::vector<double>& profile, std::size_t n, double pitch) {
        if (total <= 0.0) return 0.0;
        const std::size_t c = n / 2;
        for (std::size_t r = 0; r <= n; ++r) {
            double inside = 0.0;
            const std::size_t lo = c >= r ? c - r : 0, hi = std::min(n - 1, c + r);
            for (std::size_t k = lo; k <= hi; ++k) inside += profile[k];
            if (inside >= (1.0 - fraction) * total) return (static_cast<double>(r) + 0.5) * pitch;
        }
        return static_cast<double>(n) * pitch / 2.0;
    };
    halfWidthX = grow(px, nx, dx);
    halfWidthY = grow(py, ny, dy);
}

}  // namespace resonant::optics
