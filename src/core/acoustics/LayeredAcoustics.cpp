#include "acoustics/LayeredAcoustics.h"

#include <cmath>
#include <numbers>

namespace resonant::acoustics {

namespace {
constexpr double kPi = std::numbers::pi;
const Complex kJ(0.0, 1.0);

// sqrt with the branch of a wave that travels or decays toward +x under e^{+jwt}: Re >= 0, Im <= 0.
Complex forwardRoot(Complex z)
{
    Complex r = std::sqrt(z);
    if (r.imag() > 0.0 || (r.imag() == 0.0 && r.real() < 0.0))
        r = -r;
    return r;
}
}  // namespace

TransferMatrix layerTransferMatrix(const AcousticLayer& layer, double frequencyHz, double ky)
{
    const double w = 2.0 * kPi * frequencyHz;
    const Complex k(w / layer.soundSpeed, -layer.attenuation);
    const Complex kx = forwardRoot(k * k - ky * ky);
    const Complex z = layer.density * w / kx;
    const Complex c = std::cos(kx * layer.thickness), s = std::sin(kx * layer.thickness);
    return {c, kJ * z * s, kJ * s / z, c};
}

TransferMatrix multiply(const TransferMatrix& a, const TransferMatrix& b)
{
    return {a[0] * b[0] + a[1] * b[2], a[0] * b[1] + a[1] * b[3], a[2] * b[0] + a[3] * b[2], a[2] * b[1] + a[3] * b[3]};
}

TransferMatrix stackTransferMatrix(const std::vector<AcousticLayer>& layers, double frequencyHz, double ky)
{
    TransferMatrix m{Complex(1.0), Complex(0.0), Complex(0.0), Complex(1.0)};
    for (const AcousticLayer& l : layers)
        m = multiply(m, layerTransferMatrix(l, frequencyHz, ky));
    return m;
}

LayeredResponse layeredResponse(const std::vector<AcousticLayer>& layers, const AcousticHalfSpace& in, const AcousticHalfSpace& out, double frequencyHz,
                                double angle)
{
    const double w = 2.0 * kPi * frequencyHz;
    const double k1 = w / in.soundSpeed, ky = k1 * std::sin(angle);
    const Complex kx1 = forwardRoot(Complex(k1 * k1 - ky * ky));
    const Complex kx2 = forwardRoot(Complex(w * w / (out.soundSpeed * out.soundSpeed) - ky * ky));
    const Complex z1 = in.density * w / kx1, z2 = out.density * w / kx2;
    const TransferMatrix m = stackTransferMatrix(layers, frequencyHz, ky);
    // Behind the layers only the transmitted wave exists: p = Z2 v there.
    const Complex zin = (m[0] * z2 + m[1]) / (m[2] * z2 + m[3]);
    LayeredResponse r;
    r.reflection = (zin - z1) / (zin + z1);
    r.transmission = (1.0 + r.reflection) / (m[0] + m[1] / z2);
    r.reflectedPower = std::norm(r.reflection);
    // Power through a unit area of the layers: Re(p v*) / 2 = |p|^2 Re(1 / Z) / 2.
    r.evanescentOutput = std::abs(kx2.imag()) > 0.0 && kx2.real() == 0.0;
    r.transmittedPower = std::norm(r.transmission) * (1.0 / z2).real() / (1.0 / z1).real();
    r.absorbedPower = 1.0 - r.reflectedPower - r.transmittedPower;
    return r;
}

Complex layeredBlochRhs(const std::vector<AcousticLayer>& cell, double frequencyHz)
{
    const TransferMatrix m = stackTransferMatrix(cell, frequencyHz);
    return 0.5 * (m[0] + m[3]);
}

Complex layeredBlochWavenumber(const std::vector<AcousticLayer>& cell, double frequencyHz)
{
    double a = 0.0;
    for (const AcousticLayer& l : cell)
        a += l.thickness;
    Complex qa = std::acos(layeredBlochRhs(cell, frequencyHz));
    // acos returns Re in [0, pi]; choose the wave that decays toward +x.
    if (qa.imag() > 0.0)
        qa = std::conj(qa);
    return qa / a;
}

std::vector<std::pair<double, double>> layeredStopBands(const std::vector<AcousticLayer>& cell, double fmax, int samples)
{
    std::vector<std::pair<double, double>> bands;
    const auto stopped = [&](double f) { return std::abs(layeredBlochRhs(cell, f).real()) > 1.0; };
    const auto edge = [&](double lo, double hi) {  // stopped(lo) != stopped(hi)
        const bool atLo = stopped(lo);
        for (int n = 0; n < 60; ++n) {
            const double mid = 0.5 * (lo + hi);
            (stopped(mid) == atLo ? lo : hi) = mid;
        }
        return 0.5 * (lo + hi);
    };
    bool in = false;
    double start = 0.0, previous = fmax / samples;
    for (int n = 1; n <= samples; ++n) {
        const double f = fmax * n / samples;
        const bool s = stopped(f);
        if (s && !in)
            start = n == 1 ? f : edge(previous, f);
        if (!s && in)
            bands.emplace_back(start, edge(previous, f));
        in = s;
        previous = f;
    }
    if (in)
        bands.emplace_back(start, fmax);
    return bands;
}

}  // namespace resonant::acoustics
