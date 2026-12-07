#pragma once
// Light as fields (REQ-CHAT-20261206-022, RES-WOPT-009; docs/optics/WAVE_OPTICS.md "Sources"):
// the fields a source puts on a plane, for the wave engine.
//
//   plane wave         uniform irradiance, tilted by direction cosines (α, β):
//                      U = √I exp(i k (α x + β y))
//   Gaussian beam      waist w₀ at distance z from the plane (z > 0: the waist lies beyond it):
//                      U = √(2P/π) / w(z) · exp(−r²/w(z)²) · exp(i(k r²/2R(z) − ψ(z))) (the
//                      engine's convention: a wave travelling along +z varies as e^{+ikz}, which is
//                      omitted here; R < 0 before the waist, a converging beam), w(z) = w₀√(1+(z/z_R)²), z_R = πw₀²/λ, ψ the Gouy phase
//                      (Siegman ch. 17). A beam of quality M² > 1 is represented by the embedded
//                      Gaussian with the same divergence (w₀ unchanged, λ_eff = M²λ for the
//                      spreading): stated as an approximation of a multimode beam.
//   aperture           a plane wave through an opening (disc, rectangle, slit): a sample the
//                      edge crosses takes the fraction of its area inside the opening as its
//                      amplitude (the field averaged over the sample), so it passes that fraction
//                      squared of its power.
//   Laguerre-Gaussian  the mode LG_p^l of the same beam (Siegman ch. 16; Allen et al., Phys. Rev. A
//                      45, 8185 (1992)): U = √P √(2 p!/(π (p+|l|)!)) / w · (√2 r/w)^|l| ·
//                      L_p^|l|(2r²/w²) · exp(−r²/w²) · exp(i(l θ + k r²/2R − (2p+|l|+1) ψ)):
//                      a vortex of topological charge l (the phase winds l times around the
//                      axis, which is dark for l ≠ 0) with p + 1 rings; its brightest ring for
//                      p = 0 lies at r = w √(|l|/2).
// Extended and partially coherent sources: optics/BroadbandWave (REQ-CHAT-20261206-026), an incoherent sum
// of these fields over the source's wavelengths and directions.
//
// A spectrum is a list of wavelengths with weights (their share of the power): broadband light
// is computed one wavelength at a time and summed in irradiance, never as one wavelength.
#include "optics/OpticalSpectrum.h"
#include "optics/WaveField.h"

#include <string>
#include <vector>

namespace resonant::optics {

struct WaveGrid {
    std::size_t nx = 256, ny = 256;
    double dx = 1e-6, dy = 1e-6;
    double wavelength = 550e-9;
    double index = 1.0;
};

Result<WaveField> planeWave(const WaveGrid& grid, double irradiance, double alpha = 0.0, double beta = 0.0);

struct GaussianBeam {
    double power = 1e-3;          // [W]
    double waist = 0.5e-3;        // w₀, the 1/e² intensity radius [m]
    double waistDistance = 0.0;   // where the waist lies, measured from the plane along +z [m]
    double beamQuality = 1.0;     // M²
    double centreX = 0.0, centreY = 0.0;
};
Result<WaveField> gaussianBeam(const WaveGrid& grid, const GaussianBeam& beam);
// The 1/e² radius a Gaussian beam has at distance z from its waist.
double gaussianRadius(const GaussianBeam& beam, double wavelengthInMedium, double z);

struct LaguerreGaussBeam {
    double power = 1e-3;         // [W]
    double waist = 0.5e-3;       // w₀ of the fundamental Gaussian [m]
    int radialIndex = 0;         // p ≥ 0
    int azimuthalIndex = 1;      // l: the topological charge
    double waistDistance = 0.0;  // where the waist lies, measured from the plane along +z [m]
    double centreX = 0.0, centreY = 0.0;
};
Result<WaveField> laguerreGaussBeam(const WaveGrid& grid, const LaguerreGaussBeam& beam);
// The generalized Laguerre polynomial L_p^a(x) (the three-term recurrence).
double laguerrePolynomial(int p, double a, double x);

enum class ApertureShape { Disc, Rectangle, Slit };
struct Aperture {
    ApertureShape shape = ApertureShape::Disc;
    double width = 1e-3;   // disc: the diameter; rectangle and slit: along x [m]
    double height = 1e-3;  // rectangle: along y; a slit is unlimited along y
};
// The aperture's transmission (0..1: the fraction of each sample inside the opening) times `field`.
void applyAperture(WaveField& field, const Aperture& aperture);

struct SpectralSample {
    double wavelength = 550e-9;  // [m]
    double weight = 1.0;         // share of the power
};
// The wavelengths a wave calculation computes for an engine spectrum (optics/OpticalSpectrum):
// a line spectrum's lines with their shares; a continuous one by n wavelengths at the midpoints
// of n equal shares of its power (stratified quantiles), each weighing 1/n.
std::vector<SpectralSample> spectralSamples(const Spectrum& spectrum, std::size_t n);

}  // namespace resonant::optics
