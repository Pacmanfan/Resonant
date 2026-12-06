# WORK-000281: Sculpting Light phase 1: the optical engine (materials, sources, surfaces, tracer, irradiance, ledger, fidelity)

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-sculpting-light-phase-1-core-o-req-chat-20261206-002.md
**Requirements:** RES-COPT-002, RES-COPT-003, RES-COPT-006, RES-COPT-007, RES-COPT-011, RES-COPT-012, RES-COPT-013, RES-COPT-014, RES-COPT-015
**Decision:** ADR-000336
**Evidence:** VER-000287

## Scope

Sculpting Light phase 1 (the prompt's PART II, IV, V-materials, XI): the optical engine as the domain
`src/core/optics`, with no Qt, no OpenGL and no other domain. Not in scope: OpticsService, the GUI and the
automation interface (REQ-CHAT-20261206-006); inverse design (003-005); the demonstrations (007).

## Implementation

- `src/core/foundation/Types.{h,cpp}`: `PhysicsDomain::Optical` ("optical").
- `src/core/materials/Material.cpp`: the optical property set (`refractiveIndex`, `extinctionCoefficient`).
- `src/app/MaterialsDialog.cpp`, `src/app/forms/MaterialsDialog.ui`: the Optical domain in the editor.
- `src/core/services/ApplicationServices.cpp`: the capability `material-model.optical` (experimental).
- `src/core/optics/`:
  - `Sampling`: hashed and Halton samples; cones, cos^m cones, discs, normals.
  - `OpticalMaterialData`: dispersion models and the reference catalogue of eleven materials, with sources.
  - `OpticalMedium`: what a ray sees, from the catalogue, a library material or constants.
  - `OpticalSpectrum`: lines, rgb, Gaussian, table, black body, white LED; sampling by power.
  - `OpticalSource`: seven kinds.
  - `Interface`: reflection, Snell, TIR, Fresnel with complex indices.
  - `OpticalSurface`: plane, sphere, height field, mesh with a hierarchy.
  - `OpticalScene`: media, elements, targets, settings and the JSON format.
  - `Tracer`: the block-deterministic splitting tracer.
  - `Irradiance`, `EnergyLedger`, `OpticsFidelity`.
  - `OpticsJob`: a trace on the job manager.
- `tools/check_layering.py`: optics is a domain; no domain or domain-independent framework includes it, and it includes none.

## Tests

- `tests/core/test_optics_physics.cpp`: interface laws against closed forms; d-line indices; metals; media;
  a library material; surface intersections against brute force; slopes; the hierarchy; JSON.
- `tests/core/test_optics_sources.cpp`: each source kind's moments; spectra; determinism; JSON and refusals.
- `tests/core/test_optics_tracer.cpp`: the uniform beam; the cos^3/h^2 law; a slab's 2n/(n^2+1); the ledger
  with absorption, metal and truncation; TIR; a lens's back focal length; 1 vs 8 threads; scenes; the
  statement; the job.
- `tests/core/test_project.cpp`: `ProjectFormat.InvalidDocumentsAreRejectedWithTheReason` named `optical` as
  the unknown domain; it now names one that is still unknown (found by the first t2 run, 20261206T125616-1818131).

**Test-Run:** 20261206T131035-1882364

- t2 run 20261206T131035-1882364: PASS (FLAKY listed: `WaveStructureLibrary.APointDefectHoldsAStateAndALineDefectGuidesInsideTheGap`
  failed in its shard under load and passed alone; a wave-structure case this change does not touch). The first
  t2 run, 20261206T125616-1818131, failed on the project-format case above and on the root README's length (the
  README is changed by REQ-CHAT-20261206-011 in the same worktree, and fixed there).

## Regression impact and documentation

- A fifth `PhysicsDomain` value: every switch over the domains, the material editor, the project format
  (a material may now carry an optical set) and the capability catalogue. Loops that intentionally cover
  only the four energy domains are unchanged: AccountingStudies.cpp and MatterAnalyses.cpp.
- Two optics files first had names taken by other domains (Fidelity.cpp, Spectrum.cpp); qmake writes
  objects flat, so they were renamed OpticsFidelity and OpticalSpectrum.
- Documentation:
  - `docs/optics/OPTICAL_ENGINE.md` (new);
  - `docs/requirements/computational_optics.md`: RES-COPT-011..015, and verification for 002, 003, 006 and 007;
  - corrections to `docs/architecture/COMPUTATIONAL_OPTICS_ARCHITECTURE.md`: names, no Russian roulette,
    block determinism, the deposit, the ledger categories;
  - `IMPLEMENTATION_STATUS.md` (category 2);
  - `docs/README.md`, `docs/architecture/overview.md`, the requirements index.

## Traceability

REQ-CHAT-20261206-002 -> RES-COPT-002, RES-COPT-003, RES-COPT-006, RES-COPT-007, RES-COPT-011, RES-COPT-012, RES-COPT-013, RES-COPT-014, RES-COPT-015 -> WORK-000281 -> evidence (pending)

## Transitions

- 2026-12-06T17:52:44.512348+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-06T18:27:28.866513+00:00 active -> completed by agent-dev-20261204224355-fd84e4
