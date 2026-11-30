#pragma once

// Switching, control energy, operating limits and uncertainty of field-programmable materials
// (Prompt 36, REQ-CHAT-20261128-156, RES-FPCM-013..016).
//
// Coupling. The electrical and mechanical fields of a piezoelectric region are solved together
// (monolithically) by coupling/FpcmElectrostatics; the evaluations of a cell's response from its
// field are one-way (the response does not change the field). Every result states which.
//
// Switching. A commanded state is not the actual one: the actual electrical state of a channel
// follows the command through its drive circuit. For a piezoelectric channel of capacitance C
// driven through the output resistance R of its source (tau = R C):
//     V(t) = V2 + (V1 - V2) exp(-t / tau),
// and over the step the supply gives C V2 (V2 - V1), the layer stores 1/2 C (V2^2 - V1^2) and the
// resistance dissipates 1/2 C (V2 - V1)^2 - computed here by integrating the samples and checked
// against these closed forms and as a chain of two stages (the drive, the material) whose joins
// close. An "instantaneous" law is labelled quasi-static; "threshold" and "hysteresis" laws need a
// switching mechanism with a model (none is implemented) and are refused.
//
// Cycling. A full cycle 0 -> V -> 0 costs C V^2 from the supply, all of it dissipated: nothing is
// recovered without an energy-recovering drive (not modelled). At a switching frequency f the
// average power is f C V^2; with a stated thermal resistance it heats the layer by P R_th. The
// switching frequency, the cycle count and the temperature are classified in the envelope.
//
// Uncertainty. A property of a mechanism's response is sampled (Monte Carlo, normal, a fixed
// seed) over the material's parameters that state an uncertainty.

#include "conversion/ConversionStage.h"
#include "coupling/FpcmMechanisms.h"
#include "foundation/Result.h"
#include "fpcm/FieldProgrammableMaterial.h"

#include <string>
#include <vector>

namespace resonant::coupling {

struct FpcmDrive {
    double capacitance = 0.0;  // F, the channel's (from the solved field, Q / V)
    double resistance = 0.0;   // ohm, the source's output resistance (0: from the material's first-order tau, R = tau / C)
};

struct FpcmTransitionSample {
    double time = 0.0, commanded = 0.0, actual = 0.0;  // s, V, V
    double supplied = 0.0, dissipated = 0.0, stored = 0.0;  // J, cumulative from the start
};

struct FpcmTransition {
    std::string law, fidelity;
    double tau = 0.0;            // s
    double settlingTime = 0.0;   // s, to within 1 % of the step
    std::vector<FpcmTransitionSample> samples;
    double supplied = 0.0, dissipated = 0.0, storedChange = 0.0;  // J over the run
    conversion::ConversionChain chain;
    conversion::ChainReport report;
    bool verified = false;
    std::vector<std::string> assumptions, warnings;
    nlohmann::json toJson(bool withSamples = false) const;
};
// A step of a channel from `from` to `to` volts over `duration` (s).
Result<FpcmTransition> simulateTransition(const fpcm::FieldResponsiveMaterial& material, const FpcmDrive& drive, double from, double to, double duration,
                                          int samples = 400);

struct FpcmCycleCost {
    double amplitude = 0.0, frequency = 0.0;   // V, Hz
    double perCycle = 0.0;                     // J: C V^2 supplied and dissipated per full cycle
    double recoverable = 0.0;                  // J per cycle an ideal recovering drive could return (1/2 C V^2); not recovered here
    double averagePower = 0.0;                 // W: f C V^2
    double temperatureRise = 0.0;              // K: P R_th (0 when no thermal resistance is given)
    std::map<std::string, std::string> envelope;  // switching-frequency, cycles, temperature-rise: their classes
    std::vector<std::string> assumptions, warnings;
    nlohmann::json toJson() const;
};
Result<FpcmCycleCost> cycleCost(const fpcm::FieldResponsiveMaterial& material, const FpcmDrive& drive, double amplitude, double frequency, double cycles = 0.0,
                                double thermalResistance = 0.0);

struct FpcmSpread {
    std::string property;
    int component = 0, samples = 0;
    double nominal = 0.0, mean = 0.0, standardDeviation = 0.0, lower = 0.0, upper = 0.0;  // lower/upper: the 2.5 % and 97.5 % quantiles
    std::vector<std::string> varied;  // the parameters sampled, with their standard uncertainties
    nlohmann::json toJson() const;
};
Result<FpcmSpread> propagateUncertainty(const fpcm::FieldResponsiveMaterial& material, const FpcmCellInput& input, const std::string& property, int component = 0,
                                        int samples = 2000, unsigned seed = 1);

}  // namespace resonant::coupling
