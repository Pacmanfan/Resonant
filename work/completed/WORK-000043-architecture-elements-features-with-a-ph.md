# WORK-000043: Architecture elements: features with a physical definition and a material, the origin and conditions of every value, revisions that never overwrite their source

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-2-1-material-architecture-supp-req-chat-20261128-095.md
**Requirements:** RES-FAM-030, RES-FAM-031, RES-FAM-032
**Decision:** ADR-000243
**Evidence:** VER-000044
**Test-Suites:** core, app, audits, layering
**Test-Run:** 20261128T235206-3189821

## Scope

Architecture elements: features with a physical definition and a material, the origin and conditions of every value, revisions that never overwrite their source

## Implementation

- `src/core/matter/MatterArchitecture.h`, `.cpp`: `Conditions` on `SourcedValue` (temperature, frequency, orientation, state; written only when stated); `Feature` and `RevisionRecord`; `Architecture::features` and `::history` (written only when present, so existing architectures keep their stored form); the content revision without the history; `revisionsDerivedFrom`; the provenance `calibrated`.
- `src/core/matter/ArchitectureElements.h`, `.cpp` (new): the feature kinds and shapes, their JSON, the checks (kind, shape, dimensions, material assignment, fractions, porosity stated twice), `bodyVolume`, `smallestDimension`, `regionVolume`, `featureFraction` (stated, computed or unknown), `elementsReport`, `propertyOrigins`, `describeChanges` and `deriveRevision`.
- `src/core/matter/SolverCapability.cpp`: a stack analysis warns that it does not resolve the features of a layer's region (RES-FAM-029).
- `src/core/services/Services.h`, `MatterServices.cpp`: `MatterService::evaluate` (elements, origins, history) and `deriveRevision`; `setArchitecture` refuses to replace the source of a revision; the capabilities list feature kinds, shapes, revision reasons and evaluations.
- `proto/resonant/v1/matter/matter_service.proto`, `src/automation_api/Handlers.cpp`, `python/resonant_api/mcp.py`, `docs/reference/PROTOBUF_API.md` (generated): `EvaluateArchitecture` and `DeriveArchitectureRevision`.
- `docs/requirements/architected_matter.md` (RES-FAM-030..032), `docs/materials/ARCHITECTED_MATTER.md`, `IMPLEMENTATION_STATUS.md`, `docs/requirements/requirements.txt`.

## Tests

- `tests/core/test_matter_elements.cpp` (new, 7 tests): a feature's definition and assignment with the fraction of ten spheres against 10 x 4/3 pi r^3 / V computed in the test; every kind, an unknown lattice fraction, a custom feature's definition, an empty channel; voids against the stated porosity; unchanged storage without the new elements; origins and conditions; a revision that names its source and leaves it unchanged; the stack analysis's warning.
- `tests/core/test_matter_services.cpp` (+2): the evaluations through the service; a derived revision and the protection of its source, with undo.
- `python/tests/test_matter_api.py` (+1): the same through the automation contract.
- The linked run classes `FunctionalServices.AnAnalysisRunsAsAJobAndItsResultBecomesStaleWhenTheGeometryChanges` as FLAKY (EXPECTED / PRE-EXISTING: it failed once with the machine at a load average of 30 and passed when run alone; this request does not touch it).
- Finished in the track's worktree: in the main checkout `core/unit` exceeded its 300 s limit three times without a failing case (runs 20261128T222505, T231513, T233914), because that tree's binary held every track's work in progress.

## Regression impact and documentation

- Architectures without features, history or value conditions are written exactly as before (tested), so their revisions and the example projects are unchanged.
- `SetArchitecture` now refuses to change an architecture that another one was derived from; nothing derived exists in earlier projects.
- Already satisfied before this request (audit row II.1): regions, layers, interfaces, graded regions, functional regions and spatially varying orientations (`MatterArchitecture.*`, `MaterialFields.*`); missing properties reported and never defaulted (`MatterMixing.*`, RES-FAM-008).

## Traceability

REQ-CHAT-20261128-095 -> RES-FAM-030, RES-FAM-031, RES-FAM-032 -> WORK-000043 -> evidence (pending)

## Transitions

- 2026-11-29T02:56:15.473556+00:00 created in active by agent-dev-20261128213103-dd8d61
- 2026-11-29T05:22:46.460967+00:00 active -> completed by agent-dev-20261128213103-dd8d61
