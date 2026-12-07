#pragma once
// Propagation of scalar fields between parallel planes (REQ-CHAT-20261206-022, RES-WOPT-004,
// RES-WOPT-005, ADR-000338 decisions 1 and 3; docs/optics/WAVE_OPTICS.md).
//
// Methods (Goodman, Introduction to Fourier Optics, 3rd ed., ch. 3-4; Voelz, Computational
// Fourier Optics, ch. 5; Matsushima & Shimobaba, Opt. Express 17, 19662 (2009)):
//   angular spectrum         U(z) = F⁻¹{ F{U₀} · exp(i 2π z √(1/λ² − fx² − fy²)) }: exact for
//                            scalar waves (evanescent components decay); band-limited to the
//                            frequencies the window can carry at that distance (Matsushima &
//                            Shimobaba), the input padded so that the spreading light stays in
//                            the window. Output on the input's grid.
//   Fresnel transfer function  the same with the paraxial kernel exp(ikz) exp(−iπλz(fx²+fy²)).
//                            Adequately sampled for dx ≥ λz/L (short distances).
//   Fresnel single transform  U(x₂) = e^{ikz}/(iλz) e^{ikx₂²/2z} F{U₀ e^{ikx₁²/2z}} at the
//                            scaled pitch dx₂ = λz/(N dx₁), centred on the axis. Adequately
//                            sampled for dx ≤ λz/L (long distances).
//   Fraunhofer               the single transform without the input chirp, valid when the
//                            Fresnel number a²/(λz) is small.
// λ is the wavelength in the medium (λ₀/n) throughout.
//
// Before computing, every request is checked (RES-WOPT-005): the input's sampling (the power
// near its Nyquist frequency), the method's own sampling condition, the band limit and the
// guard band against wrap-around, the paraxial phase error of the Fresnel methods, the far-field
// condition of Fraunhofer, and the memory. A request that fails a check is refused with the
// failed condition and the change that fixes it, unless the caller accepts an unreliable result,
// which is then marked so. Nothing returns a plausible picture from an invalid calculation.
#include "optics/WaveField.h"

#include <optional>
#include <string>
#include <vector>

namespace resonant::compute {
class ThreadPool;
}

