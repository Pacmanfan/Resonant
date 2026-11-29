# WORK-000050: Coupled nonlinear resonators: energy by resonator and coupling, transfer and localization

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-5-nonlinear-coupling-and-inter-req-chat-20261128-125.md
**Requirements:** RES-ADS-010, RES-ADS-011
**Decision:** ADR-000244
**Evidence:** VER-000050
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T022148-427112

## Scope

Prompt 34, section 5 (nonlinear coupling and interacting resonators): coupled
resonators with nonlinear elements and nonlinear coupling, mode splitting,
energy transfer, localization and beating, with the energy of each resonator,
of the coupling, the dissipation and the external work over time; resonators
that are not connected are not treated as a coupled array.

## Implementation

- **`src/core/oscillators/EnergyTransfer.{h,cpp}`** (new): whether two
  coordinates are connected; the transfer between two resonators from a
  transient's ledger (largest fraction, time, remainder, exchange period,
  localization); the network linearized about a position, for its modes.
- **`src/core/coupling/AdaptiveCouplingStudies.cpp`** (new): the study kind
  `coupled-resonators`.
- `AdaptiveStudies.cpp`, `AdaptiveStudySupport.h`: the kind's registration.

## Tests

- `EnergyTransfer.*` (7): the beat of identical linear resonators against its
  closed form and the linear network's own analysis; detuning against
  coupled-mode theory and the uncoupled limit; the self-trapping threshold of
  two coupled Duffing oscillators (the discrete self-trapping dimer); a cubic
  coupling whose transfer grows with amplitude; the ledger of a driven, damped
  pair; the modes of two pendulums on a torsional spring; the study kind and
  its refusal of independent resonators.
- `ReferenceResults.*`: the entry `adaptive/coupled-resonators`.

## Regression impact and documentation

- **Regression impact.** New files only; the transient integration is the one
  of REQ-CHAT-20261128-123.
- **Limitations, stated in `IMPLEMENTATION_STATUS.md` and the document.**
  Lumped resonators; beams and membranes through their modal parameters;
  internal resonance, synchronization and nonlinear normal modes are not
  analysed by a dedicated method; the energy-exchange plots are data for the
  existing plot widget (the panel comes with REQ-CHAT-20261128-131).
- **Documentation.** `docs/physics/NONLINEAR_COUPLED_RESONATORS.md` (new);
  `adaptive_systems.md` RES-ADS-010, -011; `REFERENCE_RESULTS.md`;
  `IMPLEMENTATION_STATUS.md`; `docs/README.md`; `requirements.txt`.

## Traceability

REQ-CHAT-20261128-125 -> RES-ADS-010, RES-ADS-011 -> WORK-000050 -> evidence (pending)

## Transitions

- 2026-11-29T05:53:46.065391+00:00 created in active by agent-dev-20261128212947-2eb3fe
- 2026-11-29T07:35:41.103589+00:00 active -> completed by agent-dev-20261128212947-2eb3fe
