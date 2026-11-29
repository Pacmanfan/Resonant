# WORK-000048: Hierarchy: levels, references to lower-level descriptions that are never copies, and user-defined architecture from the geometry tools

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-2-2-hierarchical-architecture--req-chat-20261128-096.md
**Requirements:** RES-FAM-033, RES-FAM-034
**Decision:** ADR-000243
**Evidence:** VER-000047
**Test-Suites:** core, app, audits, layering
**Test-Run:** 20261129T005301-3934881

## Scope

Hierarchy: levels, references to lower-level descriptions that are never copies, and user-defined architecture from the geometry tools

## Implementation

- `src/core/matter/MatterArchitecture.h`, `.cpp`: `Reference`; `Architecture::level` and `::references` (written only when present); the validation calls the hierarchy checks.
- `src/core/matter/Hierarchy.h`, `.cpp` (new): the six levels, the kinds of reference (architecture, multiscale representation, wave-structure unit cell, library material, geometry), the constructions (parametric, imported, procedural, unit-cell assembly, spatial assignment, Boolean), `geometryRevision` (the content key of a scene object's geometry), `resolveReference`, `validateHierarchy` (targets, descending levels, cycles, regions, stale revisions, what each construction needs), `hierarchyOf` (the resolved tree, deep revision, distinct definitions) and `usedBy`.
- `src/core/services/MatterServices.cpp`: the `hierarchy` evaluation; the capabilities list levels, reference kinds and constructions; `DeleteArchitecture` refuses an architecture that others refer to.
- `docs/requirements/architected_matter.md` (RES-FAM-033, -034), `docs/materials/ARCHITECTED_MATTER.md`, `IMPLEMENTATION_STATUS.md`, `docs/requirements/requirements.txt`.

## Tests

- `tests/core/test_matter_hierarchy.cpp` (new, 5 tests): a unit cell referenced by two components and never copied, with the deep revision following the cell and the own revision not; a pinned reference going stale; what does not descend (levels, cycles, missing targets, unknown regions, an assembly without counts); constituents, parametric geometry with its content key, imported files, a Boolean construction recorded and said not to be evaluated, a wave-structure cell named and not looked up; unchanged storage without a hierarchy.
- `tests/core/test_matter_services.cpp` (+1): the hierarchy through the service, a refused level, and a cell that cannot be deleted while it is used.

## Regression impact and documentation

- Architectures without a level or references are written as before (tested): revisions and examples are unchanged.
- `DeleteArchitecture` now refuses an architecture that another refers to.
- Already satisfied before this request (audit row II.2 and III.5): parametric geometry kinds of scene objects, spatial material assignment by sub-volume regions (`MatterArchitecture.AMultimaterialStructureWithRegions`), seeded RVE generators (`Microstructure.*`). Not available: solid Boolean operations (recorded, not evaluated) and reading of imported CAD files (named with their checksum).

## Traceability

REQ-CHAT-20261128-096 -> RES-FAM-033, RES-FAM-034 -> WORK-000048 -> evidence (pending)

## Transitions

- 2026-11-29T05:23:46.756824+00:00 created in active by agent-dev-20261128213103-dd8d61
- 2026-11-29T06:06:00.493543+00:00 active -> completed by agent-dev-20261128213103-dd8d61
