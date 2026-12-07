#pragma once
// Computer-generated holograms (REQ-CHAT-20261206-025, RES-WOPT-010, ADR-000338; the prompt's
// §8 and §29.4; docs/optics/WAVE_OPTICS.md "Holograms").
//
// A hologram is a thin element whose transmission, lit by a known field, forms a picture in a
// reconstruction plane: the back focal plane of a lens after it (a Fourier hologram: the far
// field at angles x/f) or a plane at distance z without a lens (a Fresnel hologram). It is the
// inverse-design problem of optics/WaveDesign with a picture as its target.
//
//   targets      a picture (grayscale or binary: an image, text or a logo, read or drawn by the
//                caller) placed on a rectangle of the reconstruction plane (hologramTarget);
//                spots, shapes and any intensity on the output grid (WaveDesignProblem::target).
//   encodings    phase      a phase-only element (a relief), designed by an algorithm;
//                complex    the complex hologram H: the field the element must leave with,
//                           √T e^{iψ} (ψ random) transformed back once, divided by the incident
//                           light and scaled so that |t| ≤ 1 (a modulator of amplitude and
//                           phase, absorbing the rest);
//                amplitude  a real transmission ½ (1 + Re(H')/max|H'|) of the complex hologram H'
//                           of the picture moved off axis (a mask): the picture, its twin
//                           point-mirrored through the axis, and the undiffracted light between.
//   algorithms   gerchberg-saxton (the validated initial algorithm: the iterative Fourier
//                transform, Fourier and Fresnel), adjoint-gradient and auto (WaveDesign's), and
//                direct (complex and amplitude). Listed for later, behind the same interface:
//                hybrid input-output phase retrieval, and multi-plane optimization (two planes
//                or two conditions are designed jointly by WaveConditions, REQ-CHAT-20261206-026).
//   validation   every hologram is propagated independently (WaveDesign's validateTransmitted:
//                each cell a flat pixel, the window padded, the engine's own transform) and the
//                reconstruction compared with the target: the error, correlation, uniformity,
//                efficiency, the light that misses the picture and the speckle contrast. The
//                same propagation under other conditions gives the sensitivities: another
//                wavelength (the element's phase scaled as its relief's optical path),
//                another observation distance, a relief deeper or shallower than designed.
//
// Scalar thin-element optics, one wavelength and one plane per design.
#include "foundation/Result.h"
#include "optics/WaveDesign.h"
#include "optics/WaveField.h"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace resonant::compute {
class ThreadPool;
}

