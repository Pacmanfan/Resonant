#include "optics/GratingOptics.h"

#include "dsp/FourierTransform.h"

#include <cmath>

namespace resonant::optics {

namespace {

constexpr double kPi = 3.141592653589793238462643383280;
constexpr double kTwoPi = 2.0 * kPi;

double sinc(double x) {
    if (std::abs(x) < 1e-12) return 1.0;
    return std::sin(kPi * x) / (kPi * x);
}

// The power of order m of an N-level staircase whose level k has phase φk/N:
// |c_m|² = sinc²(m/N) · |(1/N) Σ_k e^{ikψ}|², ψ = (φ − 2πm)/N.
double staircaseEfficiency(int m, int levels, double phase) {
    const double n = static_cast<double>(levels);
    const double psi = (phase - kTwoPi * static_cast<double>(m)) / n;
    const double half = std::sin(psi / 2.0);
    double array;
    if (std::abs(half) < 1e-12)
        array = 1.0;
    else
        array = std::pow(std::sin(n * psi / 2.0) / (n * half), 2.0);
    return sinc(static_cast<double>(m) / n) * sinc(static_cast<double>(m) / n) * array;
}

double profileEfficiency(const LinearGrating& g, int m, double phase) {
    const double D = g.dutyCycle;
    switch (g.profile) {
    case GratingProfile::BinaryPhase: {
        const double s2 = std::pow(std::sin(phase / 2.0), 2.0);
        if (m == 0) return 1.0 - 4.0 * D * (1.0 - D) * s2;
        return 4.0 * s2 * D * D * std::pow(sinc(m * D), 2.0);
    }
    case GratingProfile::BinaryAmplitude:
        return D * D * std::pow(sinc(m * D), 2.0);
    case GratingProfile::SinusoidalPhase:
        return std::pow(std::cyl_bessel_j(static_cast<double>(std::abs(m)), phase / 2.0), 2.0);
    case GratingProfile::SinusoidalAmplitude:
        if (m == 0) return 0.25;
        if (std::abs(m) == 1) return g.modulation * g.modulation / 16.0;
        return 0.0;
    case GratingProfile::Blazed:
        return std::pow(sinc(static_cast<double>(m) - phase / kTwoPi), 2.0);
    case GratingProfile::Multilevel:
        return staircaseEfficiency(m, std::max(1, g.levels), phase);
    }
    return 0.0;
}

}  // namespace

std::string gratingProfileId(GratingProfile profile) {
    switch (profile) {
    case GratingProfile::BinaryPhase: return "binary-phase";
    case GratingProfile::BinaryAmplitude: return "binary-amplitude";
    case GratingProfile::SinusoidalPhase: return "sinusoidal-phase";
    case GratingProfile::SinusoidalAmplitude: return "sinusoidal-amplitude";
    case GratingProfile::Blazed: return "blazed";
    case GratingProfile::Multilevel: return "multilevel";
    }
    return "binary-phase";
}

Result<GratingProfile> gratingProfileFromId(const std::string& id) {
    for (GratingProfile p : {GratingProfile::BinaryPhase, GratingProfile::BinaryAmplitude, GratingProfile::SinusoidalPhase,
                             GratingProfile::SinusoidalAmplitude, GratingProfile::Blazed, GratingProfile::Multilevel})
        if (gratingProfileId(p) == id) return p;
    return Result<GratingProfile>::failure("unknown grating profile '" + id +
                                           "' (binary-phase, binary-amplitude, sinusoidal-phase, sinusoidal-amplitude, "
                                           "blazed, multilevel)");
}

double reliefPhase(double depth, double wavelength, GratingMode mode, double nStructure, double nEnvironment,
                   double incidence) {
    if (mode == GratingMode::Transmission) return kTwoPi * (nStructure - nEnvironment) * depth / wavelength;
    return 2.0 * kTwoPi * nEnvironment * depth * std::cos(incidence) / wavelength;
}

double depthForPhase(double phase, double wavelength, GratingMode mode, double nStructure, double nEnvironment,
                     double incidence) {
    if (mode == GratingMode::Transmission) return phase * wavelength / (kTwoPi * (nStructure - nEnvironment));
    return phase * wavelength / (2.0 * kTwoPi * nEnvironment * std::cos(incidence));
}

double gratingPhaseDepth(const LinearGrating& grating, const GratingConditions& c) {
    // A transmissive relief faces the exit medium, which fills its grooves; a reflective one the
    // incident medium.
    const double environment = grating.mode == GratingMode::Transmission ? c.nExit : c.nIncident;
    return reliefPhase(grating.depth, c.wavelength, grating.mode, c.nStructure, environment, c.incidence);
}

double orderSine(int m, double period, const GratingConditions& c, GratingMode mode) {
    const double nOut = mode == GratingMode::Transmission ? c.nExit : c.nIncident;
    return (c.nIncident * std::sin(c.incidence) + static_cast<double>(m) * c.wavelength / period) / nOut;
}

std::vector<GratingOrder> gratingOrders(const LinearGrating& grating, const GratingConditions& conditions, int maxOrder,
                                        bool renormalize) {
    std::vector<GratingOrder> orders;
    const double phase = gratingPhaseDepth(grating, conditions);
    double propagatingSum = 0.0;
    for (int m = -maxOrder; m <= maxOrder; ++m) {
        GratingOrder o;
        o.m = m;
        o.sine = orderSine(m, grating.period, conditions, grating.mode);
        o.propagating = std::abs(o.sine) < 1.0;
        o.angle = o.propagating ? std::asin(o.sine) : 0.0;
        o.efficiency = profileEfficiency(grating, m, phase);
        if (o.propagating) propagatingSum += o.efficiency;
        orders.push_back(o);
    }
    if (renormalize && propagatingSum > 0.0)
        for (GratingOrder& o : orders) o.efficiency = o.propagating ? o.efficiency / propagatingSum : 0.0;
    return orders;
}

std::vector<double> orderEfficiencies(const std::function<std::complex<double>(double)>& transmission, int maxOrder,
                                      int samples) {
    const std::size_t n = static_cast<std::size_t>(std::max(samples, 2 * maxOrder + 1));
    std::vector<dsp::Complex> period(n);
    for (std::size_t k = 0; k < n; ++k) period[k] = transmission((static_cast<double>(k) + 0.5) / static_cast<double>(n));
    dsp::FftPlan(n).forward(period);
    std::vector<double> out;
    for (int m = -maxOrder; m <= maxOrder; ++m) {
        const std::size_t bin = static_cast<std::size_t>((m % static_cast<long>(n) + static_cast<long>(n)) % static_cast<long>(n));
        out.push_back(std::norm(period[bin] / static_cast<double>(n)));
    }
    return out;
}

ScalarValidity scalarValidity(double period, double wavelength) {
    ScalarValidity v;
    v.periodOverWavelength = period / wavelength;
    v.comfortable = v.periodOverWavelength >= 5.0;
    v.unreliable = v.periodOverWavelength < 2.0;
    char text[400];
    if (v.comfortable)
        std::snprintf(text, sizeof text,
                      "The period is %.3g wavelengths: the scalar (thin-element) efficiencies are a good approximation.",
                      v.periodOverWavelength);
    else if (!v.unreliable)
        std::snprintf(text, sizeof text,
                      "The period is only %.3g wavelengths: the scalar efficiencies are approximate (errors of several "
                      "percent; a rigorous electromagnetic model would be needed for precise values). The order "
                      "directions are exact.",
                      v.periodOverWavelength);
    else
        std::snprintf(text, sizeof text,
                      "The period is %.3g wavelengths, below two: scalar efficiencies may be wrong by tens of percent "
                      "and depend on polarization, which this model does not describe. The order directions are exact.",
                      v.periodOverWavelength);
    v.statement = text;
    return v;
}

std::vector<CrossedOrder> crossedGratingOrders(const GratingVector& k1, const GratingVector& k2, double wavelength,
                                               double alphaIncident, double betaIncident, double nIncident,
                                               double nExit, int maxOrder) {
    std::vector<CrossedOrder> out;
    for (int m1 = -maxOrder; m1 <= maxOrder; ++m1)
        for (int m2 = -maxOrder; m2 <= maxOrder; ++m2) {
            // Tangential wave vector in units of k₀.
            const double tx = nIncident * alphaIncident + m1 * wavelength / k1.period * std::cos(k1.direction) +
                              m2 * wavelength / k2.period * std::cos(k2.direction);
            const double ty = nIncident * betaIncident + m1 * wavelength / k1.period * std::sin(k1.direction) +
                              m2 * wavelength / k2.period * std::sin(k2.direction);
            CrossedOrder o;
            o.m1 = m1;
            o.m2 = m2;
            o.alpha = tx / nExit;
            o.beta = ty / nExit;
            const double t2 = o.alpha * o.alpha + o.beta * o.beta;
            o.propagating = t2 < 1.0;
            o.gamma = o.propagating ? std::sqrt(1.0 - t2) : 0.0;
            out.push_back(o);
        }
    return out;
}

}  // namespace resonant::optics
