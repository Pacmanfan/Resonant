# WORK-000160: Distributed physical systems: the network operator from physical coupling models (Prompt 38 stage 2)

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-3-physical-coupling-between-di-req-chat-20261128-174.md
**Requirements:** RES-DPS-008, RES-DPS-009, RES-DPS-010, RES-DPS-011, RES-DPS-012, RES-DPS-013
**Decision:** ADR-000283
**Evidence:** VER-000159
**Test-Suites:** core, gui, audits
**Test-Run:** 20261130T190102-4043556

## Scope

Stage 2 of 8 of Prompt 38 (REQ-CHAT-20261128-174): nodes act on one another through modelled physics.
The network relation y(w) = H(w) x(w) is built from the port models of the interfaces and the
coupling models of the couplings, never from gains; feedback between nodes (multiple scattering)
is solved; every result says it is a reduced-order network model, and a full-wave run is its
reference.

## Implementation

- `src/core/distributed/DistributedSystem.{h,cpp}`: port models on interfaces (`portModels()`:
  acoustic.rigid, acoustic.impedance, acoustic.helmholtz, mechanical.lumped) with exactly their
  parameters in units of their dimension; optional field, schema 1 unchanged.
- `src/core/coupling/DistributedNetwork.{h,cpp}` (new): the acoustic network as one
  modified-nodal linear system (pressures and radiated flows of the apertures): free-field
  mutual radiation from `acoustics::FreeFieldModel` for the coupled pairs (one-way couplings in
  their direction), the self radiation resistance and the unflanged end reactance, duct
  admittances from `acoustics::ductWavenumber`, devices from `manipulators::helmholtzImpedance`
  and lumped impedances; mechanical ports and spring/damper couplings through
  `oscillators::drivenResponse`. H per input, y = H x, per-port and per-coupling energy, the
  orders of interaction (independent responses, single scattering) as paths and as the error of
  adding independent responses, `farFieldPower` (the independent energy check),
  `portInfluence`, `analyzeRegion` (contributions, interference, power gain against
  concentration), `sweepNetwork`; assumptions, warnings and what is not computed.
- `src/core/coupling/DistributedFullWave.{h,cpp}` (new): `fullWaveCheck` runs the same acoustic
  network in `fdtd::run` (volume-velocity sources, `fdtd::GridResonator` for Helmholtz ports,
  absorbing layers) and compares field points and resonator flows with the operator at the
  same cell centres; ducts and impedance ports are refused.
- `coupling/HarvesterArrays` (mutual radiation of harvesters in one baffle) was reviewed and not
  generalized: it is specific to that device and to a half-space.
- Requirements RES-DPS-008..013, ADR-000283, `docs/physics/DISTRIBUTED_NETWORK.md`, the
  architecture document, rows in `requirements.txt`, `decisions.txt`, `DECISIONS.md`,
  `docs/README.md`, `IMPLEMENTATION_STATUS.md`.

## Tests

- `tests/core/test_distributed_network.cpp` (new, 11 cases), each against an independent value:
  two monopoles (closed-form power W1 + W2 + 2 sqrt(W1 W2) sinc(kd) cos(dphi), the field by hand,
  the far-field sphere integral); delay r / c, phase -k r, attenuation e^(-alpha r) and the band
  warning; the matched monopole absorber's unitary limit lambda^2 / 4 pi; the symmetric Foldy
  pair q = p_inc / (Z_dev + Z_self + Z_12) and the screened case; the Helmholtz port's absorbed
  share at its lumped resonance and the sweep peak; the duct against `acoustics::solveNetwork`
  (pressures, duct loss, transmitted power); two masses on springs and dampers by Cramer's rule;
  interference gain 2 and power gain 1 + sinc(kd) of an in-phase pair, port influence, paths;
  the stated limits and refusals; the FDTD run (field points within 1.5 % and 0.01 rad, the
  resonator's flow 11 % low from the grid's cell reactance; asserted at 4 %, 0.05 rad and 15 %).
- `tests/core/test_distributed_architecture.cpp`: initializers for the new optional field.
- `tests/core/test_reference_results.cpp`: a `distributed` catalog (every available coupling and
  port model) with its references.

## Regression impact and documentation

- **Impact.** New files in coupling; an optional field on the distributed interface (old documents
  load unchanged). Nothing outside the distributed module reads it. The reference registry gains
  a catalog.
- **Documentation.** The physics document, the requirement file, ADR-000283, the architecture
  document (the operator, what is still not modelled), the indexes and `IMPLEMENTATION_STATUS.md`.
- **Limitations stated.** Compact monopole apertures; no reflection from or transmission through
  structures between nodes; no transduction between a node's acoustic and mechanical interfaces;
  the full-wave reference holds the free medium only.

## Verification

- t2 20261130T122742-634299 on master 9e2d0e4: core/unit (3 shards), app/gui (2 shards), app/gui-demos,
  layering and doc integrity PASS; audits/drift failed only on master's misnamed request file
  (DUPLICATE_REQUEST_ID REQ-CHAT-20261130-006), which the owner removed in e299681.
- t2 20261130T190102-4043556 (the linked run) after merging master e299681 (request files only): devsys/structure and the
  three audits PASS; the heavy groups were reused from the first run (inputs unchanged).

## Traceability

REQ-CHAT-20261128-174 -> RES-DPS-008, RES-DPS-009, RES-DPS-010, RES-DPS-011, RES-DPS-012, RES-DPS-013 -> WORK-000160 -> evidence (pending)

## Transitions

- 2026-11-30T16:54:54.601724+00:00 created in active by agent-dev-20261129232431-8704f6
- 2026-12-01T00:02:32.443717+00:00 active -> completed by agent-dev-20261129232431-8704f6
