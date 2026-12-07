#pragma once
// One element, several conditions (REQ-CHAT-20261206-026, RES-WOPT-011 for several conditions,
// prompt §15 and §29.7; docs/optics/WAVE_OPTICS.md "Several conditions"): a phase element asked
// to make different outputs under different illumination angles, wavelengths or observation
// planes, designed for all of them at once and then propagated independently under each.
//
// The physics a thin phase element offers (Goodman, Introduction to Fourier Optics, §4.2, §5.2):
//   angle        light tilted by θ meets the same element and leaves with the same pattern turned
//                by θ: in a lens's focal plane (or at a Fresnel distance) the output moves by
//                f sin θ (z sin θ). Two angles therefore see two windows of one far field, and
//                two pictures can be told apart only when the shift Δ = N dx (sin θ_b − sin θ_a)/λ
//                cells separates them; where they overlap after the shift, each condition shows
//                part of the other's picture.
//   wavelength   the relief's optical path gives the phase φ_k = s_k φ at λ_k, s_k = (n(λ_k) − n₀)
//                λ_ref / ((n(λ_ref) − n₀) λ_k). With a relief one wave deep the phases at two
//                wavelengths are nearly proportional and the outputs nearly alike (scaled by
//                λ_k/λ_ref); a relief several waves deep lets them differ (the multi-order
//                diffractive principle), at the cost of depth and of sensitivity to it.
//   distance     the element's field reaches several planes; each plane's picture is focused
//                there and spread out at the others (a multi-plane hologram).
// Polarization is not a degree of freedom of a scalar thin element: a polarization-dependent
// design needs birefringent or vectorial structures, which this engine does not model (stated).
//
// The design: the design phase φ (N × N cells, in [0, depth)) is shared; under condition k the
// element imposes s_k φ and the light arrives tilted by θ_k. The joint error is the weighted mean
// of each condition's fast-model error (optics/WaveDesign's L = Σ w (I − sT)² / P₀², its own
// target on its own output grid), minimized by limited-memory BFGS with the gradient
// Σ_k w_k s_k ∂L_k/∂φ_k from one forward and one adjoint transform per condition; when every
// condition sees the same phase (s_k = 1) a joint iterative Fourier transform starts it (each
// condition's output given its target's amplitude, carried back and averaged at the element:
// the multi-plane Gerchberg-Saxton). A relief deeper than one wave is kept within its depth by
// φ = depth (1 − cos v)/2.
//
// Every reported figure comes from an independent propagation of the one element under each
// condition (optics/Hologram's reconstructHologram: flat pixels, the condition's wavelength and
// tilt, the engine's lens or Fresnel transform), never from the optimizer. The compromises are
// measured: each condition is also designed alone, and the shared element's correlation and
// efficiency are reported beside the lone design's; each output is correlated with every
// condition's target, its own and the others'.
#include "foundation/Result.h"
#include "optics/WaveDesign.h"

#include <cstddef>
#include <string>
#include <vector>

namespace resonant::compute {
class ThreadPool;
}

