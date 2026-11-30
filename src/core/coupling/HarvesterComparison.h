#pragma once

// Conventional against engineered harvesters (Prompt 33 stage 3, REQ-CHAT-20261128-116; RES-REH-022, -023): the
// designs of one comparison under one incident wave, each at its own power resonance, with the same outputs, and
// the gain of each over the baseline split by stage so that it says where it comes from.
//
// The load's power factors exactly into the chain's ratios:
//   P_load = P_available x (P_absorbed / P_available) x (P_mechanical / P_absorbed)
//            x (P_transferred / P_mechanical) x (P_load / P_transferred)
// availability (the aperture's available power: its size and the frequency), collection (how much of it the
// aperture absorbs: matching), coupling (how much of that reaches the cantilevers: the neck's and the structure's
// losses), conversion (how much of that crosses the piezoelectric coupling: the cantilever's damping) and delivery
// (how much of that reaches the load). A design's gain over the baseline is the product of the five ratios of its
// factors to the baseline's; the comparison names the factors that change it, and attributes nothing else.

#include "coupling/EnergyHarvesterResponse.h"

#include <string>
#include <vector>

namespace resonant::coupling {

struct HarvesterDesign {
    std::string id, label;
    std::string category;  // conventional, architected, metamaterial-assisted, integrated, other
    HarvesterDevice device;
};

struct HarvesterComparisonOptions {
    double startHz = 0.0, endHz = 0.0;  // where each design's power resonance is looked for
    int points = 171;
    double bandwidthFraction = 0.5;     // the useful band: load power at least this fraction of the design's peak
    double interval = 1.0;              // s: the useful energy is the steady average power over this interval
    HarvesterSolveOptions solve;
};

struct HarvesterDesignResult {
    std::string id, label, category;
    double powerResonance = 0.0;        // Hz: where the design delivers most
    // At its power resonance, W.
    double availablePower = 0.0, incidentPowerOnAperture = 0.0, absorbed = 0.0, mechanicalInput = 0.0, transferred = 0.0, loadPower = 0.0;
    double captureEfficiency = 0.0, overallEfficiency = 0.0;  // against the available power
    double conversionEfficiency = 0.0, deliveryEfficiency = 0.0;
    double bandwidth = 0.0;             // Hz: the contiguous band around the peak where the load power is at least the fraction
    double bandAboveThreshold = 0.0;    // Hz: all of the swept range above it (several peaks)
    std::string bandwidthBasis;
    double mass = 0.0;                  // kg: the cantilevers (their layers and tip masses)
    double peakStress = 0.0;            // Pa, at the roots
    double usefulEnergy = 0.0;          // J over the interval
    std::vector<std::string> fidelity;  // each stage's label
    double maxStageResidual = 0.0;      // the largest relative stage residual of the chain
    bool verified = false;
    // The gain over the baseline and its factors (1 for the baseline itself).
    double availabilityGain = 1.0, collectionGain = 1.0, couplingGain = 1.0, conversionGain = 1.0, deliveryGain = 1.0, overallGain = 1.0;
    std::string attribution;
    nlohmann::json toJson() const;
};

struct HarvesterComparison {
    std::string baseline;  // the first design's id
    std::vector<HarvesterDesignResult> designs;
    std::vector<std::string> notes;
    nlohmann::json toJson() const;
};
// The first design is the baseline. Refused when the designs do not meet the same incident wave (source and medium)
// or a design cannot be solved in the frequency domain.
Result<HarvesterComparison> compareHarvesterDesigns(const std::vector<HarvesterDesign>& designs, const HarvesterComparisonOptions& options);

// The useful band of a frequency response: the contiguous band around its largest load power where the power is at
// least `fraction` of it, and the total measure of the swept range above that threshold; refined linearly between
// the grid points.
struct HarvesterBandwidth {
    double fraction = 0.0, peakFrequency = 0.0, peakPower = 0.0;
    double lower = 0.0, upper = 0.0, width = 0.0;  // Hz
    double total = 0.0;                            // Hz
    bool truncated = false;                        // the band reaches an end of the swept range
};
HarvesterBandwidth harvesterBandwidth(const HarvesterFrequencyResponse& response, double fraction);

}  // namespace resonant::coupling
