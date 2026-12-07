#pragma once
// Diffraction gratings: the directions of their orders and their scalar efficiencies
// (REQ-CHAT-20261206-022, RES-WOPT-007; docs/optics/WAVE_OPTICS.md "Gratings").
//
// Convention (one convention for transmission and reflection, by the conservation of the
// tangential wave vector): angles are measured from the surface normal on the side the light
// travels into, positive towards +x, the direction of the grating vector K = 2π/d. An incident
// ray at θ_i travels towards +x when θ_i > 0; its order m leaves at θ_m with
//   transmission   n_out sin θ_m = n_in sin θ_i + m λ₀/d
//   reflection     n_in  sin θ_m = n_in sin θ_i + m λ₀/d     (m = 0 is the specular reflection)
// so that in vacuum d (sin θ_m − sin θ_i) = m λ (the prompt's section 7.2). An order with
// |sin θ_m| > 1 is evanescent: it carries no power away.
//
// Crossed and two-dimensional gratings use the vector form: the tangential wave vector of order
// (m₁, m₂) is k_t,in + m₁ K₁ + m₂ K₂; its direction cosines are (α, β) = k_t/(n k₀) and
// γ = √(1 − α² − β²), propagating when α² + β² < 1.
//
// Efficiencies are those of the thin-element (scalar, Kirchhoff) approximation: the power of each
// Fourier coefficient of the grating's transmission (or reflection) function, as a fraction of
// the light it transmits (or reflects). They hold for periods much larger than the wavelength
// (validity() says how far a grating is from that) and leave out the Fresnel losses at the
// surface and polarization; the closed forms (Goodman §4.4, O'Shea et al. ch. 2):
//   binary phase, duty D, depth φ    η₀ = 1 − 4D(1−D) sin²(φ/2),  η_m = 4 sin²(φ/2) D² sinc²(mD)
//   binary amplitude, open D         η₀ = D²,  η_m = D² sinc²(mD)
//   sinusoidal phase, peak-to-peak Δφ  η_m = J_m²(Δφ/2)
//   blazed (sawtooth to φ_max)       η_m = sinc²(m − φ_max/2π)
//   N-level staircase of a 2π blaze  η_m = sinc²(m/N) for m ≡ 1 (mod N), 0 otherwise
// with sinc(x) = sin(πx)/(πx). Any other periodic profile goes through orderEfficiencies(), which
// samples one period and transforms it.
#include "foundation/Result.h"

#include <complex>
#include <functional>
#include <string>
#include <vector>

namespace resonant::optics {

enum class GratingMode { Transmission, Reflection };

enum class GratingProfile { BinaryPhase, BinaryAmplitude, SinusoidalPhase, SinusoidalAmplitude, Blazed, Multilevel };

std::string gratingProfileId(GratingProfile profile);  // "binary-phase", ..., "multilevel"
Result<GratingProfile> gratingProfileFromId(const std::string& id);

struct LinearGrating {
    double period = 1e-6;        // d [m]
    GratingProfile profile = GratingProfile::BinaryPhase;
    double dutyCycle = 0.5;      // the raised (or open) fraction of a period, binary profiles
    double depth = 0.0;          // relief depth h [m]; the phase follows from the wavelength
    int levels = 4;              // multilevel: the number of steps of the staircase
    double modulation = 1.0;     // sinusoidal amplitude: t(x) = (1 + modulation cos Kx)/2
    GratingMode mode = GratingMode::Transmission;
};

// The phase a relief of depth h gives at λ₀ (thin element, RES-WOPT-006):
//   transmission  φ = 2π (n_structure − n_environment) h / λ₀
//   reflection    φ = 4π n_environment h cos θ_i / λ₀
double reliefPhase(double depth, double wavelength, GratingMode mode, double nStructure, double nEnvironment,
                   double incidence = 0.0);
// The depth that gives phase φ at λ₀ (the inverse of reliefPhase).
double depthForPhase(double phase, double wavelength, GratingMode mode, double nStructure, double nEnvironment,
                     double incidence = 0.0);

struct GratingOrder {
    int m = 0;
    bool propagating = false;
    double sine = 0.0;        // sin θ_m (|sine| > 1: evanescent)
    double angle = 0.0;       // θ_m [rad], when propagating
    double efficiency = 0.0;  // fraction of the transmitted (or reflected) power, scalar theory
};

struct GratingConditions {
    double wavelength = 550e-9;    // λ₀ [m]
    double incidence = 0.0;        // θ_i [rad]
    double nIncident = 1.0;        // the medium the light arrives in
    double nExit = 1.0;            // transmission: the medium it leaves into (reflection: nIncident)
    double nStructure = 1.5;       // the grating's material (transmissive relief)
};

// The phase depth of the grating's profile under the conditions (from its relief depth).
double gratingPhaseDepth(const LinearGrating& grating, const GratingConditions& conditions);

// The orders from −maxOrder to +maxOrder: direction, whether they propagate, and efficiency.
// The efficiencies of the propagating orders are renormalized only if `renormalize` is set
// (scalar theory puts power into evanescent orders too; the raw values are the default).
std::vector<GratingOrder> gratingOrders(const LinearGrating& grating, const GratingConditions& conditions, int maxOrder,
                                        bool renormalize = false);

// sin θ_m from the grating equation in the convention above.
double orderSine(int m, double period, const GratingConditions& conditions, GratingMode mode);

// The scalar efficiencies of orders −maxOrder..maxOrder of any periodic complex transmission
// t(ξ), ξ ∈ [0, 1) the position in a period, sampled `samples` times per period.
std::vector<double> orderEfficiencies(const std::function<std::complex<double>(double)>& transmission, int maxOrder,
                                      int samples = 4096);

// How well the thin-element approximation fits: period/λ (≥ 5 is comfortable, below 2 the
// scalar efficiencies may be wrong by tens of percent) and a sentence saying so.
struct ScalarValidity {
    double periodOverWavelength = 0.0;
    bool comfortable = false;
    bool unreliable = false;
    std::string statement;
};
ScalarValidity scalarValidity(double period, double wavelength);

// A crossed or two-dimensional grating: two grating vectors (period and direction in the plane).
struct GratingVector {
    double period = 1e-6;    // [m]
    double direction = 0.0;  // the angle of K from +x in the plane [rad]
};
struct CrossedOrder {
    int m1 = 0, m2 = 0;
    bool propagating = false;
    double alpha = 0.0, beta = 0.0, gamma = 0.0;  // direction cosines in the exit medium
};
// Incidence given by the incident direction cosines (αᵢ, βᵢ) in the incident medium.
std::vector<CrossedOrder> crossedGratingOrders(const GratingVector& k1, const GratingVector& k2, double wavelength,
                                               double alphaIncident, double betaIncident, double nIncident,
                                               double nExit, int maxOrder);

}  // namespace resonant::optics
