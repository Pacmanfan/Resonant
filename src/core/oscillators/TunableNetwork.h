#pragma once

// Networks with tunable elements (REQ-CHAT-20261128-128, RES-ADS-020, ADR-000244): a
// nonlinear network plus springs and dampers whose coefficient is set by a control input,
//
//     k_t(t) = base + u_t(t)      (a tunable spring; u in N/m)
//     c_t(t) = base + u_t(t)      (a tunable damper; u in N s/m)
//
// between two coordinates or to ground. What sets u (an actuator model with its dynamics,
// limits and energy, or an idealized input) is outside this file; here u is an input of
// the state model with the role Control.
//
// Energy. Changing a spring's stiffness while it is strained changes its stored energy:
// d(k x^2 / 2) = k x v dt + (x^2 / 2) dk. The first term is the work the structure does on
// the spring; the second is work done by whatever changes the stiffness, the PARAMETRIC
// work. The ledger therefore reads
//
//     external work + parametric work = change of stored energy + dissipation
//
// The state model integrates the external work, the dissipation and each tunable spring's
// structural work integral k x v dt as extra states (with the same stages as the motion),
// so that the parametric work follows as (change of k x^2 / 2) - integral k x v dt and
// the balance can be checked. A tunable damper stores nothing: it only dissipates.
//
// Not provided: a tunable mass (moving mass changes momentum and needs a model of where
// the mass comes from), tunable nonlinear coefficients.

#include "oscillators/NonlinearNetwork.h"

namespace resonant::oscillators {

struct TunableElement {
    std::string name;
    std::string kind = "spring";  // "spring" or "damper"
    int i = 0, j = -1;            // between i and j, or to ground (j = -1)
    double base = 0.0;            // the coefficient at u = 0
    double minimum = 0.0;         // the smallest total coefficient the element can take (>= 0)
    double maximum = 0.0;         // the largest; a command outside [minimum, maximum] is a model error, reported
};

struct TunableNetwork {
    NonlinearNetwork network;
    std::vector<TunableElement> tunables;
    Status validate() const;
};

// The layout of the state model built from a tunable network.
struct TunableLayout {
    int coordinates = 0, tunables = 0;
    // states: displacements [0, n), velocities [n, 2n), then:
    int externalWork = 0, dissipated = 0, firstStructuralWork = 0;
    // inputs: forces [0, n), then the tunables' control inputs [n, n + T)
    int firstControl = 0;
    // outputs: positions [0, n), speeds [n, 2n), accelerations [2n, 3n), then:
    int storedEnergy = 0, firstCoefficient = 0;  // the stored energy (tunable springs included); each tunable's total coefficient
    int order() const { return firstStructuralWork + tunables; }
};

struct TunableModel {
    dynamics::StateModel model;
    TunableLayout layout;
};
// States, inputs and outputs as in TunableLayout. A control input that takes an element
// outside its range makes the derivative non-finite, so that the integration fails with
// the time instead of running on a coefficient the element cannot have.
Result<TunableModel> stateModel(const TunableNetwork& network);

struct TunableLedger {
    double externalWork = 0.0, dissipated = 0.0;
    double storedInitial = 0.0, storedFinal = 0.0;
    std::vector<double> parametricWork;  // per tunable (zero for dampers)
    double parametricTotal = 0.0;
    double residual = 0.0;               // |external + parametric - (stored change) - dissipated| / the largest of these terms
};
// The ledger between two states of the model with the control inputs at those times.
TunableLedger ledger(const TunableNetwork& network, const TunableLayout& layout, const dynamics::Vector& stateStart, const dynamics::Vector& controlsStart,
                     const dynamics::Vector& stateEnd, const dynamics::Vector& controlsEnd);

// The natural frequencies (Hz, ascending) of the network linearized about rest with the
// tunables at the given control inputs.
Result<std::vector<double>> naturalFrequencies(const TunableNetwork& network, const dynamics::Vector& controls);

}  // namespace resonant::oscillators
