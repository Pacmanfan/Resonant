#pragma once
// Measurements on a computed field (REQ-CHAT-20261206-024, RES-WOPT-009, prompt §29.5;
// docs/optics/WAVE_OPTICS.md "Vortices"): what a demonstration or a test reads off the light the
// engine propagated, never off a formula.
//
//   phase winding     the phase steps around a circle, each wrapped to (−π, π], summed and
//                     divided by 2π: the topological charge of the vortices the circle
//                     encloses (an integer wherever the field does not vanish on the circle;
//                     Nye & Berry 1974). The field is read by bilinear interpolation of its
//                     complex samples.
//   radial profile    the irradiance averaged over rings of equal width about a centre: a
//                     vortex's dark core and its bright ring (a ring narrower than the grid,
//                     holding no sample, takes the field interpolated on its circle).
//   azimuthal         the field on rings about a centre decomposed into the harmonics e^{imθ}
//   spectrum          (the spiral spectrum of Molina-Terriza, Torres & Torner, Phys. Rev. Lett.
//                     88, 013601 (2002)): the share of the power each charge m carries. Free
//                     propagation does not change it, so it can be read in any plane; a perfect
//                     vortex of charge l has all its power in m = l, a staircase of L levels
//                     sinc²(1/L) of it.
//   centroid          the irradiance-weighted centre of the light.
#include "foundation/Result.h"
#include "optics/WaveField.h"

#include <cstddef>
#include <vector>

namespace resonant::optics {

// The complex amplitude at (x, y) by bilinear interpolation (0 outside the grid).
Amplitude sampleField(const WaveField& field, double x, double y);

struct PhaseWinding {
    double winding = 0.0;           // Σ wrapped phase steps / 2π
    int charge = 0;                 // its nearest integer
    double radius = 0.0;            // [m]
    std::size_t points = 0;
    double weakest = 0.0;           // the smallest |U| on the circle relative to its mean
    std::vector<double> angle;      // [rad], 0..2π
    std::vector<double> phase;      // the unwrapped phase along the circle [rad], starting at 0
};
Result<PhaseWinding> phaseWinding(const WaveField& field, double centreX, double centreY, double radius,
                                  std::size_t points = 360);

struct RadialProfile {
    std::vector<double> radius;      // the rings' mid radii [m]
    std::vector<double> irradiance;  // their mean irradiance [W/m²]
    double peakRadius = 0.0;         // the brightest ring, refined by a parabola [m]
    double peakIrradiance = 0.0;
    double centreIrradiance = 0.0;   // at the centre, interpolated [W/m²]
};
Result<RadialProfile> radialProfile(const WaveField& field, double centreX, double centreY, double maxRadius, std::size_t bins);

// The power in each harmonic m = −angles/2 .. angles/2 − 1 over the disc of maxRadius: rings of
// equal width, each sampled at `angles` points (bilinear), c_m(r) = (1/M) Σ U(r, θ_k) e^{−imθ_k},
// P_m = Σ_rings 2π r Δr |c_m(r)|².
struct AzimuthalSpectrum {
    std::vector<int> charge;
    std::vector<double> power;  // [W]
    double total = 0.0;         // Σ P_m: the power on the disc
    double share(int m) const;  // P_m / total (0 for a charge outside the spectrum)
};
Result<AzimuthalSpectrum> azimuthalSpectrum(const WaveField& field, double centreX, double centreY, double maxRadius,
                                            std::size_t rings = 64, std::size_t angles = 256);

void irradianceCentroid(const WaveField& field, double& x, double& y);

}  // namespace resonant::optics
