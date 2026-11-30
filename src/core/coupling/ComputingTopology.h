#pragma once

// Programmable computational topologies (REQ-CHAT-20261128-146, RES-PHC-021..024, ADR-000259):
// the network of a configuration as an explicit physical graph, the comparison of several
// configurations of one structure performing one operation, and the transition between two
// configurations with its cost.
//
//   topology      nodes (with the component each stands for), edges classified as abstract
//                 connectivity, mechanical connection or acoustic path (and whether the model
//                 builds an element from them), the actual coupling coefficients of the model
//                 (k_ab = -K_ab / sqrt(K_aa K_bb) and the coupled-mode rate kappa), and the
//                 effective transfer between every input and output at the natural frequencies.
//   comparison    one operation run on every configuration: the headline, the comparison with
//                 the reference, whether the operation's precision is met, the configuration key.
//   transition    a change of stiffness or damping (a coupling switched off is its stiffness
//                 going to zero) made by an actuator while the structure is driven: the tunable
//                 network of oscillators/TunableNetwork.h integrated with the actuator's motion
//                 (control::Actuator), the ledger external + parametric work = change of stored
//                 energy + dissipation, the actuator's own energy and travel, the time the change
//                 takes, the settling to the new steady state (against the target configuration's
//                 phasor solution) and the measurement time after it. A change of mass or of the
//                 nodes is not a transition this model computes (there is no tunable mass).
//
// When Prompt 35's programmable structures (src/core/programmable) describe the mechanism of a
// change, a configuration can name it; the transition mechanics here are the oscillators' and the
// control module's, not a second implementation.

#include "coupling/ComputingOperations.h"
#include "programmable/ProgrammableStructure.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::coupling {

Result<nlohmann::json> computingTopology(const computing::PhysicalComputingDesign& design, std::string_view configuration, const ModelOptions& options = {});

Result<nlohmann::json> compareConfigurations(const computing::PhysicalComputingDesign& design, const OperationRequest& request,
                                             const std::vector<std::string>& configurations, JobContext* context = nullptr);

struct TransitionOptions {
    // The actuator moves a normalized position s from 0 (the first configuration) to 1 (the
    // second); every changing element follows k(s) = k_from + s (k_to - k_from).
    double rateLimit = 0.0;          // 1/s: the largest ds/dt (0: none)
    double timeConstant = 0.0;       // s: the actuator's first-order lag (0: none)
    double holdingPower = 0.0;       // W while it acts
    double powerPerUnitRate = 0.0;   // W per (1/s)
    bool idealized = false;          // a mathematical control input: no actuator consumption modelled
    // The operating drive during the transition: a harmonic force on an input channel.
    std::string channel;             // empty: the first input in use
    double amplitude = 1.0;          // in the channel's unit (peak)
    double frequencyHz = 0.0;        // 0: the first natural frequency of the target configuration
    double before = 0.0;             // s of steady drive before the change (0: 12 time constants)
    double after = 0.0;              // s after the actuator stops (0: 20 time constants)
    double tolerance = 0.02;         // the settling band, relative to the target amplitude
    std::string output;              // the output read (empty: the first in use)
};

Result<nlohmann::json> simulateTransition(const computing::PhysicalComputingDesign& design, std::string_view from, std::string_view to,
                                          const TransitionOptions& options, JobContext* context = nullptr);

// A computing configuration from a saved configuration of a programmable structure (Prompt 35):
// every coupling of the device whose physicalRef names a connection of the structure takes the
// connection's state in that configuration - disconnected switches it off; compliant gives a
// spring its stiffness and a damper its damping. A rigid bond, a unilateral contact or a
// controlled force is not a linear element of the lumped network and is refused with the
// reason. Nodes whose physicalRef names a component take its mass when it is stated. The
// result is a new configuration whose provenance names the structure's design key and
// configuration; nothing of the structure is changed.
Result<computing::Configuration> configurationFromProgrammable(const computing::PhysicalComputingDesign& design, std::string_view device,
                                                               const programmable::Structure& structure, std::string_view configuration,
                                                               const std::string& id);

}  // namespace resonant::coupling
