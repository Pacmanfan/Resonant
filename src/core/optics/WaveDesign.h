#pragma once
// Inverse design of phase-only diffractive elements (REQ-CHAT-20261206-024, RES-WOPT-011 for one
// condition, ADR-000338; docs/optics/WAVE_OPTICS.md "Inverse design"): the light an element
// should make in an output plane, the light that meets it, and a phase that turns one into the
// other, found by a replaceable algorithm and judged by an independent forward propagation.
//
// The geometry (Goodman, Introduction to Fourier Optics, §4.2 and §5.2):
//   fourier-lens   the element directly before a thin lens of focal length f; the output is the
//                  lens's back focal plane, the Fourier transform of the element's field, on a
//                  grid of pitch λf/(N dx) (the classic beam shaper);
//   fresnel        the element alone, the output at distance z; the Fresnel single transform on
//                  a grid of pitch λz/(N dx). It is the Fourier geometry with the quadratic phase
//                  −k r²/2z (a lens of focal length z) folded into the element, and it needs
//                  z ≥ N dx²/λ (the single transform's sampling).
//
// The pipeline (the prompt's §14.1): the problem states the target intensity on the output grid
// and the signal region it is defined in, the incident field, and the levels the phase may take;
// an initial phase (random, quadratic or conical, from the target's extent); an algorithm
// improves it, judged by its own fast model (the discrete Fourier transform of the sampled
// element: one sample a design cell, no padding); the phase is projected onto its levels and
// refined there; then the initial, the continuous and the constrained phase are each propagated
// independently (validatePhase): every design cell made a flat U × U pixel, the window padded P
// times (P odd, so that P × P computed cells make exactly one target cell), the engine's own
// lens transform or Fresnel single transform with its sampling checks, and the power gathered
// into the target's cells. The reported metrics come from that propagation, never from the
// optimizer's estimate (prompt §14.2).
//
// The algorithms (behind WaveDesignAlgorithm; another can be added without changing callers):
//   gerchberg-saxton   the iterative Fourier transform (Gerchberg & Saxton, Optik 35, 237 (1972);
//                      Fienup, Appl. Opt. 21, 2758 (1982)): the output's amplitude replaced by
//                      the target's, its phase kept, and back; with `freedom` > 0 the light
//                      outside the signal region is left partly free (mixed-region amplitude
//                      freedom, Pasienski & DeMarco, Opt. Express 16, 2176 (2008)).
//   adjoint-gradient   limited-memory BFGS on the phase (Nocedal & Wright, Numerical
//                      Optimization, alg. 7.4 and 3.1) of L = Σ w (I − sT)² / P₀², s the best
//                      scale, P₀ the incident power; the gradient from one forward and one adjoint
//                      transform: ∂L/∂φ = −2 Im(g* u)/P₀², g = P†[2 w (I − sT) E].
// "auto" runs gerchberg-saxton, then adjoint-gradient from its result.
//
// Scalar thin-element optics: the element multiplies the field by e^{iφ} in one plane.
#include "foundation/Result.h"
#include "optics/WaveField.h"

#include <atomic>
#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace resonant::compute {
class ThreadPool;
}

