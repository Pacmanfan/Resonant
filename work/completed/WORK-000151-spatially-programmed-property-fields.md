# WORK-000151: Spatially programmed property fields

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-5-spatially-programmable-mater-req-chat-20261128-157.md
**Requirements:** RES-FPCM-017, RES-FPCM-018, RES-FPCM-019
**Evidence:** VER-000154
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261130T190104-4045208

## Scope

Prompt 36b, stage 5 - section 5: spatially programmable material properties - local
and graded commands, property maps at the cells' resolution, consistency between
state, geometry and discretization.

## Implementation

- **`src/core/coupling/FpcmPropertyFields.{h,cpp}`** (new): configurations (one
  command per cell), their property maps (cell-constant, with kind, revision,
  fidelity, resolution and envelope per cell), graded configurations from a
  matter::PropertyField with their discretization error, configurations from the
  solved control field, resampling by integer factors only.

## Tests

- `tests/core/test_fpcm_property_fields.cpp` (new): a checkerboard of short and
  open shunts makes the stiffness map of their closed forms; points read their
  cell, outside points are refused; a graded voltage ramp gives a linear prestress
  map with its envelope classes; the solved field of a segmented electrode drives
  the cells (the reduced-order value under it, a small one beyond); refinement,
  coarsening and the refusal of other ratios.
- The t2 run is linked below.

## Regression impact and documentation

- Additive.
- `docs/requirements/fpcm.md` (RES-FPCM-017..019), `IMPLEMENTATION_STATUS.md`, the
  manifest.

## Limitations

- Regular cell grids over rectangular regions; graded fields along one axis.
- A coarsened value is the arithmetic mean of the merged cells, not an effective
  (homogenized) property of the merged region.

## Traceability

REQ-CHAT-20261128-157 -> RES-FPCM-017, RES-FPCM-018, RES-FPCM-019 -> WORK-000151 -> evidence (pending)

## Transitions

- 2026-11-30T08:55:26.815229+00:00 created in active by agent-dev-20261128212938-380e63
- 2026-11-30T16:52:18.825042+00:00 active -> verification by agent-dev-20261128212938-380e63: master merged (the duplicate WORK-000114 row removed); the batch is re-applied and re-verified
- 2026-11-30T16:52:19.727511+00:00 verification -> active by agent-dev-20261128212938-380e63: re-applied on merged master; awaiting its t2
- 2026-12-01T00:01:21.732351+00:00 active -> completed by agent-dev-20261128212938-380e63
