# WORK-000154: Programmable structures stage 8: visualization datasets, the panel, the service, API and MCP

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-16-scientific-visualization-in-req-chat-20261128-140.md
**Requirements:** RES-PGM-038, RES-PGM-039, RES-PGM-040
**Decision:** ADR-000258
**Evidence:** VER-000167
**Test-Suites:** core, app, layering, audits
**Test-Run:** 20261130T190142-4067555

## Scope

REQ-CHAT-20261128-140, stage 8 of 10 of Prompt 35: scientific visualization, the workspace and the
automation interface (sections 16, 17 and 18): datasets of the visualization engine, the
Programmable Structures panel, the service, its protobuf API, Python client and MCP tools.

## Implementation

- `src/core/coupling/ProgrammableVisualization.{h,cpp}`: configuration geometry, connectivity, the
  simulated motion of a transition, the wave field along the channels, the frame model's response,
  drive and energy series as `visualization::FieldDataset`s grouped by domain.
- `src/core/coupling/ProgrammableOperations.{h,cpp}`: every operation by name (evaluations, design
  edits, state changes, performed transitions) with the core's checks.
- `src/core/coupling/ProgrammableSceneSync.{h,cpp}`: a state shown as scene objects of the existing
  kinds, one group per structure.
- `src/core/services`: `ProgrammableStructureService` (Services.h, ProjectServices.cpp,
  ProgrammableServices.cpp); `proto/resonant/v1/programmable/programmable_service.proto` (8 RPCs);
  `src/automation_api/Handlers.cpp`; `python/resonant_api/mcp.py` (8 tools).
- `src/app`: `ProgrammablePanel` (tabs Structure with design edits, Connections, Configurations with
  save, restore and compare, Transitions with playback and perform, Waves, Mechanics, Energy,
  Manufacturing), `ProgrammableController`, the dock in `MainWindow`.
- `examples/programmable/waveguide-router.resonant`; help page Programmable Structures; generated
  `docs/api/PROTOBUF_API.md`, the help API reference and `docs/help/DOCUMENTATION_COVERAGE.md`.

## Tests

- Core: `ProgrammableServices.*` (4 cases: the catalog, the structures and evaluations that change
  nothing; state changes and edits through the core's checks as undoable steps; a transition
  performed only when feasible; the scene's computed datasets).
- GUI: `ProgrammablePanelTest.*` (4 cases in the real main window: structure, configurations and
  their physical differences, undo; a transition simulated, played back, shown in the scene and
  performed only when feasible; wave responses plotted from their numbers, the ledger and the
  export; design and configuration edits through the core's checks).
- Python: `python/tests/test_programmable_api.py` against the headless host.
- The scripts/run_tests.py run is linked below as **Test-Run:**.

## Regression impact and documentation

- Additive registrations in the service hub, the protobuf handlers, the MCP tool table and the
  main window.
- Documentation: RES-PGM-038..040, `docs/programmable/WORKSPACE_AND_AUTOMATION.md`, the help page,
  `docs/requirements/requirements.txt`, `docs/README.md`, `IMPLEMENTATION_STATUS.md`.

## Limitations

- The scene display uses the existing primitive kinds (capsules as cylinders); deformations are
  datasets, not scene geometry; the panel's plot is the application's line plot.

## Traceability

REQ-CHAT-20261128-140 -> RES-PGM-038, RES-PGM-039, RES-PGM-040 -> WORK-000154 -> evidence (pending)

## Transitions

- 2026-11-30T09:01:18.677726+00:00 created in active by agent-dev-20261129104852-c8369e
- 2026-12-01T00:16:02.179150+00:00 active -> completed by agent-dev-20261129104852-c8369e