namespace resonant::optics {

struct WaveCondition {
    std::string name;            // in the reports ("A", "lit from the left")
    WaveDesignProblem problem;   // the light at this condition's wavelength (not tilted), the geometry
                                 // and plane, the target on this condition's own output grid (levels unused)
    double incidence = 0.0;      // the light tilted in the x-z plane, in the medium [rad], |θ| < 0.5
    double phaseScale = 1.0;     // the element's phase here over its design phase (1 at the reference)
    double weight = 1.0;         // its share of the joint error
};

struct WaveConditionsProblem {
    std::vector<WaveCondition> conditions;  // 2 to 4, on the same cells (N × N of the same pitch)
    double depth = 0.0;  // the design phase's range [rad]: 0 chooses 2π when every phase scale is 1, else 8π
    int levels = 0;      // 0: continuous; 2..256 equal steps over the depth
};

struct WaveConditionsSettings {
    std::string initial = "quadratic";  // random | quadratic | flat (spread over the first condition's target)
    std::size_t iterations = 200;       // joint L-BFGS
    std::size_t jointIterations = 40;   // the joint iterative transform first (when every phase scale is 1)
    std::size_t levelIterations = 4;    // rounds of refinement on the levels
    double outsideWeight = 0.5;         // the weight of the light outside each condition's signal region
    unsigned seed = 1;
    bool compareAlone = true;           // design each condition alone too: what sharing the element costs
    std::size_t upsample = 0, padding = 3;
};

struct WaveConditionOutcome {
    std::string name;
    WaveDesignValidation validation;  // the shared element under this condition (independent)
    WaveDesignValidation alone;       // the element designed for this condition alone, propagated the same way
    bool aloneValidated = false;
    // Pearson's r of this condition's output with each condition's target (its own included), the
    // target placed on this condition's grid by position, over the cells where either picture lies
    // (this condition's signal region and the other target's support): which picture it shows.
    std::vector<double> pictureCorrelation;
};

struct WaveConditionsResult {
    std::vector<double> phase;            // N × N design phase in [0, depth), on its levels
    std::vector<double> continuousPhase;  // before the levels
    double depth = 0.0;
    int levels = 0;
    std::vector<WaveConditionOutcome> outcomes;  // in the conditions' order
    std::vector<WaveDesignIterate> history;
    std::vector<std::string> analysis;     // what the physics allows, before designing (waveConditionsAnalysis)
    std::vector<std::string> compromises;  // what sharing the element cost, from the propagations
    std::vector<std::string> statements;
    double seconds = 0.0;
};

// Refused: fewer than two or more than four conditions; conditions on different cells; a
// condition the single-condition check refuses; a tilt of 0.5 rad or more; two conditions that are
// the same light for a thin element (wavelength, phase scale, tilt, geometry and plane) asking for
// different outputs (no element can satisfy both).
Status validateWaveConditions(const WaveConditionsProblem& problem);
// What the conditions allow, in words, before any design: the shift between two tilts in cells and
// whether the pictures overlap after it, the depth two wavelengths need, the planes' separation.
std::vector<std::string> waveConditionsAnalysis(const WaveConditionsProblem& problem);
// The output shift (in output cells, along x) of condition b relative to condition a for the same
// wavelength and plane: N dx (sin θ_b − sin θ_a) / λ_medium.
double conditionShiftCells(const WaveCondition& a, const WaveCondition& b);
// The share of a's target support that b's target support covers once shifted back by the
// conditions' shift (0: the pictures can be told apart; 1: they coincide).
double conditionOverlap(const WaveCondition& a, const WaveCondition& b);

// The element's cells under one condition: e^{i s φ}.
std::vector<Amplitude> conditionTransmission(const WaveCondition& condition, const std::vector<double>& phase);
// The element (design phase φ) under one condition, propagated independently.
Result<WaveDesignValidation> evaluateWaveCondition(const WaveCondition& condition, const std::vector<double>& phase,
                                                   std::size_t upsample = 0, std::size_t padding = 3,
                                                   compute::ThreadPool* pool = nullptr, bool acceptUnreliable = false);
// A target moved onto another condition's grid by position (bilinear between its cells; 0 outside).
std::vector<double> targetOnGrid(const WaveCondition& from, const WaveOutputGrid& grid);

// The joint fast-model error and its gradient with respect to φ (for the tests and the design).
Result<double> waveConditionsError(const WaveConditionsProblem& problem, const std::vector<double>& phase,
                                   double outsideWeight = 0.5, std::vector<double>* gradient = nullptr,
                                   compute::ThreadPool* pool = nullptr);

Result<WaveConditionsResult> designWaveConditions(const WaveConditionsProblem& problem, const WaveConditionsSettings& settings = {},
                                                  compute::ThreadPool* pool = nullptr, const WaveDesignProgress* progress = nullptr);

}  // namespace resonant::optics
