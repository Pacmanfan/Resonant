# WORK-000061: Adaptive physical systems: tunable resonators, tuning mechanisms and the retuning loop

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-6-adaptive-physical-systems-in-req-chat-20261128-128.md
**Requirements:** RES-ADS-020, RES-ADS-021, RES-ADS-022
**Decision:** ADR-000244
**Evidence:** VER-000067
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T111035-90432

## Scope

Prompt 34, sections 6 (adaptive physical systems: tunable resonators, tuning
mechanisms, passive, active and computational adaptation), 7.2 (the tracking
and retuning loop) and 11 (adaptive metamaterials and structures).

## Implementation

- **`src/core/oscillators/TunableNetwork.{h,cpp}`** (new): springs and dampers
  set by a control input within their range, the parametric work of tuning in
  the ledger, the natural frequencies for a control. `NonlinearNetwork`'s state
  model gains the dissipated power as an output.
- **`src/core/mechanics/TuningMechanisms.{h,cpp}`** (new): the axial preload of
  a pinned beam and the capacitive shunt of a piezoelectric transducer, with
  their ranges.
- **`src/core/coupling/AdaptivePlant.{h,cpp}`** (new): resonators on a moving
  base with cubic stiffness, tuning springs, coupling springs and
  piezoelectric loads, with their energy ledger and phasor solution.
- **`src/core/oscillators/NonlinearResponse.cpp`**: an equilibrium's potential
  is read from the stored-energy output by its position, no longer from the
  last output (the dissipated power now is the last one).
- **`src/core/coupling/AdaptiveLoop.{h,cpp}`**, `AdaptiveLoopJson.{h,cpp}`
  (new): the tracking and retuning loop (sensor, tracker, decision with a dead
  band, mechanism, actuator, verification of each adjustment, hold on loss of
  estimate, a supervisor over several resonators) and its control-energy
  account. The loop's `preload` and `shunt` mechanisms evaluate the laws of
  `mechanics/TuningMechanisms` (the tuning spring holds what the mechanism
  adds) and refuse a stroke that reaches the buckling load or a negative shunt.
- **`src/core/coupling/AdaptiveSystemStudies.cpp`** (new): the study kinds
  `adaptive-resonator` (with the same plant without the loop for comparison)
  and `tunable-bandgap`.

## Tests

- `TunableNetwork.*` (3): the frequency follows the control; the parametric
  work closes the ledger, with adiabatic invariance as the closed form; a
  tunable damper only dissipates.
- `TuningMechanisms.*` (2): the preloaded beam against the Rayleigh quotient by
  quadrature; the shunt against a time integration of the coupled equations.
- `AdaptivePlant.*` (3): the time-domain harvester against the existing phasor
  model; tuning and parametric work; a mechanical resonator, coupled units.
- `AdaptiveLoop.*` (5): following a drift; a preloaded beam as the mechanism
  (the run equals the idealized one with the actuator in units of tension; the
  recorded stiffness is the beam's law; buckling and a negative shunt are
  refused); actuator limits, a slow actuator, latency compensation; holding
  without a usable estimate and through a dropout; the supervisor's choice.
- `AdaptiveSystemStudies.*` (3): the comparison with the fixed plant and its
  verdict, including the cases in which adaptation does not help; refusals;
  the tunable band gap against its closed form and the Bloch decay.
- `ReferenceResults.*`: the entries `adaptive/adaptive-resonator` and
  `adaptive/tunable-bandgap`.

## Regression impact and documentation

- **Regression impact.** One more output (the dissipated power) at the end of
  the nonlinear network's state model. The first t2 found the two places that
  assumed the stored energy to be the last output: the equilibrium potential
  of `oscillators::equilibria` (fixed in `NonlinearResponse.cpp`) and
  `LinearSystem.TheLinearizationOfADuffingOscillatorAboutADisplacedEquilibriumIsTheAnalyticJacobian`,
  which now checks five outputs, the fifth (P = c v², stationary at rest)
  with a zero row. Nothing else existing changes.
- **Limitations, stated in `IMPLEMENTATION_STATUS.md` and the document.** Two
  tuning mechanisms; anything else is an idealized control input and is
  labelled so; no tunable mass, switched capacitor bank, variable geometry or
  material-state tuning; the loop tracks the excitation by the spectral peak;
  the band gap is a static parameter variation; no switchable inclusions,
  adaptive waveguiding or controlled localization.
- **Documentation.** `docs/physics/ADAPTIVE_SYSTEMS.md` (new);
  `adaptive_systems.md` RES-ADS-020..022; `REFERENCE_RESULTS.md`;
  `IMPLEMENTATION_STATUS.md`; `docs/README.md`; `requirements.txt`.

## Traceability

REQ-CHAT-20261128-128 -> RES-ADS-020, RES-ADS-021, RES-ADS-022 -> WORK-000061 -> evidence (pending)

## Transitions

- 2026-11-29T09:59:55.667910+00:00 created in active by agent-dev-20261128212947-2eb3fe
- 2026-11-29T16:23:35.324088+00:00 active -> completed by agent-dev-20261128212947-2eb3fe
