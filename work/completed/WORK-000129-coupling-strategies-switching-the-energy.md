# WORK-000129: Coupling strategies, switching, the energy of control and its limits

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-7-multiphysics-coupling-build--req-chat-20261128-156.md
**Requirements:** RES-FPCM-013, RES-FPCM-014, RES-FPCM-015, RES-FPCM-016
**Evidence:** VER-000143
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261130T035402-1354854

## Scope

Prompt 36b, stage 4 - sections 7, 11, 12 and 13: coupling strategies, the dynamics
of switching (commanded versus actual), the energy of control, operating limits and
uncertainty.

## Implementation

- **`src/core/coupling/FpcmSwitching.{h,cpp}`** (new): a channel's transition
  through its drive (first order, tau = R C, or the material's tau), quasi-static
  steps labelled so, threshold and hysteresis laws refused; the supply's work, the
  drive's loss and the layer's store integrated and checked as a two-stage chain;
  the cost of a cycle, its power and temperature rise with the envelope's classes;
  Monte Carlo propagation of the parameters' uncertainties to a response property.

## Tests

- `tests/core/test_fpcm_switching.cpp` (new): the transition's lag, settling time
  and energies against their finite-time closed forms, the chain's join; the
  quasi-static step; the hysteretic law refused; a cycle's cost, power and
  temperature rise and their classes; the spread of the prestress from a 10 %
  uncertain d31 (mean, standard deviation, interval, reproducibility).
- The t2 run is linked below.

## Regression impact and documentation

- Additive.
- `docs/requirements/fpcm.md` (RES-FPCM-013..016), `IMPLEMENTATION_STATUS.md`, the
  manifest.

## Limitations

- The channel is a linear capacitance; dielectric loss and an energy-recovering
  drive are not modelled.
- No ferroelectric switching, hysteresis or fatigue model: cycles are counted
  against a stated endurance, not simulated.
- The temperature rise needs a stated thermal resistance; no thermal field is
  solved.

## Traceability

REQ-CHAT-20261128-156 -> RES-FPCM-013, RES-FPCM-014, RES-FPCM-015, RES-FPCM-016 -> WORK-000129 -> evidence (pending)

## Transitions

- 2026-11-30T07:22:28.069219+00:00 created in active by agent-dev-20261128212938-380e63
- 2026-11-30T08:54:47.013026+00:00 active -> completed by agent-dev-20261128212938-380e63
