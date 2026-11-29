# WORK-000072: The Electric Bell: analytical validation, numerical convergence and independent verification

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-ix-experimental-validatio-req-chat-20261128-064.md
**Requirements:** RES-BELL-016, RES-BELL-017
**Evidence:** VER-000068
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T112326-221793

## Scope

Prompt 30 (the Electric Bell), step 8 of 17: Part IX.1 (analytical
validation), IX.2 (numerical convergence) and IX.3 (independent
verification). Measurement comparison and calibration (IX.4, IX.5) are
REQ-CHAT-20261128-072.

## Implementation

- **`src/core/coupling/ElectricBellValidation.{h,cpp}`** (new):
  `validateBell` computes a report for any design, check by check, each with
  its reference, expected and computed value, error, tolerance and verdict.
  - Analytical: the forced response against the scalar closed form, the
    free decay of the damped resonator against the damped harmonic
    oscillator, the charge on shorted electrodes, the open-circuit voltage,
    the open- against the short-circuit resonance, the power in the
    resistor.
  - Convergence: time-step refinement, the face's quadrature refined (the
    spatial resolution of the load), modal truncation; mesh refinement is
    named as not applicable (these models have no mesh).
  - Independent: time against frequency domain, the partitioned against the
    direct coupled solve, load and radiation through the absorption
    cross-section.
  - Conservation: the steady state's, the transient's and the rectifier's
    balance.
  - A check that does not apply is listed as such with the reason.
- **`docs/verification/ELECTRIC_BELL_VALIDATION.md`** (new): the report of
  the reference configuration and the references of every model the
  milestone adds.

## Tests

- `tests/core/test_bell_validation.cpp` (new), two cases: the reference
  passes every check, with the kinds the request names; other designs (a
  short circuit, a plane wave over a housing off resonance with an RC load,
  a rectifier) are validated too, with the checks that do not apply named.
- The registry of independent references is unchanged: the validation is a
  report over existing models, not a new solver.
- The t2 run is linked below.

## Regression impact and documentation

- New files only.
- `docs/verification/ELECTRIC_BELL_VALIDATION.md`, `docs/README.md`,
  `IMPLEMENTATION_STATUS.md`, the requirement manifest.

## Limitations

- No measurement of a real device exists: every reference is analytical or a
  second formulation.
- The checks cover the reduced-order and modal models; the spatially
  resolved model is compared with them in REQ-CHAT-20261128-065.

## Traceability

REQ-CHAT-20261128-064 -> RES-BELL-016, RES-BELL-017 -> WORK-000072 -> evidence (pending)

## Transitions

- 2026-11-29T16:18:54.568854+00:00 created in active by agent-dev-20261128212938-380e63
- 2026-11-29T16:40:18.073439+00:00 active -> completed by agent-dev-20261128212938-380e63
