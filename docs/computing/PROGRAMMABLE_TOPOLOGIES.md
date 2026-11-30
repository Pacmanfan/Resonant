# Programmable Computational Topologies

**Status:** current (REQ-CHAT-20261128-146, RES-PHC-021..024, ADR-000259). Prompt 36, section 7.
Code: `src/core/coupling/ComputingTopology.h`. Requirements: `docs/requirements/physical_computing.md`.

A physical computing device can be reconfigured: couplings switched on and off, coupling
strengths, resonator stiffnesses and dampings, the excitation and readout places changed. Each
such state is a configuration of the device, versioned and content-keyed (RES-PHC-005). This page
describes how a configuration's network is shown as a physical graph, how configurations are
compared on one operation, and how a transition between two configurations is computed.

## The physical graph

`computingTopology(design, configuration)` returns:

| Part | What it holds |
|---|---|
| nodes | each node's kind, domain, effective parameters and the physical component it stands for (`physicalRef`) |
| edges | each coupling's kind and class - abstract connectivity, mechanical connection, acoustic path - whether it is physical and active, and whether the model builds an element from it in this configuration |
| coupling coefficients | for lumped networks, from the model's matrices: k_ab = -K_ab / sqrt(K_aa K_bb) and the coupled-mode rate kappa = -K_ab / (2 sqrt(M_aa M_bb) sqrt(w_a w_b)) |
| effective transfer | the transfer from every input to every output at each natural frequency |

The graph and the physics are kept apart. An abstract edge (two parts on the same frame, a
signal route on a drawing) builds nothing; a coupling switched off in the configuration builds
nothing; the coupling coefficients and the effective transfer come from the model, not from the
edges. A free field couples every source to every point through propagation whether the graph
draws an edge or not, and says so.

## Comparing configurations

`compareConfigurations(design, request, configurations)` runs one operation on each
configuration (each a complete run, RES-PHC-018..020) and reports per configuration its key, its
headline result, its comparison with the reference, and whether it realizes the operation within
the operation's precision (the metric and tolerance the task states). A resonator tuned to the
requested band realizes a band-pass filter; detuned by ten percent it does not
(`ComputingTopology.ConfigurationsOfOneStructureAreComparedOnOneOperation`).

## Transitions

`simulateTransition(design, from, to, options)` changes a mechanical lumped network from one
configuration to another while it is driven at its operating frequency:

1. The elements that differ are found (springs and dampers; a switched-off coupling is its
   stiffness going to zero). A change of mass or of the nodes is refused: there is no tunable
   mass in the model.
2. The network becomes a tunable network (`oscillators::TunableNetwork`) whose changing elements
   follow k(s) = k_from + s (k_to - k_from), s the normalized position of an actuator
   (`control::Actuator`) moving from 0 to 1 with its rate limit and lag. Without either, the change
   is instantaneous: "placed in the new state, not moved there".
3. The motion, the external work, the dissipation and each tunable spring's structural work are
   integrated together (Runge-Kutta 4), so that the ledger
   external work + parametric work = change of stored energy + dissipation closes, and the
   parametric work of the change is known per element.
4. The per-period amplitude of the output is compared with the target configuration's phasor
   solution: the settling time is the end of the last period outside the stated band after the
   change. The measurement after it reads eight drive periods.

| Cost | Meaning |
|---|---|
| parametric work | the work the change asks of whatever changes the stiffness (negative when strain energy is released) |
| actuator energy | the actuator model's own consumption from its stated figures (holding power, power per unit rate); none for an idealized change |
| change duration | from the start to the end of the actuator's motion |
| settling time | from the end of the motion to the end of the last period outside the band |
| measurement overhead | eight drive periods of reading after settling |
| reconfiguration time | their sum |

## Programmable structures

Prompt 35 (`src/core/programmable`, REQ-CHAT-20261128-133..142) describes reconfigurable
structures with their mechanisms and transitions. A physical computing device refers to the
physical components and connections of such a structure through `physicalRef`; the transition
mechanics here are the existing tunable networks and actuator models, and no second
reconfiguration engine is introduced. Executing a programmable structure's mechanism (its
kinematics, its contact states) inside a computing transition is not part of this stage.

## Limitations

- Transitions are computed for mechanical lumped networks; acoustic networks change only between
  separate runs (there is no tunable inertance).
- The actuator follows its command open loop; a closed-loop reconfiguration is the adaptive
  systems' (`docs/physics/ADAPTIVE_SYSTEMS.md`).
- The settling band and the measurement window are stated, not optimized.
