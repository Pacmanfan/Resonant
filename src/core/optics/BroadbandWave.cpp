#include "optics/BroadbandWave.h"

#include "optics/WaveSources.h"

#include <cmath>
#include <cstdio>
#include <limits>

namespace resonant::optics {

namespace {
constexpr double kPi = 3.141592653589793238462643383280;
}

Result<std::vector<IncoherentSample>> partiallyCoherentSamples(const Spectrum& spectrum, std::size_t wavelengths, double angularRadius,
                                                               std::size_t rings) {
    using R = Result<std::vector<IncoherentSample>>;
    if (!(angularRadius >= 0.0) || angularRadius > 0.5) return R::failure("the source's angular radius lies in [0, 0.5] rad");
    if (wavelengths == 0 || wavelengths > 256) return R::failure("1 to 256 wavelengths");
    if (rings > 16) return R::failure("at most 16 rings of directions");
    // The disc: the centre and ring k (1..rings) of 6k points at radius k ρ / rings; each point
    // weighs the area of the annulus it stands for (the centre: a disc of radius ρ/(2 rings)).
    struct Direction {
        double a, b, w;
    };
    std::vector<Direction> disc;
    if (angularRadius == 0.0 || rings == 0) {
        disc.push_back({0.0, 0.0, 1.0});
    } else {
        const double step = angularRadius / static_cast<double>(rings);
        const double total = kPi * angularRadius * angularRadius;
        disc.push_back({0.0, 0.0, kPi * 0.25 * step * step / total});
        for (std::size_t k = 1; k <= rings; ++k) {
            const double r = step * static_cast<double>(k);
            const double inner = r - 0.5 * step, outer = std::min(angularRadius, r + 0.5 * step);
            const double area = kPi * (outer * outer - inner * inner) / total;
            const std::size_t count = 6 * k;
            for (std::size_t q = 0; q < count; ++q) {
                const double t = 2.0 * kPi * (static_cast<double>(q) + 0.5 * static_cast<double>(k % 2)) / static_cast<double>(count);
                disc.push_back({std::sin(r) * std::cos(t), std::sin(r) * std::sin(t), area / static_cast<double>(count)});
            }
        }
        double sum = 0.0;
        for (const Direction& d : disc) sum += d.w;
        for (Direction& d : disc) d.w /= sum;
    }
    const std::vector<SpectralSample> spectral = spectralSamples(spectrum, wavelengths);
    if (spectral.size() * disc.size() > 4096) return R::failure("more than 4096 samples: use fewer wavelengths or rings");
    double total = 0.0;
    for (const SpectralSample& s : spectral) total += s.weight;
    std::vector<IncoherentSample> out;
    for (const SpectralSample& s : spectral)
        for (const Direction& d : disc) out.push_back({s.wavelength, d.a, d.b, s.weight / total * d.w});
    return out;
}

CoherenceEstimate coherenceOf(const Spectrum& spectrum, double angularRadius) {
    CoherenceEstimate c;
    const int samples = 4000;
    double mean = 0.0, square = 0.0;
    for (int k = 0; k < samples; ++k) {
        const double l = spectrum.sample((k + 0.5) / samples);
        mean += l;
        square += l * l;
    }
    mean /= samples;
    const double sigma = std::sqrt(std::max(0.0, square / samples - mean * mean));
    c.meanWavelength = mean;
    c.bandwidth = spectrum.isMonochromatic() ? 0.0 : 2.355 * sigma;
    c.coherenceLength = c.bandwidth > 0.0 ? mean * mean / c.bandwidth : 0.0;
    c.coherenceWidth = angularRadius > 0.0 ? 0.16 * mean / angularRadius : 0.0;
    char text[400];
    std::string temporal = c.bandwidth > 0.0
                               ? (std::snprintf(text, sizeof text, "coherence length λ̄²/Δλ = %.3g µm (Δλ = %.0f nm)",
                                                c.coherenceLength * 1e6, c.bandwidth * 1e9),
                                  std::string(text))
                               : std::string("one wavelength: temporally coherent");
    std::string spatial = c.coherenceWidth > 0.0
                              ? (std::snprintf(text, sizeof text,
                                               "transverse coherence width 0.16 λ̄/ρ = %.3g µm (angular radius %.3g°)",
                                               c.coherenceWidth * 1e6, angularRadius * 180.0 / kPi),
                                 std::string(text))
                              : std::string("a point or collimated source: spatially coherent");
    c.statement = "The source: " + temporal + "; " + spatial + ".";
    return c;
}

Result<std::vector<double>> incoherentSum(const std::vector<IncoherentSample>& samples,
                                          const std::function<Result<std::vector<double>>(const IncoherentSample&)>& irradiance) {
    using R = Result<std::vector<double>>;
    if (samples.empty()) return R::failure("no samples to sum");
    std::vector<double> sum;
    for (std::size_t k = 0; k < samples.size(); ++k) {
        auto i = irradiance(samples[k]);
        if (!i) {
            char where[160];
            std::snprintf(where, sizeof where, "at %.0f nm, tilted (%.4f, %.4f): ", samples[k].wavelength * 1e9, samples[k].alpha,
                          samples[k].beta);
            return R::failure(where + i.message());
        }
        const std::vector<double>& v = i.value();
        if (sum.empty()) sum.assign(v.size(), 0.0);
        if (v.size() != sum.size()) return R::failure("the samples' irradiances lie on different grids");
        for (std::size_t q = 0; q < v.size(); ++q) sum[q] += samples[k].weight * v[q];
    }
    return sum;
}

}  // namespace resonant::optics
