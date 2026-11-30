#pragma once

// Nonlinear physical computing (REQ-CHAT-20261128-148, RES-PHC-031..035, ADR-000259): a lumped
// mechanical network with nonlinear springs (oscillators::NonlinearNetwork, the elements of
// Prompt 34) as a processing system - a bistable element as a threshold and as a hysteretic
// memory, characterized as the prompt asks before any computational use is claimed:
//
//   equilibria      the stable states and the barrier between them, with their eigenvalues
//                   (dynamics::findEquilibrium) - what the system can remember
//   loop            a quasi-static force ramp up and down: the switching forces and the hysteresis
//   operation       a force pulse per input (its amplitude in the channel's unit) from a known
//                   state; the state the network settles in is the output; the digital
//                   reference is a threshold (or a hysteretic register) at the stated level
//   repeatability   the same pulses with seeded force noise: the switching probability against the
//                   pulse level (deterministic away from the threshold, random near it)
//   initial states  the final state from a grid of initial displacements and velocities (basins)
//   sensitivity     the realized threshold's change under +1 % of each parameter
//   chaos           under a periodic drive, the largest Lyapunov exponent from two neighbouring
//                   trajectories renormalized every period: positive means chaotic, and then the
//                   prediction horizon ln(tolerance / separation) / lambda is reported; a response
//                   is never called useful because it is complex
//
// The backend's record is reduced-order (lumped, polynomial restoring forces: a truncated
// expansion valid only over the displacements it was derived for).

#include "coupling/ComputingOperations.h"
#include "oscillators/NonlinearNetwork.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::coupling {

struct NonlinearModel {
    oscillators::NonlinearNetwork network;
    std::vector<std::string> inputs, outputs, inputUnits, outputUnits;
    std::vector<int> inputCoordinate, outputCoordinate;
    std::vector<bool> outputVelocity;
    std::string configurationKey;
    computing::ComputationRecord record;
};
Result<NonlinearModel> buildNonlinearModel(const computing::PhysicalComputingDesign& design, std::string_view configuration);

// threshold and hysteretic-memory on a mechanical.nonlinear-network configuration (called by
// runComputingOperation for that backend).
Result<nlohmann::json> runNonlinearOperation(const computing::PhysicalComputingDesign& design, const OperationRequest& request, JobContext* context = nullptr);

struct NonlinearCharacterizationOptions {
    double pulseDuration = 0.0;       // s of each Hann force pulse (0: ten periods of the slowest well's linear frequency)
    double settle = 0.0;              // s after each pulse before the state is read (0: ten decay times)
    double noiseRms = 0.0;            // force noise during the pulses, in the channel's unit (seeded, white, held per step)
    int noiseTrials = 40;
    std::vector<double> levels;       // pulse amplitudes for the switching probability (empty: around the threshold)
    int basinGrid = 9;                // initial-state grid per axis
    double driveAmplitude = 0.0;      // the periodic drive for the chaos test (0: none)
    double driveFrequencyHz = 0.0;
    double lyapunovPeriods = 300.0;
    std::uint64_t seed = 1;
};
Result<nlohmann::json> characterizeNonlinear(const computing::PhysicalComputingDesign& design, std::string_view configuration,
                                             const NonlinearCharacterizationOptions& options, JobContext* context = nullptr);

// The largest Lyapunov exponent (1/s) of the network under F cos(w t) on a coordinate, from two
// trajectories renormalized every drive period after `transient` periods.
Result<double> largestLyapunovExponent(const oscillators::NonlinearNetwork& network, int coordinate, double amplitude, double omega,
                                       double periods, double transient, const std::vector<double>& x0);

}  // namespace resonant::coupling
