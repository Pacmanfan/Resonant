# WORK-000055: Dispersion curves, band display data and mode inspection as an analysis

**Test-Run:** 20261129T040727-1251415
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-4-2-dispersion-curves-calculat-req-chat-20261128-079.md
**Requirements:** RES-META-021
**Decision:** ADR-000241
**Evidence:** VER-000055
**Test-Suites:** core, gui, cmake, audits

## Scope

Prompt 31, Part IV sections 4.2 (dispersion curves: 1D, 2D paths, high-symmetry and custom paths), 4.4 (band display data, mode selection) and 4.5 (mode analysis without overstated classification).

## Implementation

- `src/core/coupling/EngineeredStructureAnalyses.{h,cpp}` (new): the functional analysis `acoustic.periodic-bands` with two models (`acoustic.bloch.plane-wave`, modal; `acoustic.bloch.layered-transfer-matrix`, analytical, by the roots of the layered relation); the structure's description read from the analysis settings with design parameters applied; curves per band, gaps and directional gaps, the irreducible-zone statement, modes at a chosen point, long-wave speed, representations kept apart.
- `src/core/acoustics/BlochModes.{h,cpp}` (new): inspection of one Bloch mode: field on the cell, pressure and energy shares by region, participation ratio, group velocity, mirror parity, classification with evidence or `unclassified`.
- `src/core/coupling/FunctionalAnalyses.cpp`: the registration (two lines).
- `tests/core/test_reference_results.cpp`: the registry row of the new analysis.
- `docs/requirements/metamaterials.md` RES-META-021; `docs/materials/ENGINEERED_WAVE_STRUCTURES.md` (Dispersion curves and modes as an analysis); status rows.

## Tests

- `tests/core/test_periodic_bands_analysis.cpp` (new, 5 tests): `PeriodicBandsAnalysis.IsInTheCatalogueWithTwoModelsAndStatedFidelity`, `.SonicCrystalBandsGapsAndCurvesFromTheProjectsMaterials` (reference gap edges; a design parameter closing the gap), `.TheTwoModelsAgreeOnALayeredCell`, `.SettingsThatMakeNoSenseAreRefused`; `BlochModes.FieldEnergySharesGroupVelocityAndSymmetryOfAMode` (plane wave of the empty cell, standing wave at the zone edge, a deaf band found by its parity).
- `ReferenceResults.EverySolverAnalysisModelAndCouplingHasAnIndependentReference` covers the new analysis.

## Regression impact and documentation

- One more functional analysis in the catalogue: it appears in the Functional Structures panel, the services, Python and MCP through the existing registry; no interface changes.
- Limits stated: 1D and 2D; the panel plots the band curves, a band diagram with shaded gaps is data in the result and not yet a dedicated view; classifications are withheld when the evidence is ambiguous.

## Traceability

REQ-CHAT-20261128-079 -> RES-META-021 -> WORK-000055 -> evidence (pending)

## Transitions

- 2026-11-29T07:51:19.125725+00:00 created in active by agent-dev-20261128212929-b0ddb3
- 2026-11-29T09:16:30.824062+00:00 active -> completed by agent-dev-20261128212929-b0ddb3
