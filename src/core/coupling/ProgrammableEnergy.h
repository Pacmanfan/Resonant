// Energy accounting of programmable structures (REQ-CHAT-20261128-139, RES-PGM-035..037): the
// energy of changing a configuration and of operating in one, in the unified accounting
// framework's ledgers, and the economics of reconfiguring.
//
// Measurement boundary (stated with every result): inside are the structure, its drives and
// its switches; outside are the electrical supply (at the drives' and switches' terminals), the
// heat sink, the acoustic source and the loads (output ports, harvesting loads). A transition
// ledger holds the supply's electrical input, the energy the drives recover into it, the
// drives' mechanical work on the structure and its braking work back, the drive losses, joint
// friction, connection damping, impacts and the stated switching energies, and the
// structure's kinetic, gravitational and elastic energy before and after. An operating ledger
// holds, over a stated interval in one configuration, the incident acoustic energy, the
// reflected, transmitted (per port) and absorbed energy, and the holding and standby energy of
// the drives and switches that keep the configuration.
//
// A reconfiguring design is better only when its useful output, net of every modelled cost of
// reaching and holding its configurations, exceeds that of staying put.
#pragma once

#include "accounting/AccountingLedger.h"
#include "coupling/ProgrammableTransitions.h"
#include "coupling/ProgrammableWaves.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::coupling {

inline constexpr const char* kProgrammableBoundary =
    "inside: the structure, its drives and switches; outside: the electrical supply (at the drives' and switches' terminals), "
    "the heat sink, the acoustic source and the loads";

// The ledger of a simulated transition.
accounting::Ledger transitionLedger(const programmable::Structure& structure, const TransitionResult& result);

// The power a configuration costs while it is kept: each drive whose joint is away from its
// home coordinate and is not held by an engaged rigid connection draws its holding power; each
// switch whose connection is engaged draws its holding power; every actuator mechanism draws its
// standby power.
struct HoldingCost {
    double holding = 0.0, standby = 0.0;          // W
    std::vector<std::pair<std::string, double>> terms;  // (mechanism, W)
    double total() const { return holding + standby; }
};
HoldingCost holdingCost(const programmable::Structure& structure, const programmable::ConfigurationState& state);

// The ledger of operating one configuration of a waveguide for `duration` seconds at one
// frequency (steady state).
Result<accounting::Ledger> waveOperatingLedger(const programmable::Structure& structure, const std::string& configuration,
                                               const WaveSettings& settings, double frequencyHz, double duration);

// The useful power of a harvesting configuration: the time-averaged power into the harvesting
// connection's damper (its mechanism stands for the electrical load) under a harmonic force on
// a component, times the stated conversion efficiency, from the configuration's lumped network
// along a direction.
struct HarvestSpec {
    Vec3 direction = Vec3::UnitX();
    std::string driven;           // the component the force acts on
    double force = 0.0;           // N, peak
    std::string load;             // the connection whose damping is the electrical load
    double conversionEfficiency = 1.0;
};
struct HarvestPoint {
    double frequencyHz = 0.0;
    double supplied = 0.0;        // W, by the force
    double absorbed = 0.0;        // W, by the load's damper
    double useful = 0.0;          // W, after the conversion efficiency
    double mechanicalLoss = 0.0;  // W, the other dampers
};
Result<HarvestPoint> harvestedPower(const programmable::Structure& structure, const programmable::ConfigurationState& state,
                                    const HarvestSpec& spec, double frequencyHz);

// Reconfiguration economics for an operating condition that alternates between two
// conditions, each lasting `dwell` seconds: configuration A is kept for the first, and the
// reconfiguring design moves to B for the second and back. Useful output during a transition is
// counted as zero (conservative).
struct EconomicsInput {
    double usefulA1 = 0.0, usefulA2 = 0.0, usefulB2 = 0.0;  // W: A in conditions 1 and 2, B in condition 2
    double holdingA = 0.0, holdingB = 0.0;                   // W
    double energyAB = 0.0, energyBA = 0.0;                   // J
    double timeAB = 0.0, timeBA = 0.0;                       // s
    double dwell = 0.0;                                      // s per condition
    int cycles = 1;
};
struct Economics {
    double staticNetPerCycle = 0.0, reconfiguringNetPerCycle = 0.0;  // J of useful output minus holding and transitions
    double advantagePerCycle = 0.0;                                   // J
    double advantageOverCycles = 0.0;                                 // J
    double energyPerTransition = 0.0, timePerTransition = 0.0;       // the mean of the two
    double breakEvenDwell = 0.0;                                      // s per condition (infinite: never pays)
    double cyclesToRecoverTransitions = 0.0;                          // dwell periods of the gain that pay one round trip
    bool pays = false;
    std::string boundary = kProgrammableBoundary;
    std::string verdict;
    nlohmann::json toJson() const;
};
Economics reconfigurationEconomics(const EconomicsInput& input);

}  // namespace resonant::coupling
