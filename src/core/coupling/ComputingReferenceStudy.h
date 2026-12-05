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
namespace resonant::fpcm {
struct Workspace;
}

namespace resonant::coupling {

Result<nlohmann::json> runRapnStudy(const computing::PhysicalComputingDesign& design, JobContext* context = nullptr);

// PAPN-1, the programmable acoustic processing network (REQ-CHAT-20261128-171, RES-PHC-094..097,
// ADR-000331; examples/computing/papn-1.resonant): a network whose programmable elements are
// regions of a field-programmable material, so that the material state of a configuration sets
// element parameters of the network. Every operation runs on every configuration through the
// whole chain, each stage computed:
//
//   chains          per operation and configuration: the task, the network (its boundary and its
//                   key), the input encoding, the material configuration, the control-field chain
//                   (control input -> material state -> constitutive response -> element value),
//                   the physical response, the output measured through the design's readout with
//                   independent seeds, the decoded result, the digital reference, the comparison,
//                   and the error with its uncertainty (the readout's repeatability and the
//                   manufacturing spread of the uncertainty model, by Monte Carlo)
//   materialEffect  pairs of configurations that differ only in their material state: which
//                   operations one realizes and the other does not, and how the headline moves
//   boundaryEffect  pairs that differ only in the network's parameters (a boundary condition)
//   profiles        each operation's profile over the configurations (an independent code path
//                   that must agree with the chains on which configurations realize it)
//   switching       the configurations in sequence and back: whether the state is reproducible
//   checks          independent models and conservation: the open resonators' lumped resonance
//                   against the plane-wave stepped duct, the time integration against the phasor
//                   solution, the energy balance of the harmonic runs
//
// `materials`: the project's field-programmable materials (required: the elements are material).
// Nothing is entered by hand: a different design or material gives a different study.
Result<nlohmann::json> runPapnStudy(const computing::PhysicalComputingDesign& design, const fpcm::Workspace* materials, JobContext* context = nullptr);

}  // namespace resonant::coupling