namespace resonant::optics {

enum class HologramEncoding { Phase, Complex, AmplitudeOnly };  // ids "phase", "complex", "amplitude"
std::string hologramEncodingId(HologramEncoding e);  // "phase", "complex", "amplitude"
Result<HologramEncoding> hologramEncodingFromId(const std::string& id);

// A picture: width × height values ≥ 0, row-major, row 0 at the bottom (y up).
struct HologramPicture {
    std::size_t width = 0, height = 0;
    std::vector<double> values;
};

// Where the picture lies in the reconstruction plane [m].
struct HologramPlacement {
    double width = 0.0, height = 0.0;
    double centreX = 0.0, centreY = 0.0;
};

// The picture as a target on the output grid: each cell the mean of the picture over the cell
// (4 × 4 points, bilinear between the picture's pixel centres), 0 outside its rectangle. Refused
// when the rectangle leaves the window or the picture is dark.
Result<std::vector<double>> hologramTarget(const HologramPicture& picture, const HologramPlacement& placement,
                                           const WaveOutputGrid& grid);

struct HologramAlgorithmInfo {
    std::string id, name, description;
    std::vector<std::string> encodings;  // the encodings it designs
    bool available = true;
    std::string arrives;                  // when not available: the request that brings it
};
const std::vector<HologramAlgorithmInfo>& hologramAlgorithms();

struct HologramSettings {
    HologramEncoding encoding = HologramEncoding::Phase;
    // phase: the algorithm, its iterations and initial phase (WaveDesign's). A hologram starts by
    // default from a smooth quadratic phase spreading the light over the picture: the iterations
    // then keep the phase smooth (less speckle, no phase vortices, and an element whose pixels the
    // engine's sampling check accepts); a random start (the classic diffuse hologram) is a choice.
    // complex and amplitude: the seed of the random phase ψ. Both: the validation's pixels and padding.
    WaveDesignSettings design = defaultDesign();
    static WaveDesignSettings defaultDesign() {
        WaveDesignSettings s;
        s.algorithm = "gerchberg-saxton";
        s.initial = "quadratic";
        s.iterations = 60;
        return s;
    }
};

struct HologramResult {
    HologramEncoding encoding = HologramEncoding::Phase;
    std::string algorithm;
    std::vector<Amplitude> transmission;  // N × N cells, |t| ≤ 1
    std::vector<double> phase;            // N × N: phase, its levels' phase in [0, 2π); else arg t in [0, 2π)
    WaveDesignResult design;              // phase: the design with its own validations
    WaveDesignValidation reconstruction;  // the independent propagation of the element
    std::vector<std::string> statements;
    double seconds = 0.0;
};

Result<HologramResult> designHologram(const WaveDesignProblem& problem, const HologramSettings& settings = {},
                                      compute::ThreadPool* pool = nullptr, const WaveDesignProgress* progress = nullptr);

// The condition a hologram is reconstructed under.
struct HologramCondition {
    double wavelength = 0.0;  // in vacuum [m]; 0: the design's
    double distance = 0.0;    // the observation plane (WaveObservation); 0: the design's
    // The phase the element imposes at this wavelength over its design phase: a relief's optical
    // path, (n(λ) − n₀) λ_d / ((n(λ_d) − n₀) λ). 0: λ_d/λ, a relief in a material without dispersion.
    double phaseScale = 0.0;
    double depthScale = 1.0;  // the relief's depth over its design depth (a fabrication error)
    // The illumination tilted by this angle in the x-z plane, in the medium [rad] (the design's
    // light is not tilted): a thin element's picture turns with the light, by f sin θ in a lens's
    // focal plane. Below 0.5 rad.
    double incidence = 0.0;
};

// The element (N × N cells of transmission t) lit by the problem's light at the condition's
// wavelength and incidence, its phase arg t ∈ [0, 2π) scaled by phaseScale · depthScale (|t| kept), each cell a
// flat pixel of `upsample` samples (0: 3, 5, 7 or 9, the coarsest the engine accepts), propagated
// independently to the condition's plane and gathered into the target's cells by position. With
// acceptUnreliable a failed check marks the result instead of refusing it.
Result<WaveDesignValidation> reconstructHologram(const WaveDesignProblem& problem, const std::vector<Amplitude>& transmission,
                                                 const HologramCondition& condition = {}, std::size_t upsample = 0,
                                                 std::size_t padding = 3, compute::ThreadPool* pool = nullptr,
                                                 bool acceptUnreliable = false);

struct HologramSensitivityPoint {
    double value = 0.0;
    double efficiency = 0.0, correlation = 0.0, rmsError = 0.0;
    bool reliable = true;
};
struct HologramSensitivity {
    std::string parameter;  // "wavelength" [m], "distance" [m], "depth" (the depth scale), "incidence" [rad]
    std::vector<HologramSensitivityPoint> points;
};
// The reconstruction at each value of one parameter, the others at the design's. phaseScaleOf
// gives the phase scale at a wavelength (a relief's material); empty: λ_d/λ.
Result<HologramSensitivity> hologramSensitivity(const WaveDesignProblem& problem, const std::vector<Amplitude>& transmission,
                                                const std::string& parameter, const std::vector<double>& values,
                                                std::size_t upsample = 0, std::size_t padding = 3,
                                                compute::ThreadPool* pool = nullptr,
                                                const std::function<double(double)>& phaseScaleOf = {});

}  // namespace resonant::optics
