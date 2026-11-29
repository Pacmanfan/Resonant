# WORK-000046: Material assignment for engineered wave structures, with provenance and uncertainty

**Test-Run:** 20261129T002201-3659787
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-2-5-material-assignment-suppor-req-chat-20261128-076.md
**Requirements:** RES-META-017
**Decision:** ADR-000241
**Evidence:** VER-000045
**Test-Suites:** core, gui, cmake, audits

## Scope

Prompt 31, Part II section 2.5 (step 3 of its implementation order): material assignment at cell, region, inclusion, layer and interface level; anisotropic and frequency-dependent properties where the solver supports them; provenance and uncertainty preserved.

## Implementation

- `src/core/metastructure/CellAssembly.{h,cpp}`: `MaterialAssignment` (level, target, optional cell, material) and `Assembly::assignments`, applied in order after gradings and defects; validation of levels, targets, cells and empty materials; JSON.
- `src/core/acoustics/StructureMaterials.{h,cpp}` (new): the acoustic view of a library material at a stated frequency (density, speed of sound, attenuation) with the provenance of each value, the least certain one, sources, standard uncertainties and their propagation to impedance and bulk modulus, frequency tables and validity ranges; `resolveStructureMaterials` for a whole structure with the uses by level and the limits the acoustic solvers have (isotropic scalars, one value per material in a time-domain run, interface materials listed and not modeled).
- `docs/requirements/metamaterials.md` RES-META-017; `docs/materials/ENGINEERED_WAVE_STRUCTURES.md` (Materials); status row.

## Tests

- `tests/core/test_metastructure_materials.cpp` (new, 3 tests): `StructureMaterials.AssignedAtCellRegionInclusionLayerAndInterfaceLevel`, `.AcousticViewKeepsProvenanceUncertaintyAndFrequencyDependence` (uncertainties against the first-order formulas), `.ResolvedForAStructureWithUsesByLevelAndStatedLimits` (refusals name the cell).

## Regression impact and documentation

- Assemblies without assignments are unchanged (the existing model tests pass). No solver changes.
- Limits stated: anisotropic acoustic properties are not represented (the library's acoustic set is scalar); interface materials are traceability only.

## Traceability

REQ-CHAT-20261128-076 -> RES-META-017 -> WORK-000046 -> evidence (pending)

## Transitions

- 2026-11-29T05:18:56.005588+00:00 created in active by agent-dev-20261128212929-b0ddb3
- 2026-11-29T05:33:22.920233+00:00 active -> completed by agent-dev-20261128212929-b0ddb3
