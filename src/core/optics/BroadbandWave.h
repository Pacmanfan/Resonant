#pragma once
// Broadband and partially coherent light in the wave engine (REQ-CHAT-20261206-026, RES-WOPT-009
// for extended sources, prompt §10; docs/optics/WAVE_OPTICS.md "Broadband and partially coherent
// light"): white light is never one wavelength, and an LED or the sun is never a point.
//
// The model (Born & Wolf, Principles of Optics, §10.4; Goodman, Statistical Optics, §5.5): a
// spatially incoherent source of angular radius ρ and spectrum S is a set of mutually incoherent
// plane waves, one per wavelength and direction within the source's disc; each is propagated
// coherently and their irradiances are summed with their shares of the power. The sum is exact
// for a source whose points are mutually incoherent (an LED's die, a lamp, the sun), up to the
// sampling of its spectrum and of its disc; it carries no phase (a sum of irradiances has none)
// and does not claim one. The wavelengths are the spectrum's quantiles (optics/WaveSources'
// spectralSamples); the directions the disc's centre and rings of 6k points at radii k ρ / rings,
// each weighing its share of the disc's area.
//
// The coherence a source keeps (stated with the result): its coherence length λ̄²/Δλ (Δλ the
// spectrum's RMS width times 2.355, the FWHM of a Gaussian of that width) and its transverse
// coherence width 0.16 λ̄/ρ, over which the degree of coherence stays above 0.88 (the van Cittert–
// Zernike theorem for a uniform disc, Born & Wolf §10.4.2). Structures wider than the coherence
// width see the source's angular extent blur their pattern; that blur is what the sum computes.
#include "foundation/Result.h"
#include "optics/OpticalSpectrum.h"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace resonant::optics {

struct IncoherentSample {
    double wavelength = 550e-9;      // vacuum [m]
    double alpha = 0.0, beta = 0.0;  // the plane wave's tilt as direction cosines (x, y) about the source's axis
    double weight = 1.0;             // its share of the power (the samples sum to 1)
};

// The samples of a source: `wavelengths` quantiles of its spectrum (a line spectrum: its lines)
// times its disc of angular radius ρ in `rings` rings (ρ = 0 or rings = 0: one direction, a point
// or collimated source). At most 4096 samples.
Result<std::vector<IncoherentSample>> partiallyCoherentSamples(const Spectrum& spectrum, std::size_t wavelengths,
                                                               double angularRadius, std::size_t rings);

struct CoherenceEstimate {
    double meanWavelength = 0.0;   // [m]
    double bandwidth = 0.0;        // Δλ [m] (0 for one line)
    double coherenceLength = 0.0;  // λ̄²/Δλ [m] (infinite for one line: 0 is reported, with a statement)
    double coherenceWidth = 0.0;   // 0.16 λ̄/ρ [m] (0 for a point or collimated source: fully coherent)
    std::string statement;
};
CoherenceEstimate coherenceOf(const Spectrum& spectrum, double angularRadius);

// The incoherent sum Σ w_k I_k of the irradiances `irradiance` computes for each sample on one grid
// (every sample's result must have the same size); refused on the first failure, naming the sample.
Result<std::vector<double>> incoherentSum(const std::vector<IncoherentSample>& samples,
                                          const std::function<Result<std::vector<double>>(const IncoherentSample&)>& irradiance);

}  // namespace resonant::optics
