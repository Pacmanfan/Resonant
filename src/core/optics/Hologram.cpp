#include "optics/Hologram.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>

namespace resonant::optics {

namespace {

constexpr double kTwoPi = 6.283185307179586476925286766559;

std::string format(const char* f, double a = 0.0, double b = 0.0, double c = 0.0, double d = 0.0) {
    char buffer[512];
    std::snprintf(buffer, sizeof buffer, f, a, b, c, d);
    return buffer;
}

double wrapPositive(double p) {
    double v = std::fmod(p, kTwoPi);
    if (v < 0.0) v += kTwoPi;
    if (v >= kTwoPi) v -= kTwoPi;
    return v;
}

double pictureAt(const HologramPicture& p, double u, double v) {
    // (u, v) in pixels, the centre of pixel k at k; clamped at the edges.
    u = std::clamp(u, 0.0, static_cast<double>(p.width - 1));
    v = std::clamp(v, 0.0, static_cast<double>(p.height - 1));
    const std::size_t i0 = std::min(static_cast<std::size_t>(u), p.width > 1 ? p.width - 2 : 0);
    const std::size_t j0 = std::min(static_cast<std::size_t>(v), p.height > 1 ? p.height - 2 : 0);
    const std::size_t i1 = std::min(i0 + 1, p.width - 1), j1 = std::min(j0 + 1, p.height - 1);
    const double a = u - static_cast<double>(i0), b = v - static_cast<double>(j0);
    const auto at = [&](std::size_t i, std::size_t j) { return p.values[i + p.width * j]; };
    return (1 - a) * (1 - b) * at(i0, j0) + a * (1 - b) * at(i1, j0) + (1 - a) * b * at(i0, j1) + a * b * at(i1, j1);
}

// The complex hologram: √T e^{iψ} (ψ seeded) transformed back to the element and divided by the
// incident light; scaled so that 99 % of the incident power meets |t| ≤ 1, the rest clipped to
// |t| = 1 (its phase kept). Returns the clipped share of the incident power.
Result<std::vector<Amplitude>> complexHologram(const WaveDesignProblem& problem, unsigned seed, compute::ThreadPool* pool,
                                               double& clippedShare) {
    using R = Result<std::vector<Amplitude>>;
    const std::size_t n = problem.input.nx;
    std::vector<Amplitude> e(n * n);
    std::mt19937 gen(seed);
    std::uniform_real_distribution<double> phase(0.0, kTwoPi);
    for (std::size_t q = 0; q < e.size(); ++q) e[q] = std::polar(std::sqrt(std::max(0.0, problem.target[q])), phase(gen));
    auto t = waveDesignTransmission(problem, e, pool);
    if (!t) return R::failure(t.message());
    std::vector<Amplitude> cells = t.take();
    // The scale from the power-weighted 99th percentile of |t|.
    std::vector<std::pair<double, double>> m;  // |t|, the incident power of the cell
    double total = 0.0;
    for (std::size_t q = 0; q < cells.size(); ++q) {
        const double w = std::norm(problem.input.u[q]);
        if (std::abs(cells[q]) > 0.0) m.push_back({std::abs(cells[q]), w});
        total += w;
    }
    if (m.empty() || !(total > 0.0)) return R::failure("the complex hologram carries no light");
    std::sort(m.begin(), m.end());
    double sum = 0.0, quantile = m.back().first;
    for (const auto& [a, w] : m) {
        sum += w;
        if (sum >= 0.99 * total) {
            quantile = a;
            break;
        }
    }
    if (!(quantile > 0.0)) return R::failure("the complex hologram carries no light");
    clippedShare = 0.0;
    for (std::size_t q = 0; q < cells.size(); ++q) {
        Amplitude c = cells[q] / quantile;
        if (std::abs(c) > 1.0) {
            clippedShare += std::norm(problem.input.u[q]);
            c /= std::abs(c);
        }
        cells[q] = c;
    }
    clippedShare /= total;
    return cells;
}

}  // namespace

std::string hologramEncodingId(HologramEncoding e) {
    switch (e) {
    case HologramEncoding::Phase: return "phase";
    case HologramEncoding::Complex: return "complex";
    case HologramEncoding::AmplitudeOnly: return "amplitude";
    }
    return "phase";
}

Result<HologramEncoding> hologramEncodingFromId(const std::string& id) {
    if (id == "phase") return HologramEncoding::Phase;
    if (id == "complex") return HologramEncoding::Complex;
    if (id == "amplitude") return HologramEncoding::AmplitudeOnly;
    return Result<HologramEncoding>::failure("the encoding is phase, complex or amplitude, not '" + id + "'");
}

Result<std::vector<double>> hologramTarget(const HologramPicture& picture, const HologramPlacement& placement,
                                           const WaveOutputGrid& grid) {
    using R = Result<std::vector<double>>;
    if (picture.width == 0 || picture.height == 0 || picture.values.size() != picture.width * picture.height)
        return R::failure("the picture's values do not match its size");
    if (picture.width > 8192 || picture.height > 8192) return R::failure("the picture is larger than 8192 pixels a side");
    double peak = 0.0;
    for (double v : picture.values) {
        if (!(v >= 0.0) || !std::isfinite(v)) return R::failure("the picture's values are finite and not negative");
        peak = std::max(peak, v);
    }
    if (!(peak > 0.0)) return R::failure("the picture is dark: there is nothing to reconstruct");
    if (!(placement.width > 0.0) || !(placement.height > 0.0)) return R::failure("the picture needs a positive width and height");
    if (grid.nx == 0 || grid.ny == 0 || !(grid.dx > 0.0) || !(grid.dy > 0.0)) return R::failure("the output grid is empty");
    const double left = grid.x(0) - 0.5 * grid.dx, right = grid.x(grid.nx - 1) + 0.5 * grid.dx;
    const double bottom = grid.y(0) - 0.5 * grid.dy, top = grid.y(grid.ny - 1) + 0.5 * grid.dy;
    const double x0 = placement.centreX - 0.5 * placement.width, x1 = placement.centreX + 0.5 * placement.width;
    const double y0 = placement.centreY - 0.5 * placement.height, y1 = placement.centreY + 0.5 * placement.height;
    if (x0 < left - 1e-12 || x1 > right + 1e-12 || y0 < bottom - 1e-12 || y1 > top + 1e-12)
        return R::failure(format("the picture (%.3g × %.3g mm) leaves the reconstruction window of %.3g × %.3g mm", placement.width * 1e3,
                                 placement.height * 1e3, (right - left) * 1e3, (top - bottom) * 1e3));
    std::vector<double> t(grid.nx * grid.ny, 0.0);
    const int k = 4;
    double tPeak = 0.0;
    for (std::size_t j = 0; j < grid.ny; ++j)
        for (std::size_t i = 0; i < grid.nx; ++i) {
            double sum = 0.0;
            for (int b = 0; b < k; ++b)
                for (int a = 0; a < k; ++a) {
                    const double x = grid.x(i) + ((a + 0.5) / k - 0.5) * grid.dx;
                    const double y = grid.y(j) + ((b + 0.5) / k - 0.5) * grid.dy;
                    if (x < x0 || x >= x1 || y < y0 || y >= y1) continue;
                    const double u = (x - x0) / placement.width * static_cast<double>(picture.width) - 0.5;
                    const double v = (y - y0) / placement.height * static_cast<double>(picture.height) - 0.5;
                    sum += pictureAt(picture, u, v);
                }
            t[i + grid.nx * j] = sum / (k * k);
            tPeak = std::max(tPeak, t[i + grid.nx * j]);
        }
    if (!(tPeak > 0.0)) return R::failure("the picture covers no cell of the output grid");
    for (double& v : t) v /= tPeak;
    return t;
}

const std::vector<HologramAlgorithmInfo>& hologramAlgorithms() {
    static const std::vector<HologramAlgorithmInfo> list = {
        {"gerchberg-saxton", "Gerchberg-Saxton (iterative Fourier transform)",
         "The light is carried between the element and the picture's plane and back; in the picture's plane its amplitude is replaced "
         "by the picture's (its phase kept), at the element its amplitude by the incident light's. Fourier and Fresnel holograms; "
         "with amplitude freedom outside the picture (mixed-region amplitude freedom).",
         {"phase"}, true, ""},
        {"adjoint-gradient", "Adjoint gradient (L-BFGS)",
         "The squared error between the picture and the light, minimized over the phase with its exact gradient from one forward and "
         "one adjoint transform.",
         {"phase"}, true, ""},
        {"auto", "Gerchberg-Saxton, then the adjoint gradient", "The iterative Fourier transform, refined by the adjoint gradient.",
         {"phase"}, true, ""},
        {"direct", "Direct (one transform back)",
         "The picture's amplitude with a random phase carried back to the element once: the complex hologram, or its real part on a "
         "bias as an amplitude hologram. No iteration: the reconstruction is exact for an ideal complex modulator, apart from the "
         "clipped light.",
         {"complex", "amplitude"}, true, ""},
        {"hybrid-input-output", "Phase retrieval (hybrid input-output)",
         "Fienup's input-output feedback for phase retrieval, behind the same interface.", {"phase"}, false,
         "a later increment of the holography subsystem"},
        {"multi-plane", "Multi-plane optimization",
         "Pictures in several planes, or under several conditions, from one element.", {"phase"}, false,
         "a hologram here forms one picture in one plane; two pictures in two planes (or at two angles or two wavelengths) are "
         "designed jointly by WaveConditions (the two-pictures goal); three or more planes are not offered"},
    };
    return list;
}

Result<WaveDesignValidation> reconstructHologram(const WaveDesignProblem& problem, const std::vector<Amplitude>& transmission,
                                                 const HologramCondition& condition, std::size_t upsample, std::size_t padding,
                                                 compute::ThreadPool* pool, bool acceptUnreliable) {
    using R = Result<WaveDesignValidation>;
    if (Status ok = validateWaveDesignProblem(problem); !ok) return R::failure(ok.message());
    const std::size_t n = problem.input.nx;
    if (transmission.size() != n * n) return R::failure("the transmission needs one value a cell");
    if (condition.wavelength < 0.0 || condition.distance < 0.0 || condition.phaseScale < 0.0 || !(condition.depthScale >= 0.0))
        return R::failure("the condition's wavelength, distance and scales are not negative");
    if (!(std::abs(condition.incidence) < 0.5)) return R::failure("the illumination's tilt is below 0.5 rad");
    if (upsample > 9 || (upsample && upsample % 2 == 0)) return R::failure("the reconstruction's pixels per cell are odd, 1 to 9 (0: chosen)");
    const double lambdaDesign = problem.input.wavelength;
    const double lambda = condition.wavelength > 0.0 ? condition.wavelength : lambdaDesign;
    const double scale = (condition.phaseScale > 0.0 ? condition.phaseScale : lambdaDesign / lambda) * condition.depthScale;
    std::vector<Amplitude> cells(transmission.size());
    for (std::size_t q = 0; q < cells.size(); ++q) {
        const double a = std::abs(transmission[q]);
        if (a > 1.0 + 1e-9) return R::failure("a transmission larger than 1 would add light");
        cells[q] = a > 0.0 ? std::polar(a, scale * wrapPositive(std::arg(transmission[q]))) : Amplitude(0.0, 0.0);
    }
    WaveObservation observation;
    observation.distance = condition.distance;
    std::string refusal;
    const std::vector<std::size_t> tries = upsample ? std::vector<std::size_t>{upsample} : std::vector<std::size_t>{3, 5, 7, 9};
    for (std::size_t u : tries) {
        if (!upsample && u > 3 && u * padding * n > 4096) break;
        auto field = pixelatedField(problem, cells, u);
        if (!field) return R::failure(field.message());
        // The light that meets the element, on the same pixels: what an absorbing element is judged by.
        auto lit = pixelatedField(problem, std::vector<Amplitude>(n * n, Amplitude(1.0, 0.0)), u);
        if (!lit) return R::failure(lit.message());
        const double incident = lit.value().power();
        WaveField f = field.take();
        f.wavelength = lambda;  // the same beam profile at the condition's wavelength
        if (condition.incidence != 0.0) {
            // The tilted light: a phase ramp k sin θ x across the element.
            const double kx = kTwoPi * f.index / lambda * std::sin(condition.incidence);
            for (std::size_t j = 0; j < f.ny; ++j)
                for (std::size_t i = 0; i < f.nx; ++i) f.u[i + f.nx * j] *= std::polar(1.0, kx * f.x(i));
        }
        auto v = validateTransmitted(problem, f, padding, pool, acceptUnreliable, observation);
        if (v) {
            WaveDesignValidation r = v.take();
            WaveEnergyLedger& e = r.energy;
            if (e.transmitted < incident * (1.0 - 1e-9)) {  // an absorbing element
                e.absorbed = incident - e.transmitted;
                e.incident = incident;
                r.metrics.efficiency = e.signal / incident;
                r.metrics.windowShare = e.window / incident;
            }
            return r;
        }
        refusal = v.message();
        if (refusal.find("Nyquist") == std::string::npos) break;
    }
    return R::failure(refusal);
}

Result<HologramResult> designHologram(const WaveDesignProblem& problem, const HologramSettings& settings, compute::ThreadPool* pool,
                                      const WaveDesignProgress* progress) {
    using R = Result<HologramResult>;
    const auto start = std::chrono::steady_clock::now();
    if (Status ok = validateWaveDesignProblem(problem); !ok) return R::failure(ok.message());
    HologramResult r;
    r.encoding = settings.encoding;
    const std::size_t n = problem.input.nx;
    const WaveDesignSettings& s = settings.design;
    if (settings.encoding == HologramEncoding::Phase) {
        if (s.algorithm == "direct") return R::failure("the direct algorithm makes complex and amplitude holograms, not phase-only ones");
        auto d = designPhase(problem, s, pool, progress);
        if (!d) return R::failure(d.message());
        r.design = d.take();
        r.algorithm = r.design.algorithm;
        r.phase = r.design.phase;
        r.transmission.resize(n * n);
        for (std::size_t q = 0; q < r.phase.size(); ++q) r.transmission[q] = std::polar(1.0, r.phase[q]);
        r.reconstruction = r.design.validation;
        r.statements = r.design.statements;
        r.statements.insert(r.statements.begin(),
                            "A phase-only hologram: the element changes only the light's phase (a relief), and all the light it "
                            "receives passes it.");
    } else {
        if (s.algorithm != "direct" && s.algorithm != "auto")
            return R::failure("a " + hologramEncodingId(settings.encoding) + " hologram is made by the direct algorithm, not '" +
                              s.algorithm + "'");
        r.algorithm = "direct";
        if (settings.encoding == HologramEncoding::AmplitudeOnly) {
            // The picture must clear its twin (mirrored through the axis) and the halo about the
            // axis (the picture's autocorrelation, as wide as twice the picture): in cells, its box
            // [i0, i1] × [j0, j1] about the centre may meet neither.
            const std::vector<double>& t = problem.target;
            const double peak = *std::max_element(t.begin(), t.end());
            long i0 = static_cast<long>(n), i1 = -1, j0 = static_cast<long>(n), j1 = -1;
            const long c = static_cast<long>(n / 2);
            for (std::size_t j = 0; j < n; ++j)
                for (std::size_t i = 0; i < n; ++i)
                    if (t[i + n * j] > 1e-3 * peak) {
                        i0 = std::min(i0, static_cast<long>(i) - c);
                        i1 = std::max(i1, static_cast<long>(i) - c);
                        j0 = std::min(j0, static_cast<long>(j) - c);
                        j1 = std::max(j1, static_cast<long>(j) - c);
                    }
            const long w = i1 - i0 + 1, h = j1 - j0 + 1;
            const auto meets = [&](long a0, long a1, long b0, long b1) { return i0 <= a1 && a0 <= i1 && j0 <= b1 && b0 <= j1; };
            if (meets(-w, w, -h, h) || meets(-i1, -i0, -j1, -j0))
                return R::failure("an amplitude hologram shows the picture's twin mirrored through the axis and a halo about the axis as "
                                  "wide as twice the picture: place the picture in one quadrant of the window, at least its own "
                                  "width and height from the axes");
        }
        if (progress && progress->report) progress->report(0.1, "direct");
        double clipped = 0.0;
        auto c = complexHologram(problem, s.seed, pool, clipped);
        if (!c) return R::failure(c.message());
        r.transmission = c.take();
        if (settings.encoding == HologramEncoding::AmplitudeOnly)
            for (Amplitude& a : r.transmission) a = Amplitude(0.5 * (1.0 + a.real()), 0.0);
        r.phase.resize(n * n);
        for (std::size_t q = 0; q < r.phase.size(); ++q) r.phase[q] = wrapPositive(std::arg(r.transmission[q]));
        if (progress && progress->report) progress->report(0.5, "validation");
        auto v = reconstructHologram(problem, r.transmission, {}, s.upsample, s.padding, pool);
        if (!v) return R::failure("the independent propagation was refused: " + v.message());
        r.reconstruction = v.take();
        if (settings.encoding == HologramEncoding::Complex)
            r.statements.push_back(format("A complex hologram: the element changes the light's amplitude and phase (a modulator, not "
                                          "a relief), absorbing what the picture does not need; %.2f %% of the incident light meets "
                                          "cells clipped to full transmission.",
                                          100.0 * clipped));
        else
            r.statements.push_back("An amplitude hologram: a real transmission between 0 and 1 (a mask) that shows the picture, its "
                                   "twin mirrored through the axis, and the undiffracted light focused on the axis; at most a "
                                   "sixteenth of the light reaches the picture.");
        r.statements.push_back(format("The picture's amplitude with a random phase (seed %.0f) carried back to the element once; every "
                                      "figure comes from an independent propagation of %.0f × %.0f samples: ",
                                      static_cast<double>(s.seed), static_cast<double>(r.reconstruction.gridNx),
                                      static_cast<double>(r.reconstruction.gridNy)) +
                               r.reconstruction.method + ".");
    }
    const WaveDesignMetrics& m = r.reconstruction.metrics;
    r.statements.push_back(format("Reconstruction: %.1f %% of the light in the picture, correlation %.3f, RMS error %.3f, speckle "
                                  "contrast %.3f.",
                                  100.0 * m.efficiency, m.correlation, m.rmsError, m.speckleContrast));
    if (progress && progress->report) progress->report(1.0, "done");
    r.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return r;
}

Result<HologramSensitivity> hologramSensitivity(const WaveDesignProblem& problem, const std::vector<Amplitude>& transmission,
                                                const std::string& parameter, const std::vector<double>& values,
                                                std::size_t upsample, std::size_t padding, compute::ThreadPool* pool,
                                                const std::function<double(double)>& phaseScaleOf) {
    using R = Result<HologramSensitivity>;
    if (parameter != "wavelength" && parameter != "distance" && parameter != "depth" && parameter != "incidence")
        return R::failure("the sensitivity is to the wavelength, the distance, the depth or the incidence, not '" + parameter + "'");
    if (values.empty() || values.size() > 64) return R::failure("a sensitivity takes 1 to 64 values");
    HologramSensitivity out;
    out.parameter = parameter;
    for (double value : values) {
        if (parameter != "incidence" && !(value > 0.0)) return R::failure("the sensitivity's values are positive");
        HologramCondition c;
        if (parameter == "incidence") {
            c.incidence = value;
        } else if (parameter == "wavelength") {
            c.wavelength = value;
            if (phaseScaleOf) c.phaseScale = phaseScaleOf(value);
        } else if (parameter == "distance") {
            c.distance = value;
        } else {
            c.depthScale = value;
        }
        auto v = reconstructHologram(problem, transmission, c, upsample, padding, pool, true);
        if (!v) return R::failure(v.message());
        HologramSensitivityPoint p;
        p.value = value;
        p.efficiency = v.value().metrics.efficiency;
        p.correlation = v.value().metrics.correlation;
        p.rmsError = v.value().metrics.rmsError;
        p.reliable = v.value().reliable;
        out.points.push_back(p);
    }
    return out;
}

}  // namespace resonant::optics
