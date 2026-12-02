# WORK-000192: The Visualization dock: layers, properties, probe, time, slices, camera, comparison and presets in the application (Prompt 28 Part XIX)

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-xix-gui-integration-creat-req-chat-20261128-031.md
**Requirements:** RES-VIS-087, RES-VIS-088, RES-VIS-089
**Decision:** ADR-000274
**Evidence:** VER-000189
**Test-Suites:** app
**Test-Run:** 20261202T133615-527175

## Scope

Prompt 28, Part XIX (step 20 of 21): a coherent visualization workspace in the
application - layer manager, rendering technique selector, physical quantity selector,
colour-map editor, transfer-function editor, probe tools, time, slice, camera and comparison
controls, preset browser - without overcrowding the primary workspace (contextual,
expandable controls, useful defaults, discoverable).

## Implementation

- `src/app/VisualizationPanel` with its form `src/app/forms/VisualizationPanel.ui` (the layout
  in Qt Designer, like every panel; the engine's catalogs fill its lists in code): the dock's sections (Layers, Layer, Probe, Time, Slice,
  Camera, Compare, Presets, Diagnostics) over the workspace; contextual controls (transfer
  function for volumes, glyph scale and density for glyph techniques); defaults that fit
  the data; refusals shown with their reason.
- `src/app/MainWindow`: the dock (Panels > Visualization, closed by default),
  `visualizationPanel()`; `src/app/HelpTopics`: its help topic.
- `help/src/ui/visualization-workspace.md`: the dock's help page.

## Tests

- `tests/app/test_visualization_panel.cpp` (2): layers created with defaults, a colour map
  and range edited, the technique switched (a misfit refused and said), a probe read, the time
  stepped (the probe reads the next frame), two runs compared as a diverging difference
  layer, a state saved and restored, a layer hidden from its check box, diagnostics; a
  demonstration's layers appear in the dock.

## Regression impact and documentation

- `MainWindow` and `HelpTopics`: additive (one dock, one topic); the dock is closed by
  default, so the existing layout is unchanged.
- Documentation: `docs/requirements/visualization.md` (RES-VIS-087..089), the ADR, the help
  page, `IMPLEMENTATION_STATUS.md`, `docs/README.md`, `DECISIONS.md`, the requirement and
  decision manifests.

## Traceability

REQ-CHAT-20261128-031 -> RES-VIS-087, RES-VIS-088, RES-VIS-089 -> WORK-000192 -> evidence (pending)

## Transitions

- 2026-12-02T17:48:11.641589+00:00 created in active by agent-dev-20261129101237-91b41e
- 2026-12-02T18:44:09.269700+00:00 active -> completed by agent-dev-20261129101237-91b41e
