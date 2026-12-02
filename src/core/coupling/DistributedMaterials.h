#pragma once

// Cooperative field-programmable materials in a distributed system (Prompt 38 stage 4,
// REQ-CHAT-20261128-176; RES-DPS-021..025, ADR-000288; docs/physics/DISTRIBUTED_MATERIALS.md).
//
// A node's material region acts on the network only through the explicit chain
//
//   control input        the command to the region's circuit: a shunt (open, short, a resistance, a
//                        capacitance, both) - an actuator of quantity "shunt" at the port
//     -> material state  the ACTUAL shunt, which follows the command by the material's transition law
//                        (instantaneous: quasi-static, labelled; first-order: tau on the shunt's
//                        conductance and capacitance; threshold and hysteresis laws are refused, as
//                        coupling/FpcmSwitching refuses them: no switching mechanism with a model)
//     -> constitutive    Y_eff of the layer (coupling::evaluateMechanism, piezoelectric.shunt-stiffness)
//                        and the port's stiffness and loss from it
//     -> network         the network operator with that port (coupling/DistributedNetwork.h)
//
// and never by a command mapped onto a field. Every link is reported with its value and unit. The
// costs and limits of a state come with it: the switching time; an upper bound of the switching
// loss (1/2 C^S V^2 of the layer's charge, zero when switched at zero voltage as the mechanism
// assumes); the power the shunt takes (delivered to its circuit: harvested or dissipated there); the
// voltage across the layer, classified in the material's operating envelope; the reversibility of
// the transition law; and the spread of the network response from the material's parameter
// uncertainties (Monte Carlo through the whole chain).
//
// Not modelled, and stated with every chain: thermal effects (the shunt's power heats its resistor,
// outside the material, and the layer's own dielectric and mechanical losses are not in the
// mechanism); fatigue and degradation (the mechanism has no model of them, and no count of
// switchings is kept).

#include "coupling/DistributedNetwork.h"
#include "coupling/FpcmMechanisms.h"
#include "fpcm/FieldProgrammableMaterial.h"

#include <map>
#include <string>
#include <vector>

namespace resonant {
struct Project;
}

namespace resonant::coupling {

// The materials the system's ports name, from the project's fpcm workspace.
Result<std::map<std::string, fpcm::FieldResponsiveMaterial>> networkMaterials(const distributed::System& system, const Project& project);

// A network-level objective of a material configuration (measured on the network's own quantities).
struct MaterialObjective {
    std::string kind = "output";   // output: |y| of an output; shunt-power: W into every shunt; absorbed: W of every port's device
    std::string output;            // kind output: the output's id (node/sensor or point:n)
    std::string sense = "maximize";  // maximize, minimize
    std::string unit() const;
};
double objectiveValue(const NetworkSolution& solution, const MaterialObjective& objective);

// The four links of the chain for one port.
struct ChainLink {
    std::string link;     // control input, material state, constitutive response, network response
    std::string quantity, unit;
    double value = 0.0;
    std::string text;     // the value in words (a shunt, a complex modulus)
};

struct MaterialChain {
    std::string port, material, mechanism, transition;
    FpcmShunt commanded, actual;
    double switchingTime = 0.0;       // s: to 1 % of the change (0: instantaneous, quasi-static)
    double switchingLossBound = 0.0;  // J: at most 1/2 C^S V^2 discarded (zero-voltage switching: 0)
    double layerVoltage = 0.0;        // V amplitude across the electrodes
    std::string voltageEnvelope;      // its class in the material's envelope
    bool reversible = true;
    std::vector<ChainLink> links;
    double objective = 0.0;
    std::vector<std::string> assumptions, warnings;
    nlohmann::json toJson() const;
};
// The chain for the port `port` (node.interface) when its shunt is commanded to `commanded`, the
// other ports at options.shunts, after the transition has settled.
Result<MaterialChain> materialChain(const distributed::System& system, const std::string& port, const FpcmShunt& commanded, double frequencyHz,
                                    const std::map<std::string, Complex>& drive, const NetworkOptions& options, const MaterialObjective& objective);

// The transition in time: the actual shunt following a step of the command, and the network's
// response along it.
struct SwitchingSample {
    double time = 0.0;
    FpcmShunt actual;
    Complex modulus{0.0, 0.0};
    double objective = 0.0;
};
Result<std::vector<SwitchingSample>> switchingHistory(const distributed::System& system, const std::string& port, const FpcmShunt& from,
                                                      const FpcmShunt& to, double duration, int samples, double frequencyHz,
                                                      const std::map<std::string, Complex>& drive, const NetworkOptions& options,
                                                      const MaterialObjective& objective);

// The actual state a first-order law reaches after `elapsed` from `from` towards `to` (conductance and
// capacitance relax with tau); instantaneous: `to`. Refuses threshold and hysteresis laws.
Result<FpcmShunt> actualShunt(const fpcm::FieldResponsiveMaterial& material, const FpcmShunt& from, const FpcmShunt& to, double elapsed);

// Cooperative against independent states: the research question of stage 4. Each controllable port
// has candidate states. Independent: every node picks the candidate that is best for ITS OWN local
// objective (the power its own shunt takes) with the other nodes as they were, without knowing their
// choices; all apply together. Cooperative: the joint choice that is best for the network objective
// (exhaustive over the candidates' combinations up to 4096, else coordinate ascent, stated).
struct MaterialChoice {
    std::string port;  // node.interface
    std::vector<FpcmShunt> candidates;
};
struct MaterialComparison {
    std::vector<std::string> ports;
    std::vector<FpcmShunt> initial, independent, cooperative;
    double initialObjective = 0.0, independentObjective = 0.0, cooperativeObjective = 0.0;
    std::string unit, sense;
    std::string method;               // exhaustive, coordinate ascent
    long evaluations = 0;             // network solves of the cooperative search
    double improvement = 0.0;         // cooperative over independent, in the objective's sense (> 0: cooperation is better)
    std::vector<MaterialChain> chains;  // the cooperative state of each port, with its costs and limits
    std::vector<std::string> notes;
    nlohmann::json toJson() const;
};
Result<MaterialComparison> compareMaterialCoordination(const distributed::System& system, double frequencyHz,
                                                       const std::map<std::string, Complex>& drive, const NetworkOptions& options,
                                                       const std::vector<MaterialChoice>& choices, const MaterialObjective& objective);

// The spread of the objective from the materials' parameter uncertainties (normal, seeded), through
// the whole chain.
struct ObjectiveSpread {
    int samples = 0;
    double nominal = 0.0, mean = 0.0, standardDeviation = 0.0, lower = 0.0, upper = 0.0;  // lower/upper: 2.5 % and 97.5 %
    std::vector<std::string> varied;
};
Result<ObjectiveSpread> objectiveSpread(const distributed::System& system, double frequencyHz, const std::map<std::string, Complex>& drive,
                                        const NetworkOptions& options, const MaterialObjective& objective, int samples = 200, unsigned seed = 1);

}  // namespace resonant::coupling
