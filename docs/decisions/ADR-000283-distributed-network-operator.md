# ADR-000283: The network operator of a distributed system is assembled from port and coupling models

**Status:** ACCEPTED
**Date:** 2026-11-30
**Request:** REQ-CHAT-20261128-174 (Prompt 38, stage 2 of 8)
**Requirements:** RES-DPS-008..013 (`docs/requirements/distributed_physical_systems.md`)
**Builds on:** ADR-000281 (the description module, the coupling catalogue)
**Physics:** `docs/physics/DISTRIBUTED_NETWORK.md`

## Context

Stage 2 asks for nodes that act on one another through modelled physics, and for a network
relation y(w) = H(w) x(w) that is built from physical models, accounts for the feedback
between nodes and says when it is a reduced-order approximation. Stage 1 left two gaps:

- a coupling says how two interfaces are joined, but nothing says what an interface does
  when sound or a force reaches it (a rigid opening, a resonator, an absorber, a mass on a
  spring);
- the solvers exist (the free-field Green's function, duct transfer matrices, Helmholtz
  impedances, lumped oscillator networks, FDTD with lumped resonators), but nothing assembles
  them over a network of nodes.

The existing array models (`coupling/HarvesterArrays`) solve mutual radiation of identical
harvesters in one baffle; they are specific to that device and to a half-space.

## Decision

1. **Port models join the description.** An interface may carry a port model from a
   catalogue (`distributed::portModels()`): rigid, lumped impedance, Helmholtz resonator,
   lumped mechanical coordinate. Each names the existing code that computes it and carries
   exactly its parameters in units of their dimension, like the coupling models. Schema 1
   stays: the field is optional.
2. **One linear system for the acoustic network (modified nodal analysis).** The unknowns are
   the pressure at every aperture and the volume flow each radiating aperture sends into the
   medium. The equations are flow conservation at each aperture (actuator inflow = flow
   into the medium + into its ducts + into its device) and the free-field radiation relation
   p_i = sum_j Z_ij U_j, with Z_ij = j w rho G_ij / 4 pi from `acoustics::FreeFieldModel` for
   coupled pairs and the self radiation resistance rho c k^2 / 4 pi. Ducts are stamped as
   their exact plane-wave admittance (`acoustics::ductWavenumber`). Multiple scattering, ducts
   and devices are therefore solved together, never added as independent responses.
3. **Orders of interaction are reported, not used.** The same system split into the local
   part and the mutual free-field terms gives the independent responses (order 0) and single
   scattering (order 1). The solution is always the full one; the orders measure how wrong
   adding independent responses would be and which paths dominate.
4. **Energy is a result.** Injected = radiated + absorbed + lost in ducts is reported per
   term. The independent check is the far-field intensity integrated over a sphere, from the
   field rather than from the matrix.
5. **The full-wave run is the reference, not a coupling solver of the operator.**
   `fullWaveCheck` builds an FDTD problem of the same network (sources and lumped
   resonators in a free medium with absorbing boundaries) and compares it with the operator.
   `acoustic.fdtd` couplings are computed only there; the operator lists them.
6. **Mechanical couplings use the oscillator network.** Lumped mechanical ports with spring
   and damper couplings become an `oscillators::Network`; its driven response is the
   mechanical block of H. No transduction between domains is modelled in this stage; the
   cross blocks of H are zero and the result says so.
7. **Physics stays in `coupling/`** (`DistributedNetwork`, `DistributedFullWave`); the
   `distributed` module stays a description.

## Consequences

- A network result can always be traced to the models it used, and states its fidelity, its
  assumptions and the error of the independent-response approximation.
- Reflection from and transmission through structures between nodes are not computed: the
  operator is free field and ducts, and the full-wave run holds the free medium and the
  nodes' resonators only. The architecture document lists this.
- Stage 3 (sensing and local control) reads the sensors' outputs from this operator; stage 4
  changes port models through material states; stage 5 ledgers the energy terms.
