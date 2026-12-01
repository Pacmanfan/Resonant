# WORK-000149: The layer stack over one dataset registry and its renderer

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-xiii-visualization-layer--req-chat-20261128-026.md
**Requirements:** RES-VIS-071, RES-VIS-072, RES-VIS-073
**Decision:** ADR-000269
**Evidence:** VER-000151
**Test-Suites:** core, app
**Test-Run:** 20261130T191450-68683

## Scope

Prompt 28, Part XIII (step 15 of 21): any number of visualization layers - geometry,
scalar fields, contours, volumes, glyphs, streamlines, particles, isosurfaces - each with
its own visibility, opacity, colour scale, quantity, time source and rendering quality,
several over the same simulation state, drawn without corrupting depth.

## Implementation

- `src/core/visualization/VisualizationScene`: `Technique`, `QuantitySelection`, `Layer`,
  `DatasetRegistry` (shared pointers), `LayerStack` (add, update, remove, move, visibility,
  find, `check` against the data, `resolve` the quantity), JSON `resonant.vis-layers` v1,
  colour-scale JSON.
- `src/render/LayerStackRenderer`: one render layer that builds each technique's layer from
  the stack and the registry, rebuilds only what changed, keeps why a layer is not drawn,
  follows the scene's time, and draws the visible layers in order.
- `src/render/LayerStackRenderer` draws its layers a hair in front of a panel's own display of the
  same result (depth range [0, 0.99999]) and scales a volume's extinction to its diagonal (stated).
- `src/core/visualization/TransferFunction`: the table takes a signed quantity's opacity from its
  magnitude on a symmetric scale (`signedMagnitude`, documented, now applied).

## Tests

- `tests/core/test_visualization_scene.cpp` (2): layers ordered, hidden and resolved from
  one dataset; techniques checked against the data and the stack's round trip.
- `tests/app/test_layer_stack_render.cpp` (1, the real OpenGL pipeline): the stack drawn in
  order, hidden, changed and refused layer by layer, rebuilding only the layer changed.
- `tests/core/test_visualization_volume.cpp` (+ signed table): transparent at zero, equally opaque
  at +v and -v, coloured by the sign.

## Regression impact and documentation

- New files (core, render, tests); `TransferFunction::table` changes only for `signedMagnitude`
  transfer functions (symmetric scales), which drew a uniform haze before.
- Documentation: `docs/requirements/visualization.md` (RES-VIS-071..073), the ADR,
  `docs/visualization/TECHNIQUES.md`, `IMPLEMENTATION_STATUS.md`, `docs/README.md`,
  `DECISIONS.md`, the requirement and decision manifests.

## Traceability

REQ-CHAT-20261128-026 -> RES-VIS-071, RES-VIS-072, RES-VIS-073 -> WORK-000149 -> evidence (pending)

## Transitions

- 2026-11-30T08:46:02.172073+00:00 created in active by agent-dev-20261129101237-91b41e
- 2026-12-01T00:28:30.162257+00:00 active -> completed by agent-dev-20261129101237-91b41e
