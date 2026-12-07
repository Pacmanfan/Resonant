# WORK-000295: Sculpting Light PART VIII: the optical engine through OpticsService and the automation interface

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-sculpting-light-part-viii-api--req-chat-20261206-006.md
**Requirements:** RES-COPT-031, RES-COPT-032, RES-COPT-002
**Decision:** ADR-000336
**Evidence:** VER-000300
**Test-Run:** 20261206T194124-3330732
**Test-Suites:** core

## Scope

Sculpting Light PART VIII (prompt §17): the optical engine exposed through the existing
service and protobuf architecture. Scenes, sources, materials, surfaces and target
distributions are configured. Forward simulations, inverse designs, sensitivity and
comparative analyses run now or as jobs, with progress. Results, irradiance maps and
geometry are retrieved, and data exported. The eight Sculpting Light configurations are
reachable by the same operations. There is no demonstration-only path: one funnel under one
service, which the GUI workspace and Demo Studio of phase 5 (REQ-CHAT-20261206-007) will call.

## Implementation

- `src/core/coupling/OpticsOperations.{h,cpp}` (new): the one funnel.
  - It finds the examples folder and builds the catalog.
  - It resolves documents: inline, an example, a kept scene or a file, with fidelity and
    ray overrides.
  - It validates by kind (scene, caustic, chromatic study, multi-condition, spatial).
  - It runs `validate`, `forward`, `design`, `analysis`, `sensitivity` and `compare`. Each
    builds the result document (`resonant.optics-result`: report, maps, geometry, designed
    scene, analysis) and keeps the run's objects.
  - `selectOpticsResult` reduces a result to the summary. `exportOptics` writes JSON, CSV,
    STL/OBJ solids (`fabrication::buildRelief`) and the engine's own outputs.
  - It lives in coupling because export uses the fabrication domain; the optics domain
    stays independent (layering PASS).
- `src/core/services/OpticsServices.cpp` (new), `Services.h`, `ProjectServices.cpp`:
  `OpticsService`.
  - Permissions: read; modify for scenes; execute for jobs; files for "file" documents and
    export.
  - Scenes are kept in the project extension `optics` with their base folder. `setScene`,
    `setScenePart` and `deleteScene` are undoable copies of the project, validated by the
    engine first.
  - `evaluate` runs now; `start` runs a job (`OpticsJob`: progress and cancellation through
    `JobContext`). Results are kept by the session, and the latest six runs' objects in full
    (`kKeptRuns`).
  - The inputs (materials, scenes, earlier results) are taken on the owner thread when a
    call arrives, so a job never reads the session from its worker.
- `proto/resonant/v1/optics/optics_service.proto` (new): ten RPCs. `Struct` payloads; a
  member's value as `Value`; jobs as `Job`.
- `src/automation_api/Handlers.cpp`: the ten handlers.
- `python/resonant_api/mcp.py`: ten tools. `google.protobuf.Value` is now described as any
  JSON value and `ListValue` as an array; before, they were described by their oneof fields.
- `docs/reference/PROTOBUF_API.md` regenerated.

## Tests

- `tests/core/test_optics_service.cpp` (new, 7 cases, about 33 s):
  - `OpticsOperations.TheCatalogListsTheEightConfigurations`.
  - `OpticsOperations.EveryConfigurationIsAValidDocumentOfItsKind`, with refused requests
    (no document, two documents, a path in an example id, a foreign format, a bad
    fidelity, an unknown operation).
  - `OpticsOperations.EveryConfigurationIsDesignedThroughTheFunnel`: all eight at preview
    fidelity, about 31 s.
  - `OpticsService.ScenesAreKeptEditedAndUndone`.
  - `OpticsService.AForwardSimulationReturnsItsMapsAndLedger`.
  - `OpticsService.ADesignJobIsAnalysedSweptComparedAndExported`: progress reaches 1; the
    shaped beam is more uniform; the designed scene traces; analysis with inset 2; the
    relief sweep from 0 to full height raises uniformity; comparison; export of
    `element.stl`, `element.obj`, the CSVs and the engine's `report.json`.
  - `OpticsService.AJobIsCancelledAndPermissionsAreChecked`: a read-only caller is refused
    changes, jobs, files and export.
- `python/tests/test_optics_api.py` (new, 5 cases), against the headless host over the
  socket:
  - the catalog;
  - a scene kept from an example, edited member by member (source, distribution), run by
    name and deleted;
  - a design job polled through `JobService` with rising progress, then its geometry, a
    direction sweep and an STL export;
  - refusals;
  - the MCP tool levels.
- `AutomationApi.TheDispatcherImplementsExactlyTheContractsMethods` covers the new RPCs.

## Regression impact and documentation

- Regression impact:
  - Additive: a new service member, new RPCs and new MCP tools. The schema check shows no
    breaking change against the baseline, and the layering check passes.
  - The MCP schema change touches only fields of type `Value` or `ListValue`.
  - A defect found while testing and fixed: in `scenes()`, iterating `.items()` of a
    temporary JSON read a destroyed object.
  - Protobuf `Struct` numbers arrive as doubles, so "rays" accepts any whole number.
  - The proto field is named `evaluation`, as in FPCM: a field named `request` collides
    with the Python client's own parameter.
- Documentation:
  - `docs/optics/API_AND_AUTOMATION.md` (new);
  - RES-COPT-031..032 in `docs/requirements/computational_optics.md`, and the index row;
  - `COMPUTATIONAL_OPTICS_ARCHITECTURE.md` §5: results are kept by the session, not in the
    project as §5 first planned; §6 plan row;
  - `IMPLEMENTATION_STATUS.md`, `docs/README.md`, `OPTICAL_ENGINE.md`;
  - `PROTOBUF_API.md` (generated).

## Traceability

REQ-CHAT-20261206-006 -> RES-COPT-031, RES-COPT-032, RES-COPT-002 -> WORK-000295 -> evidence (pending)

## Transitions

- 2026-12-07T00:27:43.065545+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-07T01:01:12.319317+00:00 active -> completed by agent-dev-20261204224355-fd84e4
