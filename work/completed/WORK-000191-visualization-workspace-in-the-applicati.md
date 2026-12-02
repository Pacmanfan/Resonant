# WORK-000191: Visualization workspace in the application and the Demo Studio's layers action (Prompt 28 Part XVIII)

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-xviii-demo-studio-integra-req-chat-20261128-030.md
**Requirements:** RES-VIS-084, RES-VIS-085, RES-VIS-086
**Decision:** ADR-000273
**Evidence:** VER-000184
**Test-Suites:** app
**Test-Run:** 20261202T124513-186710

## Scope

Prompt 28, Part XVIII (step 19 of 21): extend the existing Demo Studio - not rebuild
it - so demonstrations select visualization layers, change rendering techniques, animate
fields, control the camera, keep plots and 3D views in step, display probes, transition
between configurations, save and restore presentation states and capture deterministic
screenshots; audit demonstrations A-H, preserve them and record which techniques improve
each; prepare the foundations of the planned demonstrations without fabricated physics.

## Implementation

- `src/app/VisualizationWorkspace`: the window's registry, layer stack (one
  `LayerStackRenderer` added to the viewport's renderer), time, probes and presentation
  states (visualization configurations); `importResults` (the displayed acoustic field, the
  latest full-wave and electromagnetic results, through the adapters); transitions along
  the Living Wave Engine's eased camera paths; screenshots with a SHA-256 of their pixels;
  `demoAction` (the `layers` operations).
- `src/app/MainWindow`: `connectVisualization`, `visualization()`.
- `src/app/DemoController`: the `layers` action (run and replay); `src/core/demo/Demo.cpp`:
  the action's name.
- `docs/visualization/DEMOS.md`: the action's operations, the audit of A-H, the planned
  demonstrations' foundations and what is missing.

## Tests

- `tests/app/test_visualization_demo.cpp` (1): a demonstration imports the acoustic
  result, adds a layer, probes it, saves a state, changes the colour map and the technique,
  moves the camera, transitions back - and its screenshots are deterministic (the same state
  the same digest, another map another digest, the restored state the first digest).
- The existing demonstrations: `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults`
  (unchanged sequences).

## Regression impact and documentation

- `MainWindow`, `DemoController`, `Demo.cpp`: additive (one member and accessor, one
  action); the stack renderer draws nothing until a layer is added.
- Documentation: `docs/requirements/visualization.md` (RES-VIS-084..086), the ADR,
  `docs/visualization/DEMOS.md`, the Demo Studio's sequence format, `IMPLEMENTATION_STATUS.md`,
  `docs/README.md`, `DECISIONS.md`, the requirement and decision manifests.

## Traceability

REQ-CHAT-20261128-030 -> RES-VIS-084, RES-VIS-085, RES-VIS-086 -> WORK-000191 -> evidence (pending)

## Transitions

- 2026-12-02T17:44:44.330969+00:00 created in active by agent-dev-20261129101237-91b41e
- 2026-12-02T17:47:08.264489+00:00 active -> completed by agent-dev-20261129101237-91b41e
