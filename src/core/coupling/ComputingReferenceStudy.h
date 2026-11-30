#pragma once

// RAPN-1, the reference study of physical computing (REQ-CHAT-20261128-150, RES-PHC-040..042,
// ADR-000259): a Reconfigurable Acoustic Physical Processing Network of Helmholtz resonators
// (examples/computing/rapn-1.resonant) running its three operations - band selection,
// cancellation of a second input, multi-channel frequency-response features - on its
// configurations, every number from the model runs:
//
//   table        every operation on every configuration: the headline, the operation's precision
//                metric against its tolerance, whether the configuration realizes it, the key
//   effect       what changing the configuration changes (the band's centre and width, the number of
//                resonances, the suppression)
//   checks       the open resonators' lumped resonance against the plane-wave stepped-duct model
//                (an independent model), the time integration against the phasor solution, the
//                energy balance of every harmonic run
//   measurement  the benchmark through the cavity microphones: repeatability, SNR, levels, cost
//   answers      the study's questions answered from the numbers above
//
// Nothing is entered by hand: a different design gives a different study.

#include "computing/PhysicalComputing.h"

#include <nlohmann/json.hpp>

namespace resonant {
class JobContext;
}

namespace resonant::coupling {

Result<nlohmann::json> runRapnStudy(const computing::PhysicalComputingDesign& design, JobContext* context = nullptr);

}  // namespace resonant::coupling
