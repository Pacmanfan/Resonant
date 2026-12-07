#include "optics/WaveFieldAnalysis.h"

#include <algorithm>
#include <cmath>

namespace resonant::optics {

namespace {
constexpr double kPi = 3.141592653589793238462643383280;
constexpr double kTwoPi = 2.0 * kPi;

double wrapped(double d) {
    d = std::fmod(d + kPi, kTwoPi);
    if (d < 0.0) d += kTwoPi;
    return d - kPi;
}
}  // namespace

Amplitude sampleField(const WaveField& f, double x, double y) {
    if (f.nx < 2 || f.ny < 2) return {};
    const double fi = (x - f.centreX) / f.dx + static_cast<double>(f.nx / 2);
    const double fj = (y - f.centreY) / f.dy + static_cast<double>(f.ny / 2);
    if (fi < 0.0 || fj < 0.0 || fi > static_cast<double>(f.nx - 1) || fj > static_cast<double>(f.ny - 1)) return {};
    const std::size_t i0 = std::min(static_cast<std::size_t>(fi), f.nx - 2), j0 = std::min(static_cast<std::size_t>(fj), f.ny - 2);
    const double a = fi - static_cast<double>(i0), b = fj - static_cast<double>(j0);
    return (1 - a) * (1 - b) * f.at(i0, j0) + a * (1 - b) * f.at(i0 + 1, j0) + (1 - a) * b * f.at(i0, j0 + 1) +
           a * b * f.at(i0 + 1, j0 + 1);
}

Result<PhaseWinding> phaseWinding(const WaveField& f, double cx, double cy, double radius, std::size_t points) {
    using R = Result<PhaseWinding>;
    if (f.u.size() != f.nx * f.ny || f.nx < 2 || f.ny < 2) return R::failure("the field's samples do not match its grid");
    if (!(radius > 0.0) || points < 8) return R::failure("the circle needs a radius and at least 8 points");
    // Enough points that no step exceeds half a sample (the winding counts every vortex inside).
    const double pitch = std::min(f.dx, f.dy);
    points = std::max(points, static_cast<std::size_t>(std::ceil(kTwoPi * radius / (0.5 * pitch))));
    PhaseWinding w;
    w.radius = radius;
    w.points = points;
    std::vector<Amplitude> u(points);
    double mean = 0.0;
    for (std::size_t k = 0; k < points; ++k) {
        const double a = kTwoPi * static_cast<double>(k) / static_cast<double>(points);
        u[k] = sampleField(f, cx + radius * std::cos(a), cy + radius * std::sin(a));
        mean += std::abs(u[k]);
    }
    mean /= static_cast<double>(points);
    if (!(mean > 0.0)) return R::failure("the field vanishes on the circle: no phase to follow");
    double weakest = 1e300, total = 0.0;
    w.angle.resize(points + 1);
    w.phase.resize(points + 1);
    w.phase[0] = 0.0;
    w.angle[0] = 0.0;
    for (std::size_t k = 0; k < points; ++k) {
        weakest = std::min(weakest, std::abs(u[k]));
        const double step = wrapped(std::arg(u[(k + 1) % points]) - std::arg(u[k]));
        total += step;
        w.angle[k + 1] = kTwoPi * static_cast<double>(k + 1) / static_cast<double>(points);
        w.phase[k + 1] = total;
    }
    w.weakest = weakest / mean;
    w.winding = total / kTwoPi;
    w.charge = static_cast<int>(std::lround(w.winding));
    return w;
}

Result<RadialProfile> radialProfile(const WaveField& f, double cx, double cy, double maxRadius, std::size_t bins) {
    using R = Result<RadialProfile>;
    if (f.u.size() != f.nx * f.ny || f.nx < 2 || f.ny < 2) return R::failure("the field's samples do not match its grid");
    if (!(maxRadius > 0.0) || bins < 4) return R::failure("the profile needs a radius and at least 4 rings");
    RadialProfile p;
    std::vector<double> sum(bins, 0.0);
    std::vector<std::size_t> count(bins, 0);
    const double width = maxRadius / static_cast<double>(bins);
    for (std::size_t j = 0; j < f.ny; ++j)
        for (std::size_t i = 0; i < f.nx; ++i) {
            const double r = std::hypot(f.x(i) - cx, f.y(j) - cy);
            const std::size_t b = static_cast<std::size_t>(r / width);
            if (b >= bins) continue;
            sum[b] += std::norm(f.at(i, j));
            ++count[b];
        }
    p.radius.resize(bins);
    p.irradiance.resize(bins);
    std::size_t best = 0;
    for (std::size_t b = 0; b < bins; ++b) {
        p.radius[b] = (static_cast<double>(b) + 0.5) * width;
        if (count[b]) {
            p.irradiance[b] = sum[b] / static_cast<double>(count[b]);
        } else {
            // A ring narrower than the grid holds no sample: the field interpolated on its circle.
            double ring = 0.0;
            for (int k = 0; k < 32; ++k) {
                const double a = kTwoPi * k / 32.0;
                ring += std::norm(sampleField(f, cx + p.radius[b] * std::cos(a), cy + p.radius[b] * std::sin(a)));
            }
            p.irradiance[b] = ring / 32.0;
            count[b] = 1;
        }
        if (p.irradiance[b] > p.irradiance[best]) best = b;
    }
    p.peakRadius = p.radius[best];
    p.peakIrradiance = p.irradiance[best];
    if (best > 0 && best + 1 < bins && count[best - 1] && count[best + 1]) {
        const double a = p.irradiance[best - 1], b = p.irradiance[best], c = p.irradiance[best + 1];
        const double d = a - 2.0 * b + c;
        if (d < 0.0) p.peakRadius += 0.5 * (a - c) / d * width;
    }
    p.centreIrradiance = std::norm(sampleField(f, cx, cy));
    return p;
}

double AzimuthalSpectrum::share(int m) const {
    for (std::size_t k = 0; k < charge.size(); ++k)
        if (charge[k] == m) return total > 0.0 ? power[k] / total : 0.0;
    return 0.0;
}

Result<AzimuthalSpectrum> azimuthalSpectrum(const WaveField& f, double cx, double cy, double maxRadius, std::size_t rings,
                                            std::size_t angles) {
    using R = Result<AzimuthalSpectrum>;
    if (f.u.size() != f.nx * f.ny || f.nx < 2 || f.ny < 2) return R::failure("the field's samples do not match its grid");
    if (!(maxRadius > 0.0) || rings < 2 || angles < 8 || angles % 2) return R::failure("the spectrum needs a radius, 2 rings and an even number of angles");
    AzimuthalSpectrum s;
    const long half = static_cast<long>(angles / 2);
    for (long m = -half; m < half; ++m) s.charge.push_back(static_cast<int>(m));
    s.power.assign(angles, 0.0);
    // The twiddles e^{−imθ_k}, with m − (−half) as the row.
    std::vector<Amplitude> twiddle(angles * angles);
    for (std::size_t q = 0; q < angles; ++q)
        for (std::size_t k = 0; k < angles; ++k)
            twiddle[q * angles + k] = std::polar(1.0, -static_cast<double>(static_cast<long>(q) - half) * kTwoPi * static_cast<double>(k) /
                                                          static_cast<double>(angles));
    const double width = maxRadius / static_cast<double>(rings);
    std::vector<Amplitude> u(angles);
    for (std::size_t b = 0; b < rings; ++b) {
        const double r = (static_cast<double>(b) + 0.5) * width;
        for (std::size_t k = 0; k < angles; ++k) {
            const double a = kTwoPi * static_cast<double>(k) / static_cast<double>(angles);
            u[k] = sampleField(f, cx + r * std::cos(a), cy + r * std::sin(a));
        }
        for (std::size_t q = 0; q < angles; ++q) {
            Amplitude c(0.0, 0.0);
            for (std::size_t k = 0; k < angles; ++k) c += u[k] * twiddle[q * angles + k];
            c /= static_cast<double>(angles);
            s.power[q] += kTwoPi * r * width * std::norm(c);
        }
    }
    for (double p : s.power) s.total += p;
    return s;
}

void irradianceCentroid(const WaveField& f, double& x, double& y) {
    double sum = 0.0, sx = 0.0, sy = 0.0;
    for (std::size_t j = 0; j < f.ny; ++j)
        for (std::size_t i = 0; i < f.nx; ++i) {
            const double v = std::norm(f.at(i, j));
            sum += v;
            sx += v * f.x(i);
            sy += v * f.y(j);
        }
    x = sum > 0.0 ? sx / sum : f.centreX;
    y = sum > 0.0 ? sy / sum : f.centreY;
}

}  // namespace resonant::optics