namespace resonant::optics {

enum class WaveDesignGeometry { FourierLens, Fresnel };
std::string waveDesignGeometryId(WaveDesignGeometry g);  // "fourier-lens", "fresnel"
Result<WaveDesignGeometry> waveDesignGeometryFromId(const std::string& id);

struct WaveDesignProblem {
    WaveField input;  // the light meeting the element, N × N samples (N even, 16..1024)
    WaveDesignGeometry geometry = WaveDesignGeometry::FourierLens;
    double distance = 0.2;               // the lens's focal length or the propagation distance [m]
    std::vector<double> target;          // N × N on outputGrid(), ≥ 0, any scale (row-major, x fastest)
    std::vector<unsigned char> signal;   // N × N: 1 where the target is defined; empty: where it
                                         // exceeds 10⁻³ of its maximum, grown by one cell
    int levels = 0;                      // 0: continuous; 2..256 phase levels
};

struct WaveOutputGrid {
    std::size_t nx = 0, ny = 0;
    double dx = 0.0, dy = 0.0;  // [m]
    double x(std::size_t i) const { return (static_cast<double>(i) - static_cast<double>(nx / 2)) * dx; }
    double y(std::size_t j) const { return (static_cast<double>(j) - static_cast<double>(ny / 2)) * dy; }
};
// The output plane's grid: N × N cells of λd/(N dx) (λ in the medium).
WaveOutputGrid waveOutputGrid(const WaveDesignProblem& problem);
Status validateWaveDesignProblem(const WaveDesignProblem& problem);

// Built-in targets (the prompt's Demo H): each a shape with a soft edge, area-averaged over its
// cells. "ring" (radius, thickness), "rectangle" (width, height), "line" (length, thickness,
// angle), "spots" (count on a square grid of `spacing`, each a disc of diameter `thickness`),
// "top-hat" (a uniform disc of `radius`). The edge falls from 1 to 0 over `edge` (an erfc
// profile: a sharper edge than the element can make only adds ringing).
struct BeamShape {
    std::string kind = "ring";
    double radius = 1e-3;     // [m]
    double width = 2e-3, height = 1e-3;
    double length = 3e-3, thickness = 0.2e-3, angle = 0.0;  // [m], [rad]
    std::size_t count = 4;
    double spacing = 1e-3;
    double edge = 0.0;        // [m]; 0: two output cells
    double centreX = 0.0, centreY = 0.0;
};
const std::vector<std::string>& beamShapeKinds();
Result<std::vector<double>> beamShapeTarget(const BeamShape& shape, const WaveOutputGrid& grid);

struct WaveDesignSettings {
    std::string algorithm = "auto";      // "gerchberg-saxton", "adjoint-gradient", "auto"
    std::string initial = "auto";        // "random", "quadratic", "conical", "flat", "auto"
    std::size_t iterations = 80;         // of the algorithm (each of the two for "auto")
    std::size_t levelIterations = 30;    // refinement after the projection onto levels
    double freedom = 0.0;                // gerchberg-saxton: 0 classical .. 1 the outside left free
    double outsideWeight = 1.0;          // adjoint-gradient: the weight of the light outside the signal region
    unsigned seed = 1;                   // the random initial phase
    std::size_t upsample = 0;            // the validation's samples a pixel side, odd (0: 3, 5, 7 or 9, the coarsest the engine accepts)
    std::size_t padding = 3;             // the validation's window, odd
};

// The share of the incident power and how closely its distribution follows the target, from
// one propagation (validatePhase).
struct WaveDesignMetrics {
    double efficiency = 0.0;       // power in the signal region / incident power
    double windowShare = 0.0;      // power in the output window / incident power
    double rmsError = 0.0;         // √(Σ_signal (I − sT)² / Σ_signal (sT)²), s the best scale
    double correlation = 0.0;      // Pearson's r of I and T over the signal region
    double uniformity = 0.0;       // 1 − (max − min)/(max + min) of I where T ≥ 0.9 of its maximum
    double speckleContrast = 0.0;  // σ/mean of I/T where T ≥ 0.9 of its maximum
    double outsideShare = 0.0;     // power in the window outside the signal region / power in the window
};

// Where the incident power went (prompt §29.6): incident = absorbed + window + outside the
// window (diffracted beyond it, the higher orders of the pixels) + lost (evanescent, the band
// limit); a phase-only element transmits all of it, an amplitude or complex element absorbs some.
struct WaveEnergyLedger {
    double incident = 0.0;       // [W]
    double absorbed = 0.0;       // by the element
    double transmitted = 0.0;
    double window = 0.0;         // in the output window
    double signal = 0.0;         // in the signal region
    double outsideWindow = 0.0;  // computed, beyond the window
    double unaccounted = 0.0;    // transmitted − window − outside window
};

struct WaveDesignValidation {
    WaveOutputGrid grid;                // the target's grid
    std::vector<double> intensity;      // power per target cell [W]
    std::vector<double> target;         // the target at the best scale s [W]
    std::vector<double> error;          // intensity − target [W]
    double scale = 0.0;                 // s: the target scaled to the light
    WaveDesignMetrics metrics;
    WaveEnergyLedger energy;
    std::size_t upsample = 1, padding = 1;
    std::size_t gridNx = 0, gridNy = 0;  // the propagation's grid
    std::string method;
    WaveModelStatement model;
    bool reliable = true;
    std::vector<std::string> checks;     // the propagation's checks, failed ones first
};

struct WaveDesignIterate {
    std::string stage;     // "gerchberg-saxton", "adjoint-gradient", "levels"
    std::size_t iteration = 0;
    double error = 0.0;    // the algorithm's own normalized error (its fast model)
};

struct WaveDesignResult {
    std::vector<double> initialPhase, continuousPhase, phase;  // N × N [rad], phase on its levels
    std::string algorithm, initial;
    std::vector<WaveDesignIterate> history;
    WaveDesignValidation initialValidation, continuousValidation, validation;  // independent
    bool initialValidated = false;  // a random initial phase may be too rough to propagate (stated)
    std::vector<std::string> statements;
    double seconds = 0.0;
};

struct WaveDesignProgress {
    std::function<void(double fraction, const std::string& stage)> report;
    const std::atomic<bool>* cancel = nullptr;
};

class WaveDesignAlgorithm {
public:
    virtual ~WaveDesignAlgorithm() = default;
    virtual std::string id() const = 0;
    virtual std::string name() const = 0;
    virtual std::string description() const = 0;
    // Improves `phase` (N × N) in place for the problem's fast model; appends its errors.
    virtual Status improve(const WaveDesignProblem& problem, const WaveDesignSettings& settings, std::vector<double>& phase,
                           std::vector<WaveDesignIterate>& history, compute::ThreadPool* pool,
                           const WaveDesignProgress* progress, double progressFrom, double progressTo) const = 0;
};
const std::vector<const WaveDesignAlgorithm*>& waveDesignAlgorithms();
const WaveDesignAlgorithm* findWaveDesignAlgorithm(const std::string& id);

// The fast model's normalized error L and its gradient ∂L/∂φ (for the tests and the algorithms).
Result<double> waveDesignError(const WaveDesignProblem& problem, const std::vector<double>& phase, double outsideWeight = 1.0,
                               std::vector<double>* gradient = nullptr, compute::ThreadPool* pool = nullptr);

// The transmission (N × N cells) that turns the incident light into a given output field under
// the fast model: its adjoint (one inverse transform), divided by the incident light. Where the
// incident amplitude is below 10⁻³ of its peak the transmission is 0. Not normalized: |t| may
// exceed 1. With the output √T e^{iψ}, ψ random, it is the complex ("direct") hologram of T.
Result<std::vector<Amplitude>> waveDesignTransmission(const WaveDesignProblem& problem, const std::vector<Amplitude>& output,
                                                      compute::ThreadPool* pool = nullptr);

// The phase rounded to `levels` equal steps of 2π/levels (0: unchanged), wrapped to [0, 2π).
std::vector<double> quantizeDesignPhase(const std::vector<double>& phase, int levels);

// The initial phase designPhase starts from (`kind`: "random", "quadratic", "conical", "flat" or
// "auto", which chooses by the target's shape); `chosen` receives the kind used.
std::vector<double> initialDesignPhase(const WaveDesignProblem& problem, const std::string& kind, unsigned seed = 1,
                                       std::string* chosen = nullptr);

Result<WaveDesignResult> designPhase(const WaveDesignProblem& problem, const WaveDesignSettings& settings = {},
                                     compute::ThreadPool* pool = nullptr, const WaveDesignProgress* progress = nullptr);

// The independent forward check of a phase (N × N): each cell a flat pixel of upsample ×
// upsample samples (odd; 0 chooses 3, 5, 7 or 9: the coarsest whose field passes the engine's
// sampling check - a pixel's sharp edges send light to every angle), the incident field
// interpolated onto them, the window padded `padding` (odd) times, propagated by the engine's
// lens transform or Fresnel single transform.
Result<WaveDesignValidation> validatePhase(const WaveDesignProblem& problem, const std::vector<double>& phase,
                                           std::size_t upsample = 0, std::size_t padding = 3,
                                           compute::ThreadPool* pool = nullptr);
// The element's field for the independent checks: each of its N × N cells a flat pixel of
// upsample × upsample samples (pitch dx/upsample), the incident light interpolated onto the
// samples and multiplied by the cell's transmission.
Result<WaveField> pixelatedField(const WaveDesignProblem& problem, const std::vector<Amplitude>& cells, std::size_t upsample);

// Where an independent check looks: the problem's output plane, or another plane.
struct WaveObservation {
    double distance = 0.0;  // 0: the problem's plane. fourier-lens: the plane this far behind the lens (its
                            // focal plane at f; another plane by the angular spectrum from it); fresnel:
                            // this far from the element [m]
};

// The same for a field already transmitted by the element, sampled on upsample·N × upsample·N
// samples of dx/upsample over the element's window (an element made from its relief, say). With
// acceptUnreliable a failed check of the propagation marks the result (reliable = false)
// instead of refusing it. The field may carry another
// wavelength than the problem's, and the observation another plane: the light is then gathered
// into the target's cells by position (the target stays where it was designed), and the
// metrics say how the element performs there.
Result<WaveDesignValidation> validateTransmitted(const WaveDesignProblem& problem, const WaveField& transmitted,
                                                 std::size_t padding = 3, compute::ThreadPool* pool = nullptr,
                                                 bool acceptUnreliable = false, const WaveObservation& observation = {});

}  // namespace resonant::optics
