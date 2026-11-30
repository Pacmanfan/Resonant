# WORK-000123: Effective acoustic properties: long-wave homogenization and retrieval with validity

**Test-Run:** 20261130T024720-665792
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-vi-effective-material-pro-req-chat-20261128-085.md
**Requirements:** RES-META-027
**Decision:** ADR-000241
**Evidence:** VER-000126
**Test-Suites:** core, gui, cmake, audits

## Scope

Prompt 31, Part VI (effective material properties): effective-medium analysis, homogenization with its assumptions, frequency-dependent properties, negative effective properties by a defensible retrieval, and validity reporting; step 12 of its implementation order.

## Implementation

- `src/core/coupling/EngineeredStructureAnalyses.{h,cpp}`: the analysis `acoustic.effective-properties` with two models. `acoustic.effective.long-wave`: bulk modulus from the mean compressibility, density from the speed of the lowest Bloch band along each translation (direction dependence reported), validity up to a stated scale ratio with the phase-speed deviation at its top. `acoustic.effective.retrieval`: complex density and bulk modulus over frequency from the reflection and transmission of N cells (transfer matrices of layers with lumped resonators as shunts), through the existing impedance-and-index retrieval (`electromagnetics/Retrieval.h`, reused from coupling with the wavenumber mapped), flags, negative intervals labelled as retrieved, the N against 2N difference as uncertainty; an effective material only inside the validity range.
- `retrieveAcousticSlab`: the acoustic mapping of the retrieval.
- `tests/core/test_reference_results.cpp`: the registry row.
- `docs/requirements/metamaterials.md` RES-META-027; `docs/materials/ENGINEERED_WAVE_STRUCTURES.md` (Effective properties); status row.

## Tests

- `tests/core/test_effective_acoustics.cpp` (new, 4 tests): `AcousticRetrieval.AHomogeneousSlabGivesBackItsOwnDensityAndBulkModulus`; `EffectiveProperties.LongWaveLimitOfLayersAndRodsFollowsTheClosedForms` (thickness-weighted means, Rayleigh's form, anisotropy of a rectangular lattice, validity and its error measure), `.RetrievalAgreesWithTheLongWaveLimitAndFlagsWhereTheSlabIsNotAMaterial`, `.AResonatorLoadedDuctHasANegativeRetrievedBulkModulusWhereTheClosedFormPutsIt`.

## Regression impact and documentation

- One more functional analysis; the effective material it reports can be saved through the existing `CreateEffectiveMaterial` path (RES-META-011) unchanged.
- Limits stated: retrieval for one-dimensional chains only; no retrieval from full-wave runs of 2D structures; one isotropic component in the library; negative values reported, not stored.
- `tests/core/test_metamaterial_services.cpp`: the count of effective-medium analyses in the catalogue goes from 5 to 6 (the new acoustic.effective-properties); found by the first t2 (20261130T022323-400256), the only failure.

## Traceability

REQ-CHAT-20261128-085 -> RES-META-027 -> WORK-000123 -> evidence (pending)

## Transitions

- 2026-11-30T07:03:04.111724+00:00 created in active by agent-dev-20261128212929-b0ddb3
- 2026-11-30T07:56:56.197641+00:00 active -> completed by agent-dev-20261128212929-b0ddb3
