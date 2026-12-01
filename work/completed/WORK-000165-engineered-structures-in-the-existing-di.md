# WORK-000165: Engineered structures in the existing displays and the visualization engine

**Test-Run:** 20261130T190347-4118174
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-viii-visualization-integr-req-chat-20261128-088.md
**Requirements:** RES-META-030
**Decision:** ADR-000241
**Evidence:** VER-000168
**Test-Suites:** core, gui, cmake, audits

## Scope

Prompt 31, Part VIII (visualization), step 15 of its implementation order, under the track's constraint: the Prompt 28 visualization data model is being built by its own requests and is not on master yet, so this request uses the displays that exist, adds the conversions that feed them, and names what is missing; it builds no second visualization system.

## Implementation

- `src/core/fdtd/StructureDisplay.{h,cpp}` (new): `fieldResultOf` (the steady field of a focusing experiment, with or without the structure, as an `acoustics::FieldResult` for the existing field display and comparison), `compareMaps` (difference and ratio maps with extremes, means and totals), `structureOutline` (cells, regions, defects, graded and placed cells, resonators as shapes in world coordinates with a legend).
- `docs/requirements/metamaterials.md` RES-META-030; `docs/materials/ENGINEERED_WAVE_STRUCTURES.md` (Display); status rows naming the missing views.
- `src/core/coupling/EngineeredStructureVisualization.{h,cpp}` (new): datasets of the visualization engine for a focusing experiment (pressure phasor wrapped, energy density, intensity vectors, materials, instantaneous pressure over one period, gain over the reference run with a mask) and for a Bloch mode on its cell; fluid-displacement tracers (`grad p / (w^2 rho)`, magnified by a stated factor) flagged as visualization tracers with `tracerLegend`.

## Tests

- `tests/core/test_structure_display.cpp` (new, 3 tests): `StructureDisplay.TheSteadyFieldIsAnAcousticFieldResultWithTheSolversValuesAtTheirPlaces` (field values and positions equal the solver's; zero inside a rigid rod; the reference run; a shadow in the difference map), `.DifferenceMapsAndTotalsCompareTwoResultsOnTheSameGrid`, `.TheOutlineListsCellsRegionsDefectsGradingsAndResonators`.
- `tests/core/test_structure_visualization.cpp` (new, 3 tests): `StructureVisualization.APlaneWavesDatasetsHoldItsClosedForms` (pressure wrapped, energy density and intensity within 1 % of the plane wave's, the engine's glyphs and contours on them, wavefronts where cos(kx) = 0, gain 2), `.TracersShowTheFluidsDisplacementAndSayTheyAreTracers` (displacement |P| / (w rho c), no motion across the wave, legend), `.ABlochModeIsAFieldOnItsCell`.

## Regression impact and documentation

- New files only; no change to the render or app libraries (owned by the Prompt 28 work).
- Stated as missing: isosurfaces, volume rendering, intensity glyphs, wavefront surfaces, a band-diagram view, interactive target placement, linked comparison views, automatic placement of a computed field in the viewport; particle tracers are deliberately not shown.

## Traceability

REQ-CHAT-20261128-088 -> RES-META-030 -> WORK-000165 -> evidence (pending)

## Transitions

- 2026-12-01T00:02:26.029839+00:00 created in active by agent-dev-20261128212929-b0ddb3
- 2026-12-01T00:15:53.247037+00:00 active -> completed by agent-dev-20261128212929-b0ddb3
