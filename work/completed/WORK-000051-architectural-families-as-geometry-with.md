# WORK-000051: Architectural families as geometry with their own relations; fibre laminae; declared functions as measurable objectives

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-iii-architectural-familie-req-chat-20261128-097.md
**Requirements:** RES-FAM-035, RES-FAM-036, RES-FAM-037, RES-FAM-038
**Decision:** ADR-000243
**Evidence:** VER-000053
**Test-Suites:** core, app, audits, layering
**Test-Run:** 20261129T034804-1085285

## Scope

Architectural families as geometry with their own relations; fibre laminae; declared functions as measurable objectives

## Implementation

- `src/core/matter/Families.h`, `.cpp` (new): the families (cubic, octet-truss, tetrahedral, gyroid, diamond, primitive, closed-cell-cubic, custom-implicit) with their parameters, their geometry (`insideSolid`), closed forms (exact or first order), the count on a low-discrepancy sequence with its error, `voxelize`, `rveSpecification`, hybrids, `parameterForDensity`, `gradedDensity`, each family's relations; `unidirectionalLamina`, `laminaOfRegion`, `elasticSetOf`; the function kinds with their measuring quantities and `functionSupport`.
- `src/core/matter/ArchitectureElements.h`, `.cpp`: a feature that names a family takes its fraction from it (basis `family`); a family that does not fit is refused.
- `src/core/matter/MatterArchitecture.h`, `.cpp`: `Function::intent` (written only when present); the validation warns about functions that are only labels and refuses unknown families.
- `src/core/services/MatterServices.cpp`: the evaluations `families`, `functions` and `lamina`; the capabilities list the families and the function kinds.
- `docs/requirements/architected_matter.md` (RES-FAM-035..038), `docs/materials/ARCHITECTED_MATTER.md`, `IMPLEMENTATION_STATUS.md`, `docs/requirements/requirements.txt`.

## Tests

- `tests/core/test_matter_families.cpp` (new, 9 tests): the cubic lattice's exact closed form against the count (within 0.06 %); the first-order forms of the octet and tetrahedral lattices approached from below; sheet areas against the literature values (within 1.2 %); the parameter for a density and graded cells; hybrids, a custom implicit sphere against 4/3 pi r^3, the cell as an RVE of the existing generator; conduction through the voxelized cells by the potential homogenization against each family's relation; Halpin-Tsai against its series and parallel limits and the fibre direction through lamination theory; declared functions (every named metric exists in the analyses' catalogue); a feature's fraction from its family.
- `tests/core/test_matter_services.cpp` (+1): the three evaluations through the service.

## Regression impact and documentation

- The validation now warns about a declared function that states neither a target nor an intent (`function-is-a-label`); the example architectures have such functions and stay valid (a warning).
- Already satisfied before this request (audit row III): compositions with Gibson-Ashby and the bounds (`MatterMixing.*`), laminates and multilayers as stacks (`MatterMechanics.*`), particle composites through the estimators, user-defined geometry (RES-FAM-034). Stochastic cells are the multiscale generators (`Microstructure.*`); non-periodic and defective lattices are the wave structures' assemblies (RES-META-016).

## Traceability

REQ-CHAT-20261128-097 -> RES-FAM-035, RES-FAM-036, RES-FAM-037, RES-FAM-038 -> WORK-000051 -> evidence (pending)

## Transitions

- 2026-11-29T06:06:41.385854+00:00 created in active by agent-dev-20261128213103-dd8d61
- 2026-11-29T08:58:00.333121+00:00 active -> completed by agent-dev-20261128213103-dd8d61
