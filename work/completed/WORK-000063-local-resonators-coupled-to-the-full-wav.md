# WORK-000063: Local resonators coupled to the full-wave acoustic field

**Test-Run:** 20261129T101945-3827056
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-3-3-local-resonators-implement-req-chat-20261128-080.md
**Requirements:** RES-META-022
**Decision:** ADR-000241
**Evidence:** VER-000065
**Test-Suites:** core, gui, cmake, audits

## Scope

Prompt 31, Part III section 3.3 (step 7 of its implementation order): resonant inclusions coupled to the acoustic field, with the resonant response computed from the physical model.

## Implementation

- `src/core/fdtd/FdtdGrid.{h,cpp}`: `GridResonator` and `FdtdSolver::addResonator`: an acoustic mass, resistance and compliance attached to a fluid cell, stepped with the field's leapfrog (flow with the velocities, displaced volume with the pressure, resistance by the mean flow); stored and dissipated energy; refusals (cell not fluid, values not physical, a resonator the time step cannot follow).
- `src/core/fdtd/FdtdRun.{h,cpp}`: `Problem::resonators`, the flow of each resonator per step and its energies at the end; refused on the CUDA backend.
- `src/core/fdtd/StructureGrid.{h,cpp}`: `structureResonators`: the Helmholtz, mass-spring and membrane resonators of a structure's cells as grid resonators with their physical values (per metre in 2D from the cell's thickness); side branches refused as not lumped.
- `docs/requirements/metamaterials.md` RES-META-022; `docs/materials/ENGINEERED_WAVE_STRUCTURES.md` (Local resonators); status rows.

## Tests

- `tests/core/test_structure_resonators.cpp` (new, 6 tests): `LumpedResonator.ASideBranchOnADuctTransmitsAsTheClosedForm`, `.TheResonanceFollowsThePhysicalParametersOfTheResonator`, `.APeriodicArrayOpensTheHybridizationGapOfTheTransferMatrixModel`, `.FieldAndResonatorKeepTheirEnergyTogetherAndTheResistanceAccountsForTheRest`, `.ResonatorsOfAUnitCellBecomeGridResonatorsWithTheirPhysicalValues`, `.WhatTheSchemeCannotFollowIsRefused`.
- The scheme was first checked in a one-dimensional prototype against the side-branch formula.

## Regression impact and documentation

- The solver's step gains two calls that do nothing without resonators; the existing FDTD tests pass unchanged (results bit-identical: no resonator, no change to the fields).
- Limits stated: lumped elements small against the wavelength; CPU backend only; resistance or loss factor as stated values (no viscous or radiation model here); geometry-resolved resonators are computed but their frequencies are not validated against end-correction formulas.

## Traceability

REQ-CHAT-20261128-080 -> RES-META-022 -> WORK-000063 -> evidence (pending)

## Transitions

- 2026-11-29T10:42:54.910077+00:00 created in active by agent-dev-20261128212929-b0ddb3
- 2026-11-29T15:40:13.895732+00:00 active -> completed by agent-dev-20261128212929-b0ddb3