namespace resonant::optics {

enum class PropagationMethod { Recommended, AngularSpectrum, FresnelTransferFunction, FresnelSingleTransform, Fraunhofer };

// "recommended", "angular-spectrum", "fresnel-transfer-function", "fresnel-single-transform",
// "fraunhofer"; and back.
std::string propagationMethodId(PropagationMethod method);
std::string propagationMethodName(PropagationMethod method);  // for people: "angular spectrum"
std::optional<PropagationMethod> propagationMethodFromId(const std::string& id);

struct PropagationRequest {
    double distance = 0.0;  // z [m]; negative propagates backwards (angular spectrum and Fresnel TF only)
    PropagationMethod method = PropagationMethod::Recommended;
    // The computational grid of the transfer-function methods as a multiple of the input grid:
    // 0 chooses the smallest that holds the spreading light, 1 means none.
    std::size_t padding = 0;
    bool keepPadding = false;       // return the padded window instead of the input's
    bool acceptUnreliable = false;  // compute a request that fails a check, marked unreliable
    std::size_t maxSamples = std::size_t(1) << 24;  // the largest grid allowed (16 M samples, 256 MB a buffer)
    compute::ThreadPool* pool = nullptr;
};

struct PropagationCheck {
    std::string id;      // "input-sampling", "band-limit", "wrap-around", "kernel-sampling", "paraxial", "far-field", "memory"
    bool passed = true;
    std::string detail;  // the numbers, and the change that fixes a failure
};

struct PropagationDiagnostics {
    double fresnelNumber = 0.0;          // a²/(λ|z|), a the half-width holding all but 10⁻⁴ of the power
    double criticalDistance = 0.0;       // N dx²/λ: where the transfer function and impulse response trade places [m]
    double nyquistPowerFraction = 0.0;   // input power within 10 % of the Nyquist frequency
    double bandLimitPowerFraction = 0.0; // power removed by the angular-spectrum band limit
    double inputPower = 0.0, outputPower = 0.0;  // [W]
    double outsideWindowPower = 0.0;     // power that ended outside the returned window [W]
    std::size_t gridNx = 0, gridNy = 0;  // the computational grid
    double memoryBytes = 0.0;            // its buffers
    double outputPitchX = 0.0, outputPitchY = 0.0;  // [m]
    std::vector<PropagationCheck> checks;
    bool reliable = true;
};

struct PropagationResult {
    WaveField field;  // at z + distance
    PropagationMethod method = PropagationMethod::AngularSpectrum;
    WaveModelStatement model;
    std::string choice;  // why this method was chosen, when it was recommended
    PropagationDiagnostics diagnostics;
    double seconds = 0.0;
};

struct PropagationRecommendation {
    PropagationMethod method = PropagationMethod::AngularSpectrum;
    std::size_t padding = 1;  // for the transfer-function methods
    double fresnelNumber = 0.0;
    std::string reason;       // why, with the numbers
};

// The method the physics and the sampling call for at this distance (RES-WOPT-004).
PropagationRecommendation recommendPropagation(const WaveField& input, double distance,
                                               std::size_t maxSamples = std::size_t(1) << 24);

Result<PropagationResult> propagate(const WaveField& input, const PropagationRequest& request);

// The far field as directions: the field's angular spectrum A(fx, fy) = ∫∫ U e^{−i2π(fx x + fy y)}
// dx dy, given as the power in each cell of direction cosines α = λfx, β = λfy (λ in the medium).
// The directions are exact (no paraxial approximation): the far field of a structure at infinity,
// as a lens of any size or a distant screen sees its orders. By Parseval the cells sum to the
// field's power; cells with α² + β² ≥ 1 are evanescent and reported apart. Scalar: no
// obliquity factor. The input is zero-padded `padding` times for a finer angular resolution.
struct DirectionSpectrum {
    std::size_t nx = 0, ny = 0;
    double dAlpha = 0.0, dBeta = 0.0;  // the cell size in direction cosines
    double wavelength = 0.0;           // vacuum wavelength [m]
    double index = 1.0;
    std::vector<double> power;         // [W] per cell, row-major, the centre cell (nx/2, ny/2) on the axis
    double evanescentPower = 0.0;      // [W]
    double alpha(std::size_t i) const { return (static_cast<double>(i) - static_cast<double>(nx / 2)) * dAlpha; }
    double beta(std::size_t j) const { return (static_cast<double>(j) - static_cast<double>(ny / 2)) * dBeta; }
    // The power within `radius` (in direction cosines) of (α, β).
    double powerNear(double alpha, double beta, double radius) const;
    WaveModelStatement model;
};
Result<DirectionSpectrum> directionSpectrum(const WaveField& field, std::size_t padding = 1,
                                            compute::ThreadPool* pool = nullptr);

// The irradiance on the axis (x = y = 0) at `count` distances from `zFrom` to `zTo` (the
// angular spectrum, band-limited at each distance, from one transform of the padded input: each
// distance costs one pass over the spectrum). For focal-region studies of zone plates and lenses.
struct AxialScan {
    std::vector<double> z;           // distances from the input plane [m]
    std::vector<double> irradiance;  // |U(0, 0, z)|² [W/m²]
    double peakDistance = 0.0;       // the maximum, refined by a parabola through its neighbours [m]
    double peakIrradiance = 0.0;
    std::size_t gridNx = 0, gridNy = 0;
    double bandLimitPowerFraction = 0.0;  // at the largest distance
    WaveModelStatement model;
};
Result<AxialScan> axialScan(const WaveField& input, double zFrom, double zTo, std::size_t count,
                            std::size_t padding = 2, compute::ThreadPool* pool = nullptr,
                            std::size_t maxSamples = std::size_t(1) << 24);

// The irradiance in the plane y = 0 through the focal region: count planes from zFrom to zTo,
// each row the irradiance along x (the input's grid, cropped from the padded window). Computed
// by the band-limited angular spectrum from one transform: each plane sums the spectrum over fy
// and transforms once along x.
struct CrossSection {
    std::size_t nx = 0, nz = 0;
    double dx = 0.0;            // along x [m]
    double x0 = 0.0;            // x of column 0 [m]
    std::vector<double> z;      // the planes' distances [m]
    std::vector<double> irradiance;  // nz rows of nx values [W/m²]
    WaveModelStatement model;
};
Result<CrossSection> crossSection(const WaveField& input, double zFrom, double zTo, std::size_t count,
                                  std::size_t padding = 2, compute::ThreadPool* pool = nullptr,
                                  std::size_t maxSamples = std::size_t(1) << 24);

// The field in the back focal plane of a thin paraxial lens of focal length f placed directly
// at the input plane: the Fraunhofer transform at distance f with the lens's phase cancelling
// the Fresnel chirp (Goodman §5.2). Output pitch λf/(N dx). A failed check refuses the transform
// unless acceptUnreliable (then the result is marked unreliable, its checks say why).
Result<PropagationResult> lensFourierTransform(const WaveField& input, double focalLength,
                                               compute::ThreadPool* pool = nullptr, bool acceptUnreliable = false);

}  // namespace resonant::optics
