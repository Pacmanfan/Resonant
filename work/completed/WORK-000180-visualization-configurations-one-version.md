# WORK-000180: Visualization configurations: one versioned, migrated document, reproducible across sessions and reruns

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-xvii-visualization-config-req-chat-20261128-029.md
**Requirements:** RES-VIS-081, RES-VIS-082, RES-VIS-083
**Decision:** ADR-000272
**Evidence:** VER-000183
**Test-Suites:** core
**Test-Run:** 20261202T123242-87041

## Scope

Prompt 28, Part XVII (step 18 of 21): every visualization configuration serializable
and reproducible - selected dataset, quantity, technique, colour mapping, transfer
functions, layer stack, camera position and orientation, probe locations, slices, time
position, playback, display options, rendering parameters - with preset import and
export, versioned and migrated.

## Implementation

- `src/core/visualization/Configuration`: `VisualizationConfiguration` (dataset references,
  layers, encodings and transfer functions by layer, `CameraState`, probes, `SlicePlane`s,
  `Playback` with bookmarks, display and rendering parameters, recorded migrations),
  `toJson` / `configurationFromJson` (`resonant.vis-configuration` v2, v1 migrated, newer
  refused), `missing` (datasets the registry lacks or whose source differs),
  `referencesOf`.

## Tests

- `tests/core/test_visualization_configuration.cpp` (2): a configuration saves and reads
  back to the same document (and lists missing datasets); older documents are migrated with
  the migration recorded and newer ones refused.

## Regression impact and documentation

- New files only (core, tests).
- Documentation: `docs/requirements/visualization.md` (RES-VIS-081..083), the ADR,
  `IMPLEMENTATION_STATUS.md`, `docs/README.md`, `DECISIONS.md`, the requirement and
  decision manifests.

## Traceability

REQ-CHAT-20261128-029 -> RES-VIS-081, RES-VIS-082, RES-VIS-083 -> WORK-000180 -> evidence (pending)

## Transitions

- 2026-12-01T00:37:04.676691+00:00 created in active by agent-dev-20261129101237-91b41e
- 2026-12-02T17:44:07.617817+00:00 active -> completed by agent-dev-20261129101237-91b41e
