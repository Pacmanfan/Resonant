# WORK-000153: Inverse design of the cells' configuration

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-10-inverse-design-and-control--req-chat-20261128-159.md
**Requirements:** RES-FPCM-024, RES-FPCM-025, RES-FPCM-026
**Evidence:** VER-000161
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261130T190108-4047758

## Scope

Prompt 36b, stage 7 - section 10: inverse design of control configurations with the
existing optimization framework, physically achievable states only, sensitivity.

## Implementation

- **`src/core/coupling/FpcmOptimization.{h,cpp}`** (new): the adapter
  `fpcm.programmable-wave` (categorical cell variables limited to the mechanism's
  shunts, the baseline field computed once, quantities per target, power, switched
  cells, peak); designs as commanded snapshots and back; the plate, source and
  targets from JSON; the cells' sensitivity.
- **`src/core/coupling/OptimizationRegistry.cpp`**: the adapter registered.

## Tests

- `tests/core/test_fpcm_optimization.cpp` (new): the adapter's variables, choices and
  quantities; the baseline as its own reference with its power balance; a resistive
  cell changing the field; invalid choices, cells and models refused; a choice the
  mechanism cannot produce refused at binding; an exhaustive sweep of two cells
  agreeing with direct solutions; the promoted design as a valid commanded snapshot
  rebuilt into the configuration; the sensitivity of every cell.
- The t2 run is linked below.

## Regression impact and documentation

- Additive; one registration in OptimizationRegistry.cpp.
- `docs/requirements/fpcm.md` (RES-FPCM-024..026), `IMPLEMENTATION_STATUS.md`, the
  manifest.

## Limitations

- Discrete shunt states; continuous capacitances and electrode segmentation are not
  design variables yet.
- Each evaluation solves a plate (seconds): large arrays need many evaluations.

## Traceability

REQ-CHAT-20261128-159 -> RES-FPCM-024, RES-FPCM-025, RES-FPCM-026 -> WORK-000153 -> evidence (pending)

## Transitions

- 2026-11-30T08:55:38.706407+00:00 created in active by agent-dev-20261128212938-380e63
- 2026-11-30T16:52:21.811678+00:00 active -> verification by agent-dev-20261128212938-380e63: master merged (the duplicate WORK-000114 row removed); the batch is re-applied and re-verified
- 2026-11-30T16:52:22.691095+00:00 verification -> active by agent-dev-20261128212938-380e63: re-applied on merged master; awaiting its t2
- 2026-12-01T00:01:47.370705+00:00 active -> completed by agent-dev-20261128212938-380e63
