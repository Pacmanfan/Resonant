#pragma once

// Numerical integrity and model fidelity of distributed physical systems (Prompt 38 section 19,
// REQ-CHAT-20261128-180, RES-DPS-042; docs/distributed/NUMERICAL_INTEGRITY.md). It follows the
// computing milestone's integrity report (coupling/ComputingIntegrity.h): the same check record and
// statuses (verified, failed, assumed, not-applicable, not-evaluated), nothing verified that was not
// computed.
//
// Model cards: every model the framework runs - each coupling and port model of the catalogues, the
// network operator, the full-wave reference, the coordination engine, sensing and estimation, the two
// kinds of channel, clocks, material transitions, faults, optimization, the energy ledger and the
// laboratory's alignment - with its governing equations, assumptions, boundary conditions, spatial and
// temporal resolution, solver, coupling method, stability constraints, convergence criteria, fidelity
// and known limitations, and the checks and tests that enforce them.
//
// The checks of one coordinated run (a system and its CoordinationOptions):
//   time-step-compatibility   the epoch against the longest propagation delay and the slowest decay of
//                             a resonant port (a quasi-static epoch needs both below a fifth of it); the
//                             update periods of the policies and sensors on the epoch grid; the duration
//                             a whole number of epochs
//   coupling-stability        the network passive at the operating tone (no port delivers power); the
//                             clock-correction loop: reference z^{d+1} - z^d + g inside the unit circle,
//                             consensus eps lambda_max(L) < 2
//   energy-drift              the run's acoustic books epoch by epoch: injected - radiated - absorbed -
//                             duct loss, over the run and in its worst epoch, relative to the injection
//   solver-synchronization    every subsystem on one epoch grid: each sensor's and channel's latency as
//                             the run represents it (rounded up to the grid, one epoch at least for a
//                             message) against its stated value
//   propagation-delay         each free-field coupling's delay against |r_to - r_from| / c from the
//                             positions and the medium
//   accumulated-error         the share of the simulated time in which the true field had not yet
//                             settled after a change of the drive: changes x (delay + decay) / duration
//   linear-solve              the network's factorized solve: relative residual and reciprocal condition
//   frequency-domain          linearity, stationarity and coupling of the network model (assumed, with
//                             what each covers; one-way and missing free-field couplings listed)
//   independent-check         the far-field power integrated from the field over a sphere against the
//                             radiated power, and how far the simpler models (independent responses,
//                             single scattering) are from the solved network

#include "coupling/ComputingIntegrity.h"
#include "coupling/DistributedCoordination.h"
#include "distributed/DistributedSystem.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::coupling {

inline constexpr const char* kDistributedIntegrityFormat = "resonant.distributed-integrity";

// Every model the framework runs, one card each (see the header comment).
const nlohmann::json& distributedModelCards();
// The check identifiers, in the order of section 19.
const std::vector<std::string>& distributedIntegrityCheckIds();

struct DistributedIntegrityOptions {
    bool run = true;                    // run the coordination (energy drift, accumulated error); false: not evaluated
    double farFieldWavelengths = 50.0;  // the radius of the far-field sphere, in wavelengths (at least 10 x the system's size)
    double settleFactor = 5.0;          // a quasi-static epoch: delay and decay at most epoch / settleFactor
    double energyTolerance = 1e-9;      // relative, of the run's books
    double latencyTolerance = 0.1;      // relative error of a latency the epoch grid represents
    double settlingShare = 0.05;        // the largest share of the run spent settling
    double solveResidual = 1e-10;       // relative residual of the linear solve
    double reciprocalCondition = 1e-12; // smallest acceptable reciprocal condition estimate
    double farFieldTolerance = 0.01;    // relative, far-field power against the radiated power
};

// The checks of one coordinated run. The drive of the network checks is the run's initial commands, or
// a unit volume velocity on every acoustic actuator when none is given (stated).
Result<nlohmann::json> checkDistributedIntegrity(const distributed::System& system, const CoordinationOptions& options,
                                                 const DistributedIntegrityOptions& integrity = {});

}  // namespace resonant::coupling
