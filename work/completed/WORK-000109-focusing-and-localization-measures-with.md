# WORK-000109: Focusing and localization measures with definitions, defect states, ring-down, and the analysis acoustic.structure-focusing

**Test-Run:** 20261130T015331-121057
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-5-3-energy-concentration-provi-req-chat-20261128-084.md
**Requirements:** RES-META-026
**Decision:** ADR-000241
**Evidence:** VER-000116
**Test-Suites:** core, gui, cmake, audits

## Scope

Prompt 31, Part V sections 5.3 (quantitative measures of focusing, each defined mathematically, on regions the user can inspect) and 5.6 (localization: defect states, local resonances, standing-wave localization, spatially concentrated modal energy, the localization region quantified), and the focusing part of Part XI section 11.5, step 11 of its implementation order.

## Implementation

- `src/core/coupling/EngineeredStructureAnalyses.{h,cpp}`: the analysis `acoustic.structure-focusing`: a structure (an assembly, or a rod lens designed from `settings.lens`), the source, the frequency, the computed region and the target and reference regions in the settings; the measures of `acoustics/FocusMetrics.h` as metrics, their written definitions and the regions in the result, the energy density along and across the focus with and without the structure as curves, an optional frequency sweep with the operating range.
- `demos/scenarios/energy-focusing-metamaterial.json`: the focusing-structure stage is available.
- `tests/core/test_reference_results.cpp`: the registry row.
- `docs/requirements/metamaterials.md` RES-META-026; `docs/materials/ENGINEERED_WAVE_STRUCTURES.md` (Measures of focusing); status row.
- `src/core/acoustics/Localization.{h,cpp}` (new): `localization` (peak, participation ratio, the half-peak region connected to the peak with its area, equivalent radius, share and centroid, on any density map), `pointDefectSupercell` and `defectStates` (states of a point-defect supercell inside the host's complete gap narrowed by the crystal's own supercell: frequency, defect-cell share, decay toward the supercell's edge, the measures, the spread that is the coupling of neighbouring defects, the truncation's convergence).
- `src/core/fdtd/CavityExperiment.{h,cpp}` (new): `cavityRingdown`: a Gaussian pulse inside a finite structure in an open region, the probe's record after it, resonances by the matrix pencil (frequency, decay rate, quality factor, their spread).
- The analysis `acoustic.structure-focusing` also reports the localization measures of its energy-density map (metrics focus.participation, focus.localizationRadius, focus.localizationShare).

## Tests

- `tests/core/test_structure_focusing_analysis.cpp` (new, 2 tests): `StructureFocusingAnalysis.MeasuresWithDefinitionsAndRegionsAndSensitivityToTheGeometry` (gain, ratios consistent with their definitions, focus on the axis, definitions and regions in the result, weaker rods giving a weaker concentration), `.RefusesWhatItCannotMeasure`.
- The measures themselves are verified on closed forms in `tests/core/test_focus_metrics.cpp` (REQ-CHAT-20261128-082).
- `tests/core/test_localization.cpp` (new, 4 tests): `Localization.AGaussianSpotHasItsClosedFormMeasures` (half-peak radius, share 1/2, PR = 4 pi sigma^2 / S), `.AUniformMapIsNotLocalizedAndTwoSpotsAreTwoRegions`, `.ARemovedRodHoldsAStateInsideTheGapThatDecaysIntoTheCrystal` (inside the gap, concentrated, decaying, coupling of neighbours falling with their distance, converged to 0.2 %), `.TheDefectRingsInAFiniteCrystalAndKeepsItsEnergyLongerBehindMoreCladding` (the full-wave ring-down on the same geometry 5 % below the supercell's upper-bound frequency, as the two formulations' measured discretization errors allow; Q from 38 to 186 with one more row of cladding).

## Regression impact and documentation

- One more functional analysis in the catalogue (panel, services, Python, MCP through the existing registry).
- Limits stated: regions are set in the analysis settings, not placed interactively in the viewport; 2D.
- A finding recorded in the test: for these heavy rods the plane-wave frequencies converge slowly from above (the host's gap edges move 1 % from 5 to 8 harmonics), and the full-wave frequency rises 1.2 % when its grid is halved; the two formulations agree to 5 % at the affordable resolutions, which is what the test asserts and what the documentation says.

## Traceability

REQ-CHAT-20261128-084 -> RES-META-026 -> WORK-000109 -> evidence (pending)

## Transitions

- 2026-11-30T04:46:39.398262+00:00 created in active by agent-dev-20261128212929-b0ddb3
- 2026-11-30T07:02:32.703519+00:00 active -> completed by agent-dev-20261128212929-b0ddb3
