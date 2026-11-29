# WORK-000049: Acoustic models of engineered structures: heterogeneous media, layered fluids, fidelity

**Test-Run:** 20261129T010554-4037333
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-iii-physical-wave-models--req-chat-20261128-077.md
**Requirements:** RES-META-018
**Decision:** ADR-000241
**Evidence:** VER-000048
**Test-Suites:** core, gui, cmake, audits

## Scope

Prompt 31, Part III sections 3.1, 3.2, 3.4 and 3.5 (step 3 and 8 of its implementation order): the acoustic formulation for heterogeneous and piecewise media with interface conditions, spatially varying properties and graded distributions, the elastic foundation's honest status, and model fidelity. Local resonators (3.3) are REQ-CHAT-20261128-080.

## Implementation

- `src/core/fdtd/StructureGrid.{h,cpp}` (new): `rasterizeStructure` writes an assembly into the full-wave grid's cell materials (rigid and pressure-release treatments, cells per material, cells across the smallest feature, what the grid does not hold); `applyMediumField` sets cells from a property field, exactly or in stated levels with the largest deviation.
- `src/core/acoustics/LayeredAcoustics.{h,cpp}` (new): transfer matrices of fluid layers (Helmholtz equation per layer, continuity of pressure and normal velocity), reflection / transmission / absorbed power at normal and oblique incidence, Bloch wavenumber and stop bands of a repeated cell.
- `src/core/metastructure/Fidelity.{h,cpp}` (new): the six fidelity classes with their assumptions.
- `docs/requirements/metamaterials.md` RES-META-018; `docs/materials/ENGINEERED_WAVE_STRUCTURES.md` (Acoustic models, Elastic waves, Fidelity classes); status rows, including elastic metamaterials as Missing.

## Tests

- `tests/core/test_structure_acoustics.cpp` (new, 7 tests): `LayeredAcoustics.InterfaceMatchingLayerAndHalfWaveWindowFollowTheClosedForms`, `.ObliqueIncidenceCriticalAngleAndAttenuation`, `.PeriodicLayersFollowTheDispersionRelationAndFiniteStacksDecayInTheStopBand`; `StructureGrid.AStructureIsWrittenIntoTheGridWithItsMaterialsAndStatedLimits`, `.HeterogeneousMediaFromPropertyFieldsExactOrInStatedLevels`, `.TheFullWaveSolverAgreesWithTheLayeredModelOnAPeriodicStack` (two formulations, pass bands and stop band); `Fidelity.SixClassesWithTheirAssumptions`.

## Regression impact and documentation

- New files only; the full-wave solver itself is unchanged (a structure is geometry and material for its existing equations).
- Limits stated: stepped geometry, 255 materials per grid, solids as fluids, 2D validation; no elastic metamaterial solver is claimed.

## Traceability

REQ-CHAT-20261128-077 -> RES-META-018 -> WORK-000049 -> evidence (pending)

## Transitions

- 2026-11-29T05:33:59.776641+00:00 created in active by agent-dev-20261128212929-b0ddb3
- 2026-11-29T06:39:58.748947+00:00 active -> completed by agent-dev-20261128212929-b0ddb3
