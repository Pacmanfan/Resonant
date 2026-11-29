# WORK-000077: The Electric Bell: optimization with the existing framework

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-6-3-optimization-integrate-wit-req-chat-20261128-067.md
**Requirements:** RES-BELL-023
**Evidence:** VER-000074
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T133511-1423145

## Scope

Prompt 30 (the Electric Bell), step 11 of 17: Part VI.3, optimization with
the existing framework.

## Implementation

- **`src/core/coupling/ElectricBellOptimization.{h,cpp}`** (new): the adapter
  `conversion.electric-bell`.
  - Variables: the system's design parameters by path with bounds, and the
    transducer's material as a categorical variable over tabulated ceramics.
  - Quantities: load power, conversion efficiency, capture ratio, voltage,
    current, deflection, strain, stress, drive and resonance frequencies,
    coupling, mass, piezoelectric volume; bandwidth and Q on request.
  - Models: reduced-order and modal. Each design at its own power resonance
    or at the stated drive.
  - Stated limits as a required manufacturing constraint; a report mode
    that flags; relaxing them silently refused.
- **`src/core/coupling/OptimizationRegistry.cpp`:** the adapter is
  registered with the others.

## Tests

- `tests/core/test_bell_optimization.cpp` (new), four cases: the adapter's
  variables, quantities, models and refusals; the most powerful and the most
  efficient load found by the engine, different, and equal to a direct
  sweep; a Pareto front of power against mass over length and load, with
  each candidate's provenance and a chosen design written back and kept as a
  revision; stated limits required of every problem, violating designs kept
  as infeasible, the material as a choice.
- The t2 run is linked below.

## Regression impact and documentation

- One line in the adapter registry; the other adapters are unchanged.
- `docs/physics/ELECTRIC_BELL.md` ("Optimization"), `IMPLEMENTATION_STATUS.md`,
  the requirement manifest.

## Limitations

- The adapter designs within the family of baffled layered cantilevers with
  a prescribed source.
- Power against piezoelectric thickness does not conflict at a fixed damping
  ratio (a thinner beam loses less); the documented trade-off is power
  against mass.
- An optimized design is a prediction of the model.

## Traceability

REQ-CHAT-20261128-067 -> RES-BELL-023 -> WORK-000077 -> evidence (pending)

## Transitions

- 2026-11-29T17:46:13.712528+00:00 created in active by agent-dev-20261128212938-380e63
- 2026-11-29T18:46:07.128793+00:00 active -> completed by agent-dev-20261128212938-380e63
