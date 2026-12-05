#include "acoustics/LayeredAcoustics.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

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
    return LayeredDispersion(cell, fmax, samples).stopBands();
}

// Before this search found an extremum, a band edge was a sign change of rhs -/+ 1 between two frequencies of
// the scan: a gap that closes (rhs touches 1 and turns back) has none, so the two bands that meet there were
// missed, and so was a gap narrower than the scan step (REQ-CHAT-20261204-006).
LayeredDispersion::LayeredDispersion(std::vector<AcousticLayer> cell, double fmax, int samples) : cell_(std::move(cell)), fmax_(fmax)
{
    double contrast = 1.0;
    for (const AcousticLayer& a : cell_)
        for (const AcousticLayer& b : cell_) {
            const double ratio = (a.density * a.soundSpeed) / (b.density * b.soundSpeed);
            if (std::isfinite(ratio) && ratio > 0.0)
                contrast = std::max(contrast, 0.5 * (ratio + 1.0 / ratio));
        }
    touch_ = 1e-12 * contrast;
    at_ = {0.0};
    value_ = {1.0};  // the cell's matrix is the identity at f = 0
    if (!(fmax_ > 0.0) || cell_.empty())
        return;
    samples = std::max(samples, 4);
    std::vector<double> r(static_cast<size_t>(samples) + 1);
    for (int n = 0; n <= samples; ++n)
        r[static_cast<size_t>(n)] = relation(fmax_ * n / samples).first;
    for (int n = 1; n < samples; ++n) {
        const double before = r[static_cast<size_t>(n) - 1], here = r[static_cast<size_t>(n)], after = r[static_cast<size_t>(n) + 1];
        const bool maximum = here > before && here >= after, minimum = here < before && here <= after;
        if (!maximum && !minimum)
            continue;
        // The extremum lies between the neighbours of the sample: where the derivative changes sign.
        const double sign = maximum ? 1.0 : -1.0;
        double lo = fmax_ * (n - 1) / samples, hi = fmax_ * (n + 1) / samples;
        for (int it = 0; it < 200; ++it) {
            const double mid = 0.5 * (lo + hi);
            if (!(mid > lo && mid < hi))
                break;
            (sign * relation(mid).second > 0.0 ? lo : hi) = mid;
        }
        Extremum e;
        e.frequency = 0.5 * (lo + hi);
        e.rhs = relation(e.frequency).first;
        if (sign * e.rhs < sign * here) {  // not beyond the sample: keep the sample
            e.frequency = fmax_ * n / samples;
            e.rhs = here;
        }
        if (!(e.frequency > at_.back()))
            continue;  // two extrema within two steps of the scan: not resolved (stated)
        e.touching = std::abs(std::abs(e.rhs) - 1.0) <= touch_;
        extrema_.push_back(e);
        at_.push_back(e.frequency);
        value_.push_back(e.rhs);
    }
    at_.push_back(fmax_);
    value_.push_back(r.back());
}

std::pair<double, double> LayeredDispersion::relation(double frequencyHz) const
{
    // M = M1 M2 ... Mn, Mi = [cos p, j z sin p; j sin p / z, cos p] with p = 2 pi f d / c and z = rho c (lossless, normal
    // incidence), so dMi/df = (2 pi d / c) [-sin p, j z cos p; j cos p / z, -sin p]; the product rule by forward accumulation.
    TransferMatrix m{Complex(1.0), Complex(0.0), Complex(0.0), Complex(1.0)}, dm{};
    for (const AcousticLayer& l : cell_) {
        const double rate = 2.0 * kPi * l.thickness / l.soundSpeed, p = rate * frequencyHz, z = l.density * l.soundSpeed;
        const double c = std::cos(p), s = std::sin(p);
        const TransferMatrix layer{Complex(c), kJ * (z * s), kJ * (s / z), Complex(c)};
        const TransferMatrix slope{Complex(-rate * s), kJ * (rate * z * c), kJ * (rate * c / z), Complex(-rate * s)};
        const TransferMatrix a = multiply(dm, layer), b = multiply(m, slope);
        for (size_t i = 0; i < 4; ++i)
            dm[i] = a[i] + b[i];
        m = multiply(m, layer);
    }
    return {0.5 * (m[0] + m[3]).real(), 0.5 * (dm[0] + dm[3]).real()};
}

double LayeredDispersion::root(double lo, double hi, double cosQa) const
{
    const bool belowAtLo = relation(lo).first < cosQa;
    for (int it = 0; it < 200; ++it) {
        const double mid = 0.5 * (lo + hi);
        if (!(mid > lo && mid < hi))
            break;
        ((relation(mid).first < cosQa) == belowAtLo ? lo : hi) = mid;
    }
    return 0.5 * (lo + hi);
}

std::vector<double> LayeredDispersion::frequencies(double cosQa, int count) const
{
    std::vector<double> out;
    const size_t last = at_.size() - 1;  // fmax: the end of the scan, not an extremum
    for (size_t i = 0; i < last && (count < 0 || out.size() < static_cast<size_t>(count)); ++i) {
        double ga = value_[i] - cosQa, gb = value_[i + 1] - cosQa;
        if (std::abs(ga) <= touch_)
            ga = 0.0;  // f = 0 or an extremum that reaches the value: a root there
        if (i + 1 < last && std::abs(gb) <= touch_)
            gb = 0.0;
        if (ga == 0.0)
            out.push_back(at_[i]);
        else if (gb == 0.0)
            out.push_back(at_[i + 1]);
        else if ((ga < 0.0) != (gb < 0.0))
            out.push_back(root(at_[i], at_[i + 1], cosQa));
    }
    return out;
}

std::vector<std::pair<double, double>> LayeredDispersion::stopBands() const
{
    // On each piece rhs is monotone, so the part beyond +1 (or -1) is an interval at one end of it; the parts on the two
    // sides of an extremum are joined. An extremum that only touches |rhs| = 1 leaves no part: a gap that closes.
    std::vector<std::pair<double, double>> parts;
    const size_t last = at_.size() - 1;
    for (size_t i = 0; i < last; ++i)
        for (const double s : {1.0, -1.0}) {
            double ha = s * value_[i] - 1.0, hb = s * value_[i + 1] - 1.0;
            if (std::abs(ha) <= touch_)
                ha = 0.0;
            if (i + 1 < last && std::abs(hb) <= touch_)
                hb = 0.0;
            if (ha <= 0.0 && hb <= 0.0)
                continue;
            double lo = at_[i], hi = at_[i + 1];
            if (ha < 0.0)
                lo = root(at_[i], at_[i + 1], s);
            else if (hb < 0.0)
                hi = root(at_[i], at_[i + 1], s);
            if (hi > lo)
                parts.emplace_back(lo, hi);
        }
    std::sort(parts.begin(), parts.end());
    std::vector<std::pair<double, double>> bands;
    for (const auto& p : parts) {
        if (!bands.empty() && p.first <= bands.back().second)
            bands.back().second = std::max(bands.back().second, p.second);
        else
            bands.push_back(p);
    }
    return bands;
}

}  // namespace resonant::acoustics
