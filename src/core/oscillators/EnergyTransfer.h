#pragma once

// Energy exchange between coupled nonlinear resonators (REQ-CHAT-20261128-125, RES-ADS-010,
// RES-ADS-011). The energies come from the ledger of a transient (NonlinearNetwork.h): each
// resonator's kinetic energy and own stored energy, the coupling's energy (springs and
// elements between two coordinates, counted once), dissipation and external work.
//
// Two coordinates are coupled when a spring, a damper or an element joins them (directly or
// through other coordinates) or the mass matrix has an off-diagonal term. Resonators that
// are not connected are independent systems; analysing them as a coupled array is refused.

#include "oscillators/NonlinearNetwork.h"

namespace resonant::oscillators {

struct EnergyTransfer {
    int from = 0, to = 0;
    double initialEnergy = 0.0;            // stored in the whole network at t = 0, plus the work supplied later (the reference of the fractions)
    double maximumTransferFraction = 0.0;  // max over time of E_to / reference
    double transferTime = 0.0;             // the first local maximum of E_to
    double remainingFraction = 0.0;        // E_from / reference at that time
    double exchangePeriod = 0.0;           // mean time between successive maxima of E_to's envelope (0: fewer than two)
    double maximumCouplingFraction = 0.0;  // the coupling's energy / reference, at its largest
    bool localized = false;                // the transfer stayed below one half: the energy remained on the excited resonator
};
// From a transient's record. A resonator's energy (kinetic plus its own stored energy) varies
// slowly against the oscillation, so its maxima are the maxima of the exchange.
Result<EnergyTransfer> energyTransfer(const NonlinearRecord& record, int from, int to);

// Whether two coordinates are connected (through any chain of springs, dampers, elements or mass coupling).
bool connected(const NonlinearNetwork& network, int a, int b);

// The linear network obtained by linearizing every element about a displacement (default:
// the origin): its tangent stiffness joins the stiffness matrix, its tangent damping the
// damping under the element's name. For the modes, splitting and participation at small
// amplitude about that state; at finite amplitude the frequencies move (the backbone).
Result<Network> linearized(const NonlinearNetwork& network, const std::vector<double>& about = {});

}  // namespace resonant::oscillators
