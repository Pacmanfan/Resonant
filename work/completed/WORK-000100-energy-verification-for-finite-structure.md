# WORK-000100: Energy verification for finite structures: the solver's audit, the pulse's energy, a ledger

**Test-Run:** 20261129T231701-2519732
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-11-3-energy-verification-for-f-req-chat-20261128-083.md
**Requirements:** RES-META-025
**Decision:** ADR-000241
**Evidence:** VER-000102
**Test-Suites:** core, gui, cmake, audits

## Scope

Prompt 31, Part XI section 11.3 (energy verification for finite structures) with Part V's request to distinguish reflected, transmitted, absorbed and stored energy, step 10 of its implementation order; the flagship scenario's missing energy stage.

## Implementation

- `src/core/fdtd/FdtdGrid.{h,cpp}`: `EnergyBox`, `EnergyAudit`, `FdtdSolver::addEnergyBox` and `boxEnergy`: per step, the exact discrete flux through each face of a box (`dt * area * v * (p(t) + p(t + dt)) / 2`), the absorbed energy and the source and resonator work per cell, derived from the scheme so that the balance closes to rounding.
- `src/core/fdtd/FdtdRun.{h,cpp}`: `Problem::energyBoxes` and their records (CPU backend).
- `src/core/fdtd/StructureExperiment.{h,cpp}`: `PlaneWaveEnergy`: the incident energy of the pulse split into reflected, transmitted, absorbed, taken by resonators and stored, with the residual; the pulse's spectrum.
- `src/core/coupling/AccountingAdapters.{h,cpp}`: `fullWaveLedger`, the experiment as a ledger of the accounting framework.
- `src/core/coupling/EngineeredStructureAnalyses.{h,cpp}`: the analysis `acoustic.structure-transmission` (full-wave experiment with the energy table, ledger and balance; layered transfer matrices).
- `demos/scenarios/energy-focusing-metamaterial.json`: the energy stage and the energy-accounting support are available.
- `tests/core/test_reference_results.cpp`: the registry row.
- `docs/requirements/metamaterials.md` RES-META-025; `docs/materials/ENGINEERED_WAVE_STRUCTURES.md` (Energy of a full-wave run); status rows.

## Tests

- `tests/core/test_structure_energy.cpp` (new, 3 tests): `EnergyAudit.ABoxBalancesSourceWorkFluxAbsorptionAndStoredEnergyToRounding` (three boxes in an open region with a lossy and a rigid block: residual below 1e-10 of the throughput), `.APlaneWavesFluxIsItsIntensityTimesTheAreaAndTime` (closed form), `StructureEnergy.IncidentEnergyIsReflectedTransmittedAbsorbedOrStoredWithTheResidualReported` (a stop band as reflection, a foam layer as absorption, resonators booked as resonators; the audit against the spectra of the same experiment).
- `tests/core/test_structure_transmission_analysis.cpp` (new, 2 tests): the two models agree; the ledger passes the accounting framework's balance.
- The audit's formulas were first verified in a one-dimensional prototype (residual 1e-15 of the throughput).

## Regression impact and documentation

- The solver's step gains the audit only when boxes are added; without them nothing changes (the existing FDTD tests pass).
- The flagship scenario's readiness file changes: `DemoScenarios.*` checks that the capability it now names exists.
- Limits stated: CPU backend; the incident energy from the empty-duct run; no momentum or radiation force of the field.

## Traceability

REQ-CHAT-20261128-083 -> RES-META-025 -> WORK-000100 -> evidence (pending)

## Transitions

- 2026-11-30T02:38:30.875127+00:00 created in active by agent-dev-20261128212929-b0ddb3
- 2026-11-30T04:45:23.762450+00:00 active -> completed by agent-dev-20261128212929-b0ddb3
