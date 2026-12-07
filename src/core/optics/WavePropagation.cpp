#include "optics/WavePropagation.h"

#include "compute/ThreadPool.h"
#include "dsp/FourierTransform.h"

#include <algorithm>
#include <functional>
#include <chrono>
#include <cmath>
#include <cstdio>

namespace resonant::optics {

namespace {

constexpr double kPi = 3.141592653589793238462643383280;
constexpr double kTwoPi = 2.0 * kPi;
// The power a check tolerates losing or misplacing: 0.1 %.
constexpr double kPowerTolerance = 1e-3;
// The input power tolerated within 10 % of the Nyquist frequency: 1 %, what a hard-edged
// aperture about 25 samples wide carries in its sinc tails.
constexpr double kNyquistTolerance = 1e-2;

std::string format(const char* pattern, double a, double b = 0.0, double c = 0.0) {
    char buffer[512];
    std::snprintf(buffer, sizeof buffer, pattern, a, b, c);
    return buffer;
}

std::string lengthText(double metres) {
    const double m = std::abs(metres);
    if (m >= 1.0) return format("%.3g m", metres);
    if (m >= 1e-3) return format("%.3g mm", metres * 1e3);
    if (m >= 1e-6) return format("%.3g µm", metres * 1e6);
    return format("%.3g nm", metres * 1e9);
}

// A transform length at least n whose prime factors are 2, 3, 5 and 7: fast, and close to n.
std::size_t smoothLength(std::size_t n) {
    for (std::size_t m = std::max<std::size_t>(n, 1);; ++m) {
        std::size_t r = m;
        for (std::size_t p : {2u, 3u, 5u, 7u})
            while (r % p == 0) r /= p;
        if (r == 1) return m;
    }
}

// What the sampling checks and the padding need to know of a field.
struct Spread {
    double supportX = 0.0, supportY = 0.0;                  // half-widths holding all but 10⁻⁴ of the power [m]
    double bandwidthX = 0.0, bandwidthY = 0.0;              // |f| holding all but 10⁻³ of the power [1/m]
    double coreBandwidthX = 0.0, coreBandwidthY = 0.0;      // |f| holding 99 % of it [1/m]
    double nyquistFraction = 0.0;                           // power within 10 % of the Nyquist frequency
    bool periodicX = false, periodicY = false;              // the field fills the window along the axis
};

Spread analyse(const WaveField& field) {
    Spread s;
    field.support(1e-4, s.supportX, s.supportY);
    // A field with power at the window's edge along an axis fills it: it is treated as periodic
    // there (a grating lit across the whole window, a slit infinitely long), never padded.
    {
        const std::size_t bx = std::max<std::size_t>(1, field.nx / 20), by = std::max<std::size_t>(1, field.ny / 20);
        double edgeX = 0.0, edgeY = 0.0, total = 0.0;
        for (std::size_t j = 0; j < field.ny; ++j)
            for (std::size_t i = 0; i < field.nx; ++i) {
                const double p = std::norm(field.u[i + field.nx * j]);
                total += p;
                if (i < bx || i >= field.nx - bx) edgeX += p;
                if (j < by || j >= field.ny - by) edgeY += p;
            }
        s.periodicX = total > 0.0 && edgeX > kPowerTolerance * total;
        s.periodicY = total > 0.0 && edgeY > kPowerTolerance * total;
    }
    std::vector<dsp::Complex> spectrum(field.u.begin(), field.u.end());
    dsp::FftPlan2D(field.nx, field.ny).forward(spectrum);
    std::vector<double> px(field.nx / 2 + 1, 0.0), py(field.ny / 2 + 1, 0.0);
    double total = 0.0, nearNyquist = 0.0;
    for (std::size_t j = 0; j < field.ny; ++j) {
        const long fj = dsp::frequencyIndex(j, field.ny);
        for (std::size_t i = 0; i < field.nx; ++i) {
            const long fi = dsp::frequencyIndex(i, field.nx);
            const double p = std::norm(spectrum[i + field.nx * j]);
            total += p;
            px[static_cast<std::size_t>(std::abs(fi))] += p;
            py[static_cast<std::size_t>(std::abs(fj))] += p;
            if ((field.nx > 8 && std::abs(static_cast<double>(fi)) > 0.9 * static_cast<double>(field.nx) / 2.0) ||
                (field.ny > 8 && std::abs(static_cast<double>(fj)) > 0.9 * static_cast<double>(field.ny) / 2.0))
                nearNyquist += p;
        }
    }
    if (total <= 0.0) return s;
    s.nyquistFraction = nearNyquist / total;
    const auto band = [&](const std::vector<double>& profile, double df, double fraction) {
        double inside = 0.0;
        for (std::size_t k = 0; k < profile.size(); ++k) {
            inside += profile[k];
            if (inside >= (1.0 - fraction) * total) return static_cast<double>(k) * df;
        }
        return static_cast<double>(profile.size() - 1) * df;
    };
    s.bandwidthX = band(px, 1.0 / field.widthX(), kPowerTolerance);
    s.bandwidthY = band(py, 1.0 / field.widthY(), kPowerTolerance);
    s.coreBandwidthX = band(px, 1.0 / field.widthX(), 1e-2);
    s.coreBandwidthY = band(py, 1.0 / field.widthY(), 1e-2);
    return s;
}

double spreadOver(double bandwidth, double lambda, double distance) {
    const double sine = std::min(lambda * bandwidth, 0.999);
    return std::abs(distance) * sine / std::sqrt(1.0 - sine * sine);
}

WaveModelStatement statement(PropagationMethod method) {
    WaveModelStatement m;
    m.model = "scalar wave optics";
    m.method = propagationMethodName(method);
    m.approximations = {"scalar field: one polarization component, or unpolarized light whose components propagate alike",
                        "homogeneous, isotropic medium between parallel planes"};
    switch (method) {
    case PropagationMethod::AngularSpectrum:
    case PropagationMethod::Recommended:
        m.method += " (band-limited)";
        m.validity = "Exact for scalar waves between parallel planes; limited by the sampling and the window, which are checked.";
        break;
    case PropagationMethod::FresnelTransferFunction:
        m.approximations.push_back("paraxial (Fresnel) approximation of the propagation kernel");
        m.validity = "Paraxial light; adequately sampled when the pitch is at least λz/L (shorter distances).";
        break;
    case PropagationMethod::FresnelSingleTransform:
        m.approximations.push_back("paraxial (Fresnel) approximation of the propagation kernel");
        m.validity = "Paraxial light; adequately sampled when the pitch is at most λz/L (longer distances); the output pitch is λz/(N dx).";
        break;
    case PropagationMethod::Fraunhofer:
        m.approximations.push_back("paraxial (Fresnel) approximation of the propagation kernel");
        m.approximations.push_back("far field: the quadratic phase across the input is neglected");
        m.validity = "Far field: the Fresnel number a²/(λz) is much smaller than one.";
        break;
    }
    return m;
}

void addCheck(PropagationDiagnostics& d, std::string id, bool passed, std::string detail) {
    d.checks.push_back({std::move(id), passed, std::move(detail)});
    if (!passed) d.reliable = false;
}

Result<PropagationResult> refuseOrMark(PropagationResult result, const PropagationRequest& request) {
    if (result.diagnostics.reliable) return result;
    std::string failed;
    for (const PropagationCheck& c : result.diagnostics.checks)
        if (!c.passed) failed += (failed.empty() ? "" : " ") + c.detail;
    if (!request.acceptUnreliable)
        return Result<PropagationResult>::failure("the propagation would be unreliable: " + failed);
    result.model.validity = "UNRELIABLE (accepted by the caller): " + failed + " " + result.model.validity;
    return result;
}

void inputSamplingCheck(PropagationDiagnostics& d, const WaveField& input, const Spread& s) {
    if (s.nyquistFraction <= kNyquistTolerance) {
        addCheck(d, "input-sampling", true,
                 format("%.2g %% of the input's power lies near its Nyquist frequency.", 100.0 * s.nyquistFraction));
        return;
    }
    addCheck(d, "input-sampling", false,
             format("%.2g %% of the input's power lies within 10 %% of its Nyquist frequency: the field is "
                    "undersampled; sample it more finely (a pitch of ",
                    100.0 * s.nyquistFraction) +
                 lengthText(input.dx / 2.0) + " or less).");
}

// The padding along each axis (a multiple of the grid) that holds the light spreading over
// the distance; none along an axis the field fills (periodic).
struct Padding {
    std::size_t x = 1, y = 1;
};

Padding neededPadding(const WaveField& input, const Spread& s, double distance) {
    const double lambda = input.wavelengthInMedium();
    const auto factor = [&](double support, double bandwidth, double width) {
        const double need = 2.0 * (support + spreadOver(bandwidth, lambda, distance)) * 1.05;
        return std::max<std::size_t>(1, static_cast<std::size_t>(std::ceil(need / width - 1e-9)));
    };
    Padding p;
    p.x = s.periodicX ? 1 : factor(s.supportX, s.bandwidthX, input.widthX());
    p.y = s.periodicY ? 1 : factor(s.supportY, s.bandwidthY, input.widthY());
    return p;
}

// The transfer-function form of the Fresnel approximation errs in the kernel's phase by
// π|z|λ³f⁴/4 at spatial frequency f; checked at the frequency holding 99 % of the power.
void paraxialKernelCheck(PropagationDiagnostics& d, const WaveField& input, const Spread& s, double distance) {
    const double lambda = input.wavelengthInMedium();
    const double f = std::hypot(s.coreBandwidthX, s.coreBandwidthY);
    const double error = kPi * std::abs(distance) * lambda * lambda * lambda * f * f * f * f / 4.0;
    const bool ok = error <= kPi / 2.0;
    addCheck(d, "paraxial", ok,
             ok ? format("The paraxial phase error is %.2g rad (at most a quarter wave).", error)
                : format("The paraxial phase error reaches %.2g rad, more than a quarter wave: the light is too steep "
                         "for the Fresnel approximation; use the angular spectrum.",
                         error));
}

// The single-transform forms place light of angle θ at z·sinθ instead of z·tanθ: checked for
// the steepest light holding 99 % of the power against one output sample.
void paraxialPlacementCheck(PropagationDiagnostics& d, const WaveField& input, const Spread& s, double distance,
                            double outputPitch) {
    const double lambda = input.wavelengthInMedium();
    const double sine = std::min(0.99, lambda * std::hypot(s.coreBandwidthX, s.coreBandwidthY) +
                                           std::max(s.supportX, s.supportY) / std::abs(distance));
    const double theta = std::asin(sine);
    const double error = std::abs(distance) * (std::tan(theta) - sine);
    const bool ok = error <= outputPitch;
    addCheck(d, "paraxial", ok,
             ok ? "The paraxial placement error is " + lengthText(error) + ", within one output sample (" +
                      lengthText(outputPitch) + ")."
                : "The paraxial placement error reaches " + lengthText(error) + ", more than one output sample (" +
                      lengthText(outputPitch) + "): the light is too steep for the Fresnel approximation; use the "
                      "angular spectrum.");
}

Result<PropagationResult> transferFunction(const WaveField& input, const PropagationRequest& req, PropagationMethod method,
                                           std::size_t padding, PropagationResult result, const Spread& s) {
    PropagationDiagnostics& d = result.diagnostics;
    const double lambda = input.wavelengthInMedium();
    const double z = req.distance;
    Padding pad = neededPadding(input, s, z);
    if (padding > 0) {
        pad.x = s.periodicX ? 1 : padding;
        pad.y = s.periodicY ? 1 : padding;
    }
    const std::size_t gx = pad.x == 1 ? input.nx : smoothLength(input.nx * pad.x);
    const std::size_t gy = pad.y == 1 ? input.ny : smoothLength(input.ny * pad.y);
    d.gridNx = gx;
    d.gridNy = gy;
    d.memoryBytes = 3.0 * 16.0 * static_cast<double>(gx) * static_cast<double>(gy);
    if (gx * gy > req.maxSamples) {
        addCheck(d, "memory", false,
                 format("The grid needs %.0f × %.0f samples, more than the %.0f allowed; ", static_cast<double>(gx),
                        static_cast<double>(gy), static_cast<double>(req.maxSamples)) +
                     "use the Fresnel single transform for this distance or a coarser field.");
        return Result<PropagationResult>::failure("the propagation cannot be computed: " + d.checks.back().detail);
    }
    addCheck(d, "memory", true, format("A %.0f × %.0f grid (%.3g MB).", static_cast<double>(gx), static_cast<double>(gy),
                                       d.memoryBytes / 1e6));
    WaveField padded = input.padded(gx, gy).take();
    std::vector<dsp::Complex> spectrum(padded.u.begin(), padded.u.end());
    const dsp::FftPlan2D plan(gx, gy);
    plan.forward(spectrum, req.pool);
    const double dfx = 1.0 / (static_cast<double>(gx) * input.dx), dfy = 1.0 / (static_cast<double>(gy) * input.dy);
    // Matsushima & Shimobaba's band limit for this window and distance.
    const double limitX = 1.0 / (lambda * std::sqrt(std::pow(2.0 * dfx * z, 2) + 1.0));
    const double limitY = 1.0 / (lambda * std::sqrt(std::pow(2.0 * dfy * z, 2) + 1.0));
    const double k = input.wavenumber();
    const double inverseLambda2 = 1.0 / (lambda * lambda);
    double total = 0.0, removed = 0.0;
    for (std::size_t j = 0; j < gy; ++j) {
        const double fy = static_cast<double>(dsp::frequencyIndex(j, gy)) * dfy;
        for (std::size_t i = 0; i < gx; ++i) {
            const double fx = static_cast<double>(dsp::frequencyIndex(i, gx)) * dfx;
            dsp::Complex& value = spectrum[i + gx * j];
            const double p = std::norm(value);
            total += p;
            if (method == PropagationMethod::AngularSpectrum) {
                if (std::abs(fx) > limitX || std::abs(fy) > limitY) {
                    removed += p;
                    value = 0.0;
                    continue;
                }
                const double w = inverseLambda2 - fx * fx - fy * fy;
                if (w >= 0.0)
                    value *= std::polar(1.0, kTwoPi * z * std::sqrt(w));
                else if (z > 0.0)
                    value *= std::exp(-kTwoPi * z * std::sqrt(-w));  // evanescent: decays
                else {
                    removed += p;  // an evanescent wave cannot be propagated backwards
                    value = 0.0;
                }
            } else {
                value *= std::polar(1.0, k * z - kPi * lambda * z * (fx * fx + fy * fy));
            }
        }
    }
    plan.inverse(spectrum, req.pool);
    WaveField out = std::move(padded);
    std::copy(spectrum.begin(), spectrum.end(), out.u.begin());
    out.z = input.z + z;

    // Light near the window's edge has wrapped round or is about to: the outer 5 % on each side.
    double border = 0.0, all = 0.0;
    const std::size_t bx = std::max<std::size_t>(1, gx / 20), by = std::max<std::size_t>(1, gy / 20);
    for (std::size_t j = 0; j < gy; ++j)
        for (std::size_t i = 0; i < gx; ++i) {
            const double p = std::norm(out.u[i + gx * j]);
            all += p;
            if ((!s.periodicX && (i < bx || i >= gx - bx)) || (!s.periodicY && (j < by || j >= gy - by))) border += p;
        }
    const double borderFraction = all > 0.0 ? border / all : 0.0;
    const std::string periodic = s.periodicX && s.periodicY ? " The field fills the window and is treated as periodic."
                                 : s.periodicX ? " The field fills the window along x and is treated as periodic there."
                                 : s.periodicY ? " The field fills the window along y and is treated as periodic there."
                                               : "";
    const std::size_t larger = 2 * std::max(pad.x, pad.y);
    addCheck(d, "wrap-around", borderFraction <= kPowerTolerance,
             (borderFraction <= kPowerTolerance
                  ? format("%.2g %% of the power reaches the edge of the %.0f × %.0f window.", 100.0 * borderFraction,
                           static_cast<double>(gx), static_cast<double>(gy))
                  : format("%.2g %% of the power reaches the edge of the window and wraps round: pad the field more "
                           "(padding %.0f or more).",
                           100.0 * borderFraction, static_cast<double>(larger))) +
                 periodic);
    if (method == PropagationMethod::AngularSpectrum) {
        d.bandLimitPowerFraction = total > 0.0 ? removed / total : 0.0;
        addCheck(d, "band-limit", d.bandLimitPowerFraction <= kPowerTolerance,
                 d.bandLimitPowerFraction <= kPowerTolerance
                     ? format("The band limit removes %.2g %% of the power.", 100.0 * d.bandLimitPowerFraction)
                     : format("The band limit removes %.2g %% of the power: light travels at angles this window cannot "
                              "carry over the distance; pad the field (padding %.0f or more) or use the Fresnel single "
                              "transform.",
                              100.0 * d.bandLimitPowerFraction, static_cast<double>(larger)));
    } else {
        const double window = static_cast<double>(gx) * input.dx;
        const double needed = lambda * std::abs(z) / window;
        addCheck(d, "kernel-sampling", input.dx >= needed,
                 input.dx >= needed
                     ? "The pitch " + lengthText(input.dx) + " is at least λz/L = " + lengthText(needed) + "."
                     : "The pitch " + lengthText(input.dx) + " is finer than λz/L = " + lengthText(needed) +
                           ": the Fresnel transfer function is undersampled at this distance; use the angular "
                           "spectrum or the Fresnel single transform.");
        paraxialKernelCheck(d, input, s, z);
    }
    if (!req.keepPadding && (gx != input.nx || gy != input.ny)) {
        double outside = 0.0;
        out = out.cropped(input.nx, input.ny, &outside).take();
        d.outsideWindowPower = outside;
    }
    result.field = std::move(out);
    return result;
}

// The single-transform methods: the Fresnel integral evaluated by one FFT at the scaled pitch.
// `lens` marks the lens Fourier transform (no input chirp, no far-field condition).
Result<PropagationResult> singleTransform(const WaveField& input, double z, PropagationMethod method, std::size_t padding,
                                          std::size_t maxSamples, compute::ThreadPool* pool, PropagationResult result,
                                          const Spread& s, bool lens) {
    PropagationDiagnostics& d = result.diagnostics;
    if (!(z > 0.0))
        return Result<PropagationResult>::failure("the single-transform methods propagate forwards only (a positive distance)");
    const double lambda = input.wavelengthInMedium();
    const std::size_t gx = smoothLength(input.nx * std::max<std::size_t>(padding, 1));
    const std::size_t gy = smoothLength(input.ny * std::max<std::size_t>(padding, 1));
    d.gridNx = gx;
    d.gridNy = gy;
    d.memoryBytes = 2.0 * 16.0 * static_cast<double>(gx) * static_cast<double>(gy);
    if (gx * gy > maxSamples) {
        addCheck(d, "memory", false,
                 format("The grid needs %.0f × %.0f samples, more than the %.0f allowed.", static_cast<double>(gx),
                        static_cast<double>(gy), static_cast<double>(maxSamples)));
        return Result<PropagationResult>::failure("the propagation cannot be computed: " + d.checks.back().detail);
    }
    addCheck(d, "memory", true, format("A %.0f × %.0f grid (%.3g MB).", static_cast<double>(gx), static_cast<double>(gy),
                                       d.memoryBytes / 1e6));
    const WaveField padded = input.padded(gx, gy).take();
    const double k = input.wavenumber();
    const double dx2 = lambda * z / (static_cast<double>(gx) * input.dx);
    const double dy2 = lambda * z / (static_cast<double>(gy) * input.dy);
    const std::size_t cx = gx / 2, cy = gy / 2;
    // exp(−2πi (j−c)(k−c)/N) = exp(−2πi jk/N) · exp(2πi jc/N) · exp(2πi kc/N) · exp(−2πi c²/N)
    const auto modulation = [](std::size_t n, std::size_t c) {
        std::vector<dsp::Complex> m(n);
        for (std::size_t j = 0; j < n; ++j)
            m[j] = std::polar(1.0, kTwoPi * static_cast<double>((j * c) % n) / static_cast<double>(n));
        return m;
    };
    const std::vector<dsp::Complex> mx = modulation(gx, cx), my = modulation(gy, cy);
    const dsp::Complex constant = std::polar(1.0, -kTwoPi * (static_cast<double>((cx * cx) % gx) / static_cast<double>(gx) +
                                                             static_cast<double>((cy * cy) % gy) / static_cast<double>(gy)));
    std::vector<dsp::Complex> a(gx * gy);
    const bool chirp = method == PropagationMethod::FresnelSingleTransform;
    for (std::size_t j = 0; j < gy; ++j) {
        const double y1 = padded.y(j);
        for (std::size_t i = 0; i < gx; ++i) {
            const double x1 = padded.x(i);
            dsp::Complex v = padded.u[i + gx * j] * mx[i] * my[j];
            if (chirp) v *= std::polar(1.0, k * (x1 * x1 + y1 * y1) / (2.0 * z));
            a[i + gx * j] = v;
        }
    }
    dsp::FftPlan2D(gx, gy).forward(a, pool);
    WaveField out = padded;
    out.dx = dx2;
    out.dy = dy2;
    out.centreX = 0.0;
    out.centreY = 0.0;
    out.z = input.z + z;
    // e^{ikz}/(iλz) dx dy, the output chirp, and the input grid's offset from the axis.
    const dsp::Complex prefactor = std::polar(1.0, k * z) / dsp::Complex(0.0, lambda * z) * (input.dx * input.dy) * constant;
    const double sx = input.centreX;
    for (std::size_t j = 0; j < gy; ++j) {
        const double y2 = out.y(j);
        for (std::size_t i = 0; i < gx; ++i) {
            const double x2 = out.x(i);
            const double phase = k * (x2 * x2 + y2 * y2) / (2.0 * z) -
                                 kTwoPi * (sx * x2 + input.centreY * y2) / (lambda * z);
            out.u[i + gx * j] = a[i + gx * j] * mx[i] * my[j] * prefactor * std::polar(1.0, phase);
        }
    }
    const double window = static_cast<double>(gx) * input.dx;
    if (method == PropagationMethod::FresnelSingleTransform) {
        const double critical = lambda * z / window;
        addCheck(d, "kernel-sampling", input.dx <= critical * (1.0 + 1e-9),
                 input.dx <= critical * (1.0 + 1e-9)
                     ? "The pitch " + lengthText(input.dx) + " is at most λz/L = " + lengthText(critical) + "."
                     : "The pitch " + lengthText(input.dx) + " is coarser than λz/L = " + lengthText(critical) +
                           ": the input chirp is undersampled at this distance (shorter than N dx²/λ = " +
                           lengthText(static_cast<double>(gx) * input.dx * input.dx / lambda) +
                           "); use the angular spectrum.");
    } else if (!lens) {
        const bool far = d.fresnelNumber <= 0.1;
        addCheck(d, "far-field", far,
                 far ? format("The Fresnel number is %.2g (far field).", d.fresnelNumber)
                     : format("The Fresnel number is %.2g, not much smaller than one: this is not the far field; use the "
                              "Fresnel single transform or the angular spectrum.",
                              d.fresnelNumber));
    }
    if (lens) {
        // The ideal Fourier lens maps direction sin θ to f·sin θ by definition (the sine
        // condition); the steepest light is reported, not checked.
        const double sine = std::min(1.0, lambda * std::hypot(s.coreBandwidthX, s.coreBandwidthY));
        addCheck(d, "paraxial", true,
                 format("99 %% of the power travels within %.3g° of the axis; an ideal lens maps each direction to "
                        "f·sin θ in its focal plane.",
                        std::asin(sine) * 180.0 / kPi));
    } else {
        paraxialPlacementCheck(d, input, s, z, std::min(dx2, dy2));
    }
    result.field = std::move(out);
    return result;
}

}  // namespace

std::string propagationMethodId(PropagationMethod method) {
    switch (method) {
    case PropagationMethod::Recommended: return "recommended";
    case PropagationMethod::AngularSpectrum: return "angular-spectrum";
    case PropagationMethod::FresnelTransferFunction: return "fresnel-transfer-function";
    case PropagationMethod::FresnelSingleTransform: return "fresnel-single-transform";
    case PropagationMethod::Fraunhofer: return "fraunhofer";
    }
    return "recommended";
}

std::string propagationMethodName(PropagationMethod method) {
    switch (method) {
    case PropagationMethod::Recommended: return "the recommended method";
    case PropagationMethod::AngularSpectrum: return "angular spectrum";
    case PropagationMethod::FresnelTransferFunction: return "Fresnel transfer function";
    case PropagationMethod::FresnelSingleTransform: return "Fresnel single transform";
    case PropagationMethod::Fraunhofer: return "Fraunhofer (far field)";
    }
    return "";
}

std::optional<PropagationMethod> propagationMethodFromId(const std::string& id) {
    for (PropagationMethod m : {PropagationMethod::Recommended, PropagationMethod::AngularSpectrum,
                                PropagationMethod::FresnelTransferFunction, PropagationMethod::FresnelSingleTransform,
                                PropagationMethod::Fraunhofer})
        if (propagationMethodId(m) == id) return m;
    return std::nullopt;
}

PropagationRecommendation recommendPropagation(const WaveField& input, double distance, std::size_t maxSamples) {
    PropagationRecommendation r;
    const Spread s = analyse(input);
    const double lambda = input.wavelengthInMedium();
    const double a = std::max(s.supportX, s.supportY);
    r.fresnelNumber = distance != 0.0 ? a * a / (lambda * std::abs(distance)) : HUGE_VAL;
    const Padding pad = neededPadding(input, s, distance);
    const std::size_t padding = std::max(pad.x, pad.y);
    const std::size_t gx = pad.x == 1 ? input.nx : smoothLength(input.nx * pad.x);
    const std::size_t gy = pad.y == 1 ? input.ny : smoothLength(input.ny * pad.y);
    const double spread = std::max(spreadOver(s.bandwidthX, lambda, distance), spreadOver(s.bandwidthY, lambda, distance));
    if (distance <= 0.0 || gx * gy <= maxSamples) {
        r.method = PropagationMethod::AngularSpectrum;
        r.padding = padding;
        r.reason = "Angular spectrum: exact for scalar waves. Over " + lengthText(distance) + " the light spreads by " +
                   lengthText(spread) +
                   (padding > 1 ? format(", so the field is padded %.0f× (%.0f × %.0f samples) to hold it.",
                                         static_cast<double>(padding), static_cast<double>(gx), static_cast<double>(gy))
                                : std::string(", which the window holds."));
        return r;
    }
    r.padding = 1;
    if (r.fresnelNumber < 0.01) {
        r.method = PropagationMethod::Fraunhofer;
        r.reason = format("Fraunhofer: the Fresnel number is %.2g, far below one, so this is the far field; ", r.fresnelNumber) +
                   "an angular-spectrum grid holding the spread (" + lengthText(spread) + ") would exceed the memory allowed.";
        return r;
    }
    r.method = PropagationMethod::FresnelSingleTransform;
    r.reason = format("Fresnel single transform: the Fresnel number is %.2g and the light spreads by ", r.fresnelNumber) +
               lengthText(spread) + ", beyond what an angular-spectrum grid within the memory allowed can hold; the "
               "single transform computes the far zone at the scaled pitch " +
               lengthText(lambda * distance / input.widthX()) + ".";
    return r;
}

Result<PropagationResult> propagate(const WaveField& input, const PropagationRequest& request) {
    if (input.nx == 0 || input.ny == 0 || input.u.size() != input.nx * input.ny)
        return Result<PropagationResult>::failure("the field's samples do not match its grid");
    if (!(input.wavelength > 0.0) || !(input.index > 0.0) || !(input.dx > 0.0) || !(input.dy > 0.0))
        return Result<PropagationResult>::failure("the field needs a positive wavelength, index and pitch");
    if (!std::isfinite(request.distance)) return Result<PropagationResult>::failure("the distance must be finite");
    const auto start = std::chrono::steady_clock::now();
    PropagationMethod method = request.method;
    std::size_t padding = request.padding;
    std::string choice;
    if (method == PropagationMethod::Recommended) {
        const PropagationRecommendation r = recommendPropagation(input, request.distance, request.maxSamples);
        method = r.method;
        choice = r.reason;
    }
    PropagationResult result;
    result.method = method;
    result.model = statement(method);
    result.choice = choice;
    PropagationDiagnostics& d = result.diagnostics;
    d.inputPower = input.power();
    if (request.distance == 0.0) {
        result.field = input;
        d.outputPower = d.inputPower;
        d.gridNx = input.nx;
        d.gridNy = input.ny;
        d.outputPitchX = input.dx;
        d.outputPitchY = input.dy;
        return result;
    }
    const Spread s = analyse(input);
    const double lambda = input.wavelengthInMedium();
    const double a = std::max(s.supportX, s.supportY);
    d.fresnelNumber = a * a / (lambda * std::abs(request.distance));
    d.criticalDistance = static_cast<double>(input.nx) * input.dx * input.dx / lambda;
    d.nyquistPowerFraction = s.nyquistFraction;
    inputSamplingCheck(d, input, s);
    Result<PropagationResult> computed =
        (method == PropagationMethod::AngularSpectrum || method == PropagationMethod::FresnelTransferFunction)
            ? transferFunction(input, request, method, padding, std::move(result), s)
            : singleTransform(input, request.distance, method, padding, request.maxSamples, request.pool,
                              std::move(result), s, false);
    if (!computed) return computed;
    PropagationResult done = computed.take();
    done.diagnostics.outputPower = done.field.power();
    done.diagnostics.outputPitchX = done.field.dx;
    done.diagnostics.outputPitchY = done.field.dy;
    done.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return refuseOrMark(std::move(done), request);
}

Result<PropagationResult> lensFourierTransform(const WaveField& input, double focalLength, compute::ThreadPool* pool,
                                               bool acceptUnreliable) {
    if (input.nx == 0 || input.ny == 0 || input.u.size() != input.nx * input.ny)
        return Result<PropagationResult>::failure("the field's samples do not match its grid");
    if (!(focalLength > 0.0)) return Result<PropagationResult>::failure("the lens needs a positive focal length");
    const auto start = std::chrono::steady_clock::now();
    PropagationResult result;
    result.method = PropagationMethod::Fraunhofer;
    result.model = statement(PropagationMethod::Fraunhofer);
    result.model.method = "Fourier transform by a thin lens (back focal plane)";
    result.model.approximations = {"scalar field: one polarization component, or unpolarized light whose components propagate alike",
                                   "thin, aberration-free paraxial lens of unlimited aperture placed at the input plane",
                                   "paraxial (Fresnel) propagation to the focal plane"};
    result.model.validity = "Paraxial light through an ideal thin lens; the output pitch is λf/(N dx).";
    result.choice = "The focal plane of a lens holds the far field of the input at angles x/f.";
    const Spread s = analyse(input);
    PropagationDiagnostics& d = result.diagnostics;
    d.inputPower = input.power();
    const double lambda = input.wavelengthInMedium();
    const double a = std::max(s.supportX, s.supportY);
    d.fresnelNumber = a * a / (lambda * focalLength);
    d.criticalDistance = static_cast<double>(input.nx) * input.dx * input.dx / lambda;
    d.nyquistPowerFraction = s.nyquistFraction;
    inputSamplingCheck(d, input, s);
    Result<PropagationResult> computed = singleTransform(input, focalLength, PropagationMethod::Fraunhofer, 1,
                                                         std::size_t(1) << 26, pool, std::move(result), s, true);
    if (!computed) return computed;
    PropagationResult done = computed.take();
    done.diagnostics.outputPower = done.field.power();
    done.diagnostics.outputPitchX = done.field.dx;
    done.diagnostics.outputPitchY = done.field.dy;
    done.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    PropagationRequest strict;
    strict.acceptUnreliable = acceptUnreliable;
    return refuseOrMark(std::move(done), strict);
}

double DirectionSpectrum::powerNear(double a, double b, double radius) const {
    double sum = 0.0;
    for (std::size_t j = 0; j < ny; ++j)
        for (std::size_t i = 0; i < nx; ++i)
            if (std::hypot(alpha(i) - a, beta(j) - b) <= radius) sum += power[i + nx * j];
    return sum;
}

Result<DirectionSpectrum> directionSpectrum(const WaveField& field, std::size_t padding, compute::ThreadPool* pool) {
    if (field.nx == 0 || field.ny == 0 || field.u.size() != field.nx * field.ny)
        return Result<DirectionSpectrum>::failure("the field's samples do not match its grid");
    const std::size_t gx = smoothLength(field.nx * std::max<std::size_t>(padding, 1));
    const std::size_t gy = smoothLength(field.ny * std::max<std::size_t>(padding, 1));
    const WaveField padded = field.padded(gx, gy).take();
    std::vector<dsp::Complex> spectrum(padded.u.begin(), padded.u.end());
    dsp::FftPlan2D(gx, gy).forward(spectrum, pool);
    dsp::fftShift(spectrum, gx, gy);
    const double lambda = field.wavelengthInMedium();
    DirectionSpectrum out;
    out.nx = gx;
    out.ny = gy;
    out.dAlpha = lambda / (static_cast<double>(gx) * field.dx);
    out.dBeta = lambda / (static_cast<double>(gy) * field.dy);
    out.wavelength = field.wavelength;
    out.index = field.index;
    out.power.resize(gx * gy);
    // Parseval: Σ|U|² dx dy = Σ |A|² dfx dfy with A = DFT · dx dy and dfx = 1/(gx dx).
    const double scale = field.dx * field.dy / (static_cast<double>(gx) * static_cast<double>(gy));
    for (std::size_t j = 0; j < gy; ++j)
        for (std::size_t i = 0; i < gx; ++i) {
            const double p = std::norm(spectrum[i + gx * j]) * scale;
            const double a = out.alpha(i), b = out.beta(j);
            if (a * a + b * b >= 1.0) {
                out.evanescentPower += p;
                out.power[i + gx * j] = 0.0;
            } else {
                out.power[i + gx * j] = p;
            }
        }
    out.model.model = "scalar wave optics";
    out.model.method = "angular spectrum as directions (far field at infinity)";
    out.model.approximations = {"scalar field: one polarization component, or unpolarized light whose components propagate alike",
                                "no obliquity factor: the power of each plane-wave component"};
    out.model.validity = "Exact directions for any angle; the angular resolution is λ/(N dx).";
    return out;
}

namespace {

// The last of `count` equally spaced planes (from zFrom by dz) at which the band limit of the
// padded grid keeps the frequency |f| (spacing df): f ≤ 1/(λ√((2 df z)² + 1)), a limit that
// shrinks with z. −1: kept at no plane.
long lastKeptPlane(double f, double df, double lambda, double zFrom, double dz, std::size_t count) {
    const auto kept = [&](long q) {
        const double z = zFrom + dz * static_cast<double>(q);
        const double t = 2.0 * df * z;
        return f <= 1.0 / (lambda * std::sqrt(t * t + 1.0));
    };
    if (!kept(0)) return -1;
    long lo = 0, hi = static_cast<long>(count) - 1;
    if (kept(hi)) return hi;
    while (hi - lo > 1) {
        const long mid = (lo + hi) / 2;
        (kept(mid) ? lo : hi) = mid;
    }
    return lo;
}

// Work is cut into a fixed number of chunks whatever the pool's size, and the chunks' partial
// sums are added in order: the result does not depend on the number of threads.
constexpr std::size_t kScanChunks = 48;

void runChunks(std::size_t chunks, compute::ThreadPool* pool, const std::function<void(std::size_t)>& chunk) {
    const auto body = [&](std::size_t begin, std::size_t end) {
        for (std::size_t k = begin; k < end; ++k) chunk(k);
    };
    if (pool)
        pool->run(chunks, body);
    else
        body(0, chunks);
}

struct PaddedSpectrum {
    std::size_t gx = 0, gy = 0;
    double dfx = 0.0, dfy = 0.0, lambda = 0.0;
    std::vector<dsp::Complex> values;
    std::vector<double> fx, fy;
    double total = 0.0;
};

Result<PaddedSpectrum> paddedSpectrum(const WaveField& input, std::size_t padding, compute::ThreadPool* pool,
                                      std::size_t maxSamples) {
    PaddedSpectrum s;
    s.gx = smoothLength(input.nx * std::max<std::size_t>(padding, 1));
    s.gy = smoothLength(input.ny * std::max<std::size_t>(padding, 1));
    if (s.gx * s.gy > maxSamples) return Result<PaddedSpectrum>::failure("the padded grid exceeds the memory allowed");
    const WaveField padded = input.padded(s.gx, s.gy).take();
    s.values.assign(padded.u.begin(), padded.u.end());
    dsp::FftPlan2D(s.gx, s.gy).forward(s.values, pool);
    s.lambda = input.wavelengthInMedium();
    s.dfx = 1.0 / (static_cast<double>(s.gx) * input.dx);
    s.dfy = 1.0 / (static_cast<double>(s.gy) * input.dy);
    s.fx.resize(s.gx);
    s.fy.resize(s.gy);
    for (std::size_t i = 0; i < s.gx; ++i) s.fx[i] = static_cast<double>(dsp::frequencyIndex(i, s.gx)) * s.dfx;
    for (std::size_t j = 0; j < s.gy; ++j) s.fy[j] = static_cast<double>(dsp::frequencyIndex(j, s.gy)) * s.dfy;
    for (const dsp::Complex& v : s.values) s.total += std::norm(v);
    return s;
}

}  // namespace

Result<AxialScan> axialScan(const WaveField& input, double zFrom, double zTo, std::size_t count, std::size_t padding,
                            compute::ThreadPool* pool, std::size_t maxSamples) {
    if (input.nx == 0 || input.ny == 0 || input.u.size() != input.nx * input.ny)
        return Result<AxialScan>::failure("the field's samples do not match its grid");
    if (count < 3 || !(zTo > zFrom) || !(zFrom > 0.0))
        return Result<AxialScan>::failure("an axial scan needs at least three distances, increasing from a positive one");
    auto made = paddedSpectrum(input, padding, pool, maxSamples);
    if (!made) return Result<AxialScan>::failure(made.message());
    const PaddedSpectrum& sp = made.value();
    const std::size_t gx = sp.gx, gy = sp.gy;
    const double dz = (zTo - zFrom) / static_cast<double>(count - 1);
    // The angular spectrum's value at the centre sample (gx/2, gy/2), where x = y = 0 when the
    // field is centred on the axis: (1/N) Σ S_k H_k(z) e^{2πi (kx cx/gx + ky cy/gy)}, with
    // H_k(z) = e^{i kz z} inside the band limit. Each plane's factor is the previous one's times
    // e^{i kz dz}: one multiplication per component and plane instead of a sine and a cosine.
    const std::size_t cx = gx / 2, cy = gy / 2;
    std::vector<long> lastX(gx), lastY(gy);
    for (std::size_t i = 0; i < gx; ++i) lastX[i] = lastKeptPlane(std::abs(sp.fx[i]), sp.dfx, sp.lambda, zFrom, dz, count);
    for (std::size_t j = 0; j < gy; ++j) lastY[j] = lastKeptPlane(std::abs(sp.fy[j]), sp.dfy, sp.lambda, zFrom, dz, count);
    const double inverseLambda2 = 1.0 / (sp.lambda * sp.lambda);
    const double norm = 1.0 / static_cast<double>(gx * gy);
    const std::size_t chunks = std::min(kScanChunks, gy);
    std::vector<std::vector<dsp::Complex>> partial(chunks, std::vector<dsp::Complex>(count, dsp::Complex(0.0, 0.0)));
    runChunks(chunks, pool, [&](std::size_t k) {
        std::vector<dsp::Complex>& sum = partial[k];
        for (std::size_t j = gy * k / chunks; j < gy * (k + 1) / chunks; ++j) {
            if (lastY[j] < 0) continue;
            for (std::size_t i = 0; i < gx; ++i) {
                const long last = std::min(lastX[i], lastY[j]);
                const double w = inverseLambda2 - sp.fx[i] * sp.fx[i] - sp.fy[j] * sp.fy[j];
                const dsp::Complex v = sp.values[i + gx * j];
                if (last < 0 || w < 0.0 || (v.real() == 0.0 && v.imag() == 0.0)) continue;  // cut, evanescent or empty
                const double shift = static_cast<double>((i * cx) % gx) / static_cast<double>(gx) +
                                     static_cast<double>((j * cy) % gy) / static_cast<double>(gy);
                const double kz = kTwoPi * std::sqrt(w);
                const dsp::Complex value = v * std::polar(norm, kTwoPi * shift);
                dsp::Complex phasor = std::polar(1.0, kz * zFrom);
                const dsp::Complex step = std::polar(1.0, kz * dz);
                for (long q = 0; q <= last; ++q) {
                    sum[static_cast<std::size_t>(q)] += value * phasor;
                    phasor *= step;
                }
            }
        }
    });
    AxialScan scan;
    scan.gridNx = gx;
    scan.gridNy = gy;
    scan.model = statement(PropagationMethod::AngularSpectrum);
    scan.z.resize(count);
    scan.irradiance.resize(count);
    for (std::size_t q = 0; q < count; ++q) {
        dsp::Complex value(0.0, 0.0);
        for (std::size_t k = 0; k < chunks; ++k) value += partial[k][q];
        scan.z[q] = zFrom + dz * static_cast<double>(q);
        scan.irradiance[q] = std::norm(value);
    }
    // The band limit's loss at the largest distance.
    {
        double removed = 0.0;
        for (std::size_t j = 0; j < gy; ++j)
            for (std::size_t i = 0; i < gx; ++i)
                if (std::min(lastX[i], lastY[j]) < static_cast<long>(count) - 1) removed += std::norm(sp.values[i + gx * j]);
        scan.bandLimitPowerFraction = sp.total > 0.0 ? removed / sp.total : 0.0;
    }
    std::size_t best = 0;
    for (std::size_t q = 1; q < count; ++q)
        if (scan.irradiance[q] > scan.irradiance[best]) best = q;
    scan.peakDistance = scan.z[best];
    scan.peakIrradiance = scan.irradiance[best];
    if (best > 0 && best + 1 < count) {
        const double a = scan.irradiance[best - 1], b = scan.irradiance[best], c = scan.irradiance[best + 1];
        const double denominator = a - 2.0 * b + c;
        if (denominator < 0.0) {
            const double offset = 0.5 * (a - c) / denominator;
            scan.peakDistance += offset * dz;
        }
    }
    return scan;
}

Result<CrossSection> crossSection(const WaveField& input, double zFrom, double zTo, std::size_t count, std::size_t padding,
                                  compute::ThreadPool* pool, std::size_t maxSamples) {
    if (input.nx == 0 || input.ny == 0 || input.u.size() != input.nx * input.ny)
        return Result<CrossSection>::failure("the field's samples do not match its grid");
    if (count < 2 || !(zTo > zFrom) || !(zFrom >= 0.0))
        return Result<CrossSection>::failure("a cross-section needs at least two planes, increasing from a non-negative distance");
    auto made = paddedSpectrum(input, padding, pool, maxSamples);
    if (!made) return Result<CrossSection>::failure(made.message());
    const PaddedSpectrum& sp = made.value();
    const std::size_t gx = sp.gx, gy = sp.gy;
    const double dz = (zTo - zFrom) / static_cast<double>(count - 1);
    const double inverseLambda2 = 1.0 / (sp.lambda * sp.lambda);
    std::vector<long> lastX(gx), lastY(gy);
    for (std::size_t i = 0; i < gx; ++i) lastX[i] = lastKeptPlane(std::abs(sp.fx[i]), sp.dfx, sp.lambda, zFrom, dz, count);
    for (std::size_t j = 0; j < gy; ++j) lastY[j] = lastKeptPlane(std::abs(sp.fy[j]), sp.dfy, sp.lambda, zFrom, dz, count);
    // Row y = 0 is sample gy/2: the inverse transform there weighs frequency j by
    // e^{2πi j cy/gy}/gy. Each plane's line spectrum Σ_j S_ij w_j e^{i kz z} is summed by chunks
    // of rows, with the planes' factors advanced by multiplication.
    const std::size_t cy = gy / 2;
    const std::size_t chunks = std::min<std::size_t>(8, gy);
    std::vector<std::vector<dsp::Complex>> partial(chunks, std::vector<dsp::Complex>(count * gx, dsp::Complex(0.0, 0.0)));
    runChunks(chunks, pool, [&](std::size_t k) {
        std::vector<dsp::Complex>& lines = partial[k];
        std::vector<dsp::Complex> value(gx), phasor(gx), step(gx);
        std::vector<long> last(gx);
        for (std::size_t j = gy * k / chunks; j < gy * (k + 1) / chunks; ++j) {
            if (lastY[j] < 0) continue;
            const dsp::Complex weight =
                std::polar(1.0 / static_cast<double>(gy), kTwoPi * static_cast<double>((j * cy) % gy) / static_cast<double>(gy));
            long rowLast = -1;
            for (std::size_t i = 0; i < gx; ++i) {
                const double w = inverseLambda2 - sp.fx[i] * sp.fx[i] - sp.fy[j] * sp.fy[j];
                last[i] = w < 0.0 ? -1 : std::min(lastX[i], lastY[j]);
                if (last[i] < 0) {
                    value[i] = phasor[i] = step[i] = dsp::Complex(0.0, 0.0);
                    continue;
                }
                const double kz = kTwoPi * std::sqrt(w);
                value[i] = sp.values[i + gx * j] * weight;
                phasor[i] = std::polar(1.0, kz * zFrom);
                step[i] = std::polar(1.0, kz * dz);
                rowLast = std::max(rowLast, last[i]);
            }
            for (long q = 0; q <= rowLast; ++q) {
                dsp::Complex* line = lines.data() + static_cast<std::size_t>(q) * gx;
                for (std::size_t i = 0; i < gx; ++i) {
                    if (q <= last[i]) line[i] += value[i] * phasor[i];
                    phasor[i] *= step[i];
                }
            }
        }
    });
    CrossSection out;
    out.nx = input.nx;
    out.nz = count;
    out.dx = input.dx;
    out.x0 = input.x(0);
    out.z.resize(count);
    out.irradiance.assign(count * input.nx, 0.0);
    out.model = statement(PropagationMethod::AngularSpectrum);
    const dsp::FftPlan rowPlan(gx);
    const std::size_t ox = gx / 2 - input.nx / 2;
    runChunks(count, pool, [&](std::size_t q) {
        std::vector<dsp::Complex> line(gx, dsp::Complex(0.0, 0.0)), scratch(rowPlan.scratchSize());
        for (std::size_t k = 0; k < chunks; ++k)
            for (std::size_t i = 0; i < gx; ++i) line[i] += partial[k][q * gx + i];
        rowPlan.inverse(line.data(), scratch.data());
        // The inverse transform divides by gx; the 1/gy and the row's weight are in the sums.
        out.z[q] = zFrom + dz * static_cast<double>(q);
        for (std::size_t i = 0; i < input.nx; ++i) out.irradiance[q * input.nx + i] = std::norm(line[i + ox]);
    });
    return out;
}

}  // namespace resonant::optics
