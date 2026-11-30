# WORK-000067: Wave propagation through finite engineered structures: reflected, transmitted, remainder

**Test-Run:** 20261129T192325-322837
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-v-wave-propagation-and-en-req-chat-20261128-081.md
**Requirements:** RES-META-023
**Decision:** ADR-000241
**Evidence:** VER-000091
**Test-Suites:** core, gui, cmake, audits

## Scope

Prompt 31, Part V section 5.1 (finite-structure propagation: incident, reflected, transmitted, attenuation, resonant response; reflected, transmitted and the rest kept apart), steps 8 and 9 of its implementation order. Focusing (5.2), energy verification (11.3) and concentration metrics (5.3) are REQ-CHAT-20261128-082 to -084; wave redirection and waveguiding (5.4, 5.5) are REQ-CHAT-20261128-082, localization (5.6) is REQ-CHAT-20261128-084.

## Implementation

- `src/core/fdtd/StructureExperiment.{h,cpp}` (new): `planeWaveResponse`: a plane-wave pulse onto a finite structure in a duct with rigid walls at the structure's edges and absorbing ends, the same run without the structure, and from the two the reflected, transmitted and remaining power fractions of the plane-wave order as spectra; mirror walls recognized (the duct then stands for an infinitely wide slab); cross-mode cut-off; residual energy; the cells' lumped resonators coupled; only the materials the structure uses set cell size and time step; refusals.
- `docs/requirements/metamaterials.md` RES-META-023; `docs/materials/ENGINEERED_WAVE_STRUCTURES.md` (Waves through a finite structure); status rows, with oblique incidence and angular distributions as Missing.

## Tests

- `tests/core/test_structure_propagation.cpp` (new, 5 tests): `StructurePropagation.AFinitePeriodicStackReflectsAndTransmitsAsItsTransferMatrices`, `.AnAttenuatingLayerAbsorbsWhatTheLayeredModelSaysAndItIsReportedAsTheRemainder`, `.AFiniteSonicCrystalStopsWavesWhereItsCellHasNoBlochState` (against the Bloch analysis; depth growing with the number of cells; rigid rods alike), `.ResonatorsOfTheCellsActInTheExperiment`, `.WhatTheExperimentCannotRepresentIsRefused`.

## Regression impact and documentation

- New files only.
- Not part of this request and stated in the status rows: oblique incidence and the angular distribution of scattered waves (REQ-CHAT-20261128-082 adds them to the open-region experiment; the duct experiment stays at normal incidence), guided modes along line defects (082), defect-state localization (084).
- The status row of oblique incidence was worded so that it does not promise a later request.

## Traceability

REQ-CHAT-20261128-081 -> RES-META-023 -> WORK-000067 -> evidence (pending)

## Transitions

- 2026-11-29T15:40:17.235971+00:00 created in active by agent-dev-20261128212929-b0ddb3
- 2026-11-30T00:41:21.054507+00:00 active -> completed by agent-dev-20261128212929-b0ddb3
