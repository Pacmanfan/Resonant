# WORK-000095: Flow lines and LIC: streamlines, pathlines, streaklines, tracers and line integral convolution

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-6-3-streamlines-implement-vect-req-chat-20261128-017.md
**Requirements:** RES-VIS-030, RES-VIS-031, RES-VIS-032, RES-VIS-033, RES-VIS-034
**Decision:** ADR-000260
**Evidence:** VER-000113
**Test-Suites:** core, app
**Test-Run:** 20261130T014100-17703

## Scope

Prompt 28, Part VI, sections 6.3-6.7 (step 6 of 21): streamlines, pathlines and
streaklines - distinguished, with seed points, seed regions and grids, forward, backward
and bidirectional integration, adaptive step sizes, termination criteria and colouring by
magnitude or time of flight - animated flow (tracers moving along the flow) and line
integral convolution (static and animated). Vector glyphs are REQ-CHAT-20261128-014.

## Implementation

- `src/core/visualization/FlowLines`: `streamlines` (RK4 or Dormand-Prince 5(4) in arc
  length, the reason each line ends, the time of flight named), `seedGrid`, `seedRegion`,
  `pathlines` and `streaklines` (time series of a velocity only), `streamlineTracers` (a
  tracer population), `lineIntegralConvolution` (box or periodic Hann kernel, a texture of
  direction).
- `src/core/visualization/FieldSampling`: `sampleValidated` (the read of `sampleAt`
  without re-validating the dataset, for integrators that read it thousands of times).
- `src/render/FlowLineItems`: flow lines as line items of the line layer, coloured by speed
  or time of flight.

## Tests

- `tests/core/test_visualization_flow.cpp` (5): the streamlines of a rigid rotation are
  circles with their time of flight; a uniform field gives straight lines that stop at the
  boundary both ways; pathlines of a time-dependent flow against the closed form and apart
  from streaklines; tracers move by the time of flight; LIC is correlated along the field
  and not across it.
- `tests/app/test_flow_render.cpp` (1, the real OpenGL pipeline): a streamline of a rotation
  is drawn as its circle. `tests/app/VisualizationRenderFixture.h`: the shared offscreen
  render fixture of the visualization's GPU tests.

## Regression impact and documentation

- `FieldSampling`: `sampleAt` now validates and calls `sampleValidated`; its results are
  unchanged (the data model's tests run).
- Documentation: `docs/requirements/visualization.md` (RES-VIS-030..034), the ADR,
  `docs/visualization/TECHNIQUES.md`, `IMPLEMENTATION_STATUS.md`, `docs/README.md`,
  `DECISIONS.md`, the requirement and decision manifests.

## Traceability

REQ-CHAT-20261128-017 -> RES-VIS-030, RES-VIS-031, RES-VIS-032, RES-VIS-033, RES-VIS-034 -> WORK-000095 -> evidence (pending)

## Transitions

- 2026-11-29T23:34:10.552013+00:00 created in active by agent-dev-20261129101237-91b41e
- 2026-11-30T06:57:23.056003+00:00 active -> completed by agent-dev-20261129101237-91b41e
