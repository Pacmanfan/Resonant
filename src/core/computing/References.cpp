// Digital references and error metrics (REQ-CHAT-20261128-145, RES-PHC-017, ADR-000259).
#include "computing/References.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace resonant::computing {

namespace {
constexpr double kPi = std::numbers::pi;
}

Complex weightedSum(const std::vector<Complex>& w, const std::vector<Complex>& x)
{
    Complex s = 0.0;
    for (size_t i = 0; i < std::min(w.size(), x.size()); ++i)
        s += w[i] * x[i];
    return s;
}

Superposition superpose(const std::vector<Complex>& parts)
{
    Superposition s;
    for (const Complex& u : parts) {
        s.combined += u;
        s.sumOfSquares += std::norm(u);
    }
    s.combinedSquare = std::norm(s.combined);
    s.interferenceTerm = s.combinedSquare - s.sumOfSquares;
    return s;
}

Complex secondOrderBandPass(double f, double f0, double b)
{
    const Complex jfb(0.0, f * b);
    return jfb / (Complex(f0 * f0 - f * f, 0.0) + jfb);
}

std::vector<double> bandPassFilter(const std::vector<double>& x, double fs, double f0, double b)
{
    // The analog prototype H(s) = (B s) / (s^2 + B s + w0^2) in rad/s, bilinear with prewarping at w0.
    const double w0 = 2.0 * kPi * f0, bw = 2.0 * kPi * b;
    const double k = w0 / std::tan(w0 / (2.0 * fs));
    const double a0 = k * k + bw * k + w0 * w0;
    const double b0 = bw * k / a0, b2 = -bw * k / a0;
    const double a1 = (2.0 * w0 * w0 - 2.0 * k * k) / a0, a2 = (k * k - bw * k + w0 * w0) / a0;
    std::vector<double> y(x.size(), 0.0);
    double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
    for (size_t n = 0; n < x.size(); ++n) {
        const double v = b0 * x[n] + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1;
        x1 = x[n];
        y2 = y1;
        y1 = v;
        y[n] = v;
    }
    return y;
}

double bandEnergy(const std::vector<double>& x, double fs, double f0, double b)
{
    // Parseval over the DFT bins inside the band: sum |X_k|^2 / N over k, both sides, times 1/fs.
    const size_t n = x.size();
    if (n == 0)
        return 0.0;
    double e = 0.0;
    for (size_t k = 1; k < n / 2; ++k) {
        const double f = static_cast<double>(k) * fs / static_cast<double>(n);
        if (f < f0 - b / 2.0 || f > f0 + b / 2.0)
            continue;
        Complex X = 0.0;
        for (size_t m = 0; m < n; ++m)
            X += x[m] * std::polar(1.0, -2.0 * kPi * static_cast<double>(k * m % n) / static_cast<double>(n));
        e += 2.0 * std::norm(X) / static_cast<double>(n);
    }
    return e / fs;
}

std::vector<double> convolve(const std::vector<double>& x, const std::vector<double>& h, double fs, bool integral)
{
    if (x.empty() || h.empty())
        return {};
    std::vector<double> y(x.size() + h.size() - 1, 0.0);
    for (size_t i = 0; i < x.size(); ++i)
        for (size_t k = 0; k < h.size(); ++k)
            y[i + k] += x[i] * h[k];
    if (integral)
        for (double& v : y)
            v /= fs;
    return y;
}

Correlation correlate(const std::vector<double>& a, const std::vector<double>& b, double fs, double maximumLag)
{
    Correlation c;
    const long maxLag = static_cast<long>(std::llround(maximumLag * fs));
    double best = -1e300;
    for (long k = -maxLag; k <= maxLag; ++k) {
        double s = 0.0;
        for (long n = 0; n < static_cast<long>(a.size()); ++n) {
            const long m = n + k;
            if (m >= 0 && m < static_cast<long>(b.size()))
                s += a[static_cast<size_t>(n)] * b[static_cast<size_t>(m)];
        }
        c.lags.push_back(static_cast<double>(k) / fs);
        c.values.push_back(s);
        if (s > best) {
            best = s;
            c.peakLag = static_cast<double>(k) / fs;
        }
    }
    return c;
}

ErrorMetrics compare(const std::vector<Complex>& y, const std::vector<Complex>& r)
{
    ErrorMetrics m;
    const size_t n = std::min(y.size(), r.size());
    m.count = n;
    if (n == 0)
        return m;
    double maxRef = 0.0, sumErr = 0.0, sumRef = 0.0;
    double my = 0.0, mr = 0.0;
    for (size_t i = 0; i < n; ++i) {
        const double e = std::abs(y[i] - r[i]);
        m.absoluteError = std::max(m.absoluteError, e);
        maxRef = std::max(maxRef, std::abs(r[i]));
        sumErr += e * e;
        sumRef += std::norm(r[i]);
        if (std::abs(r[i]) > 0.0) {
            m.amplitudeError = std::max(m.amplitudeError, std::abs(std::abs(y[i]) / std::abs(r[i]) - 1.0));
            if (std::abs(y[i]) > 0.0)
                m.phaseError = std::max(m.phaseError, std::abs(std::arg(y[i] / r[i])));
        }
        my += y[i].real();
        mr += r[i].real();
    }
    m.relativeError = maxRef > 0.0 ? m.absoluteError / maxRef : 0.0;
    m.rmsError = std::sqrt(sumErr / static_cast<double>(n));
    m.relativeRms = sumRef > 0.0 ? std::sqrt(sumErr / sumRef) : 0.0;
    my /= static_cast<double>(n);
    mr /= static_cast<double>(n);
    double sxy = 0.0, sxx = 0.0, syy = 0.0;
    for (size_t i = 0; i < n; ++i) {
        sxy += (y[i].real() - my) * (r[i].real() - mr);
        sxx += (y[i].real() - my) * (y[i].real() - my);
        syy += (r[i].real() - mr) * (r[i].real() - mr);
    }
    m.correlation = sxx > 0.0 && syy > 0.0 ? sxy / std::sqrt(sxx * syy) : 0.0;
    return m;
}

ErrorMetrics compare(const std::vector<double>& y, const std::vector<double>& r)
{
    std::vector<Complex> a(y.begin(), y.end()), b(r.begin(), r.end());
    ErrorMetrics m = compare(a, b);
    m.amplitudeError = 0.0;
    m.phaseError = 0.0;
    return m;
}

}  // namespace resonant::computing
