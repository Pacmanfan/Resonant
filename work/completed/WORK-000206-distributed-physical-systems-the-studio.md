# WORK-000206: Distributed physical systems: the studio, visualization and automation (Prompt 38 stage 6)

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-13-distributed-physical-system-req-chat-20261128-178.md
**Requirements:** RES-DPS-032, RES-DPS-033, RES-DPS-034, RES-DPS-035, RES-DPS-036, RES-DPS-037
**Decision:** ADR-000303
**Evidence:** VER-000213
**Test-Suites:** core, app, audits
**Test-Run:** 20261204T005406-3690827

## Scope

Stage 6 of 8 of Prompt 38 (REQ-CHAT-20261128-178): the Distributed Physical Systems Studio (13.1
network editor, 13.2 node inspection, 13.3 network operation, 13.4 network analysis), its
visualization (14) and the automation interfaces (18; the MCP tool rows are an open item: `python/resonant_api/mcp.py`
was held by the completed REQ-CHAT-20261202-007 throughout), on the stage 1 to 5 core
(description, network operator, coordination engine, material ports, resilience and ledger).

## Implementation

- `src/core/coupling/DistributedCoordination.{h,cpp}`: the run is `CoordinationEngine` (resumable;
  `runCoordination` steps it to its end, bit for bit the old result); changes of the medium
  (`EnvironmentChange`) and operating states (`ModeChange`) join faults and moves as scheduled
  events, never before the next epoch.
- `src/core/coupling/DistributedSession.{h,cpp}` (new): `NetworkOperation` (initialize, start,
  pause, step, resume, stop, reset, run, extend; faults, the medium, moves and modes while it
  runs; simulated and wall-clock time apart); the run options as JSON with unknown keys refused.
- `src/core/coupling/DistributedAnalysis.{h,cpp}` (new): drives (maximum, focused, none,
  explicit), filtered views, `inspectNode`, `analyzeNetwork`.
- `src/core/coupling/DistributedVisualization.{h,cpp}` (new): `distributedScene` (network, wave,
  material, control, energy datasets; the ledger's energy pathway), `particleVelocityAt`.
- `src/core/coupling/DistributedOperations.{h,cpp}` (new): the catalog, `editDistributed`,
  `evaluateDistributed` (describe, view, solve, sweep, region, influence, inspect, analyze,
  resilience, energy, coordinate, compareStrategies, compareOptimization, stability, validation,
  scene, export, replay).
- `src/core/services/DistributedServices.cpp` (new), `Services.h`, `ProjectServices.cpp`:
  `DistributedSystemService`; `proto/resonant/v1/distributed/distributed_service.proto` (7 RPCs),
  `src/automation_api/Handlers.cpp`; `docs/reference/PROTOBUF_API.md` regenerated (additions only).
- `src/app/DistributedController.*`, `DistributedPanel.*`, `NetworkView.*`, `SceneDatasets.*` and `JsonTree.*` (a scene's datasets into the visualization workspace; a result as a tree - shared by the studios),
  `src/app/forms/DistributedPanel.ui` (new), `MainWindow.{h,cpp}`, `forms/MainWindow.ui`: the
  Distributed Systems panel and its dock.
- `examples/distributed/cooperative-focusing.resonant` (new); `help/src/core-concepts/distributed-systems.md`
  (new); `tools/help/coverage.py` and `docs/help/DOCUMENTATION_COVERAGE.md`.
- Requirements RES-DPS-032..037, ADR-000303, `docs/distributed/STUDIO_AND_AUTOMATION.md`,
  `docs/architecture/DISTRIBUTED_ARCHITECTURE.md`, rows in `requirements.txt`, `decisions.txt`,
  `DECISIONS.md`, `docs/README.md`, `IMPLEMENTATION_STATUS.md`, `examples/README.md`.

## Tests

- `tests/core/test_distributed_studio.cpp` (16 cases): the engine stepped and paused equals the
  batch run bit for bit; a live fault equals the planned fault; a change of the medium against the
  closed-form monopole in air and water; a mode change against the closed-form sum; the session's
  states and clocks; options round trip; edits under the description's rules; filtered views;
  inspection; analysis (routes as sums of latencies, the coherent optimum exactly); particle
  velocity against central differences of the field and the monopole's closed-form intensity;
  the scene's datasets apart and on one time axis; full interference on a symmetry plane; a study
  exported and replayed bit for bit; every evaluation of the example; the service (undoable edits,
  the operation, permissions).
- `tests/app/test_distributed_panel.cpp` (5 cases): the map and its filters, editing with drag and
  undo, inspection, the operation with its clocks, strategies, analysis and the viewport.
- `python/tests/test_distributed_api.py` (4 cases) against the headless host.
- The 40 existing distributed cases (stages 1 to 5) pass unchanged on the refactored engine.

## Regression impact and documentation

The refactor of `runCoordination` changes no result (the stage 3 to 5 tests and the bit-for-bit
test). Shared hubs got appended rows or lines only. Open item: the seven MCP tool rows of
`DistributedSystemService` (held path, see Scope); the RPCs, the protobuf contract and the Python
client are complete and tested. Limitations stated in the requirement, the studio document and
`IMPLEMENTATION_STATUS.md`: edits of the system act at the next
initialization; a change of the medium does not reach wave-mediated channels' transfer; operations
live in the session; no anisotropy or orientation for lumped material ports; no reflection from
walls; no field between epochs.

## Traceability

REQ-CHAT-20261128-178 -> RES-DPS-032, RES-DPS-033, RES-DPS-034, RES-DPS-035, RES-DPS-036, RES-DPS-037 -> WORK-000206 -> evidence (pending)

## Transitions

- 2026-12-04T03:41:45.417725+00:00 created in active by agent-dev-20261203215921-9d1c49
- 2026-12-04T06:14:34.724309+00:00 active -> completed by agent-dev-20261203215921-9d1c49
