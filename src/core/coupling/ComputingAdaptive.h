#pragma once

// Dynamic and adaptive physical computing (Prompt 37, section 12; REQ-CHAT-20261128-166,
// RES-PHC-087, ADR-000314, building on ADR-000244). A programmed mechanical network is driven
// through an operating condition that changes (the drive's frequency follows a stated schedule) and
// is simulated in time while a modelled controller adapts its configuration:
//
//   sensing         control::Sensor (gain, noise seeded, quantization) on the input force or the
//                   output; sensing the output closes the loop through the network;
//   state estimation control::ResonanceTracker (spectral peak): the frequency with its uncertainty,
//                   its confidence and its lock state. The material state is the commanded one: a
//                   shunt switches at once (RES-PHC-058) and no material-state sensor is modelled;
//   selection       among candidate configurations that differ ONLY in their material states, the
//                   one whose computed largest response lies nearest the estimate, with a hysteresis
//                   (Hz) and a dwell (s) - configuration selection, resonance tracking and
//                   material-state control in one rule;
//   switching       the cells' shunts switch at once: the network's stiffnesses jump, the state is
//                   continuous, the parametric work of the jump is 1/2 sum dk (x_i - x_j)^2;
//   assessment      lock (the tracker's and the loop's), the settling time after each switch (the
//                   output envelope within a tolerance of the selected configuration's phasor
//                   amplitude at the drive), the switching overhead (cells, the stated energy per
//                   cell, the time spent settling), control stability (stated sufficient criteria and
//                   the reversals counted), the output against the best fixed configuration's.
//
// Passive adaptation (the material responding by itself) is reported absent: the implemented
// mechanisms are linear. Active adaptation is the shunts switched. Computational adaptation is the
// tracker and the selection - a digital controller: a run with one is labelled hybrid, its physical
// part (the network, reduced-order) and its digital part (the controller) each with its record.

#include "computing/PhysicalComputing.h"
#include "foundation/Result.h"
#include "fpcm/FieldProgrammableMaterial.h"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace resonant {
class JobContext;
}

namespace resonant::coupling {

struct AdaptiveComputingOptions {
    std::vector<std::string> configurations;           // the candidates, one programmed mechanical device; the first is in place at the start
    std::string input, output;                         // channels (empty: the first in use)
    double amplitude = 1.0;                            // the drive's peak, in the input's unit
    std::vector<std::pair<double, double>> schedule;   // (time s, frequency Hz): the drive's frequency, piecewise linear, held after the last
    double duration = 0.0;                             // s (0: the schedule's last time)
    std::string controller = "nearest";                // nearest (select the nearest computed peak) or none (no adaptation)
    std::string sensing = "input";                     // input (the drive measured) or output (the network's response measured)
    double sampleRateHz = 0.0;                         // the sensor's (0: 20 times the highest candidate peak)
    double noiseRms = 0.0;                             // the sensor's white noise, in the sensed channel's unit
    std::uint64_t seed = 1;
    double windowSeconds = 0.0;                        // the tracker's window (0: 24 periods of the lowest candidate peak)
    double controlPeriod = 0.0;                        // s between decisions (0: the tracker's update, half a window)
    double hysteresisHz = 0.0;                         // a switch must bring the peak this much nearer the estimate
    double dwell = 0.0;                                // s: the least time between switches
    bool requireLock = true;                           // act only on locked estimates
    double switchEnergyPerCell = 0.0;                  // J, stated (the switch is not modelled)
    double settlingTolerance = 0.05;                   // relative band of the settled output
};

// The run (format resonant.computing-adaptive).
Result<nlohmann::json> runAdaptiveComputing(const computing::PhysicalComputingDesign& design, const fpcm::Workspace* workspace,
                                            const AdaptiveComputingOptions& options, JobContext* context = nullptr);

}  // namespace resonant::coupling
