# WORK-000081: Vector glyphs: arrows, cones, lines, ribbons and axes with a stated scale, one instanced layer per field

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-vi-vector-field-visualiza-req-chat-20261128-014.md
**Requirements:** RES-VIS-019, RES-VIS-020, RES-VIS-021
**Decision:** ADR-000254
**Evidence:** VER-000079
**Test-Suites:** core, app
**Test-Run:** 20261129T143958-1995303

## Scope

Prompt 28, Part VI, sections 6.1 and 6.2 (step 3 of 21): vector fields as arrows,
cones, lines (hedgehog), ribbons and oriented (direction-only) glyphs with density,
scale, size, colour, opacity, sampling and normalization controlled apart, and several
vector fields shown together (electric and magnetic fields, velocity and acceleration,
principal directions and displacement). Streamlines, pathlines, streaklines and LIC are
REQ-CHAT-20261128-017.

## Implementation

- `src/core/visualization/Glyphs`: `vectorGlyphs` - a glyph per sampled point (a stride
  or a resampling grid read by the data's own interpolation), direction, length with a
  stated scale (automatic: the largest as long as the spacing) or fixed, normalization,
  colour by magnitude, by another real scalar or one colour, opacity; masked, empty,
  zero and below-minimum vectors left out and counted; phasors refused until an instant
  is chosen, principal directions only as axes.
- `src/render/GlyphLayer`: one mesh per shape (arrow, cone, line, ribbon, axis), one
  instanced draw for all glyphs, colour through the scale's 256-entry table or one
  colour, opaque or blended; a scale change uploads only the table.

## Tests

- `tests/core/test_visualization_vectors.cpp` (5): glyphs along a rotation and a uniform
  field with the stated length scale, stride and resampling against the data's
  interpolation, masked / normalized / direction-only glyphs and their notes, principal
  directions as axes and phasors refused, colour by another quantity.
- `tests/app/test_glyph_render.cpp` (3, the real OpenGL pipeline): an arrow covers its
  length along its direction in the scale's colour, two fields drawn together each in its
  own style, 400 ribbons as one instanced draw and a scale change uploading only the
  table.

## Regression impact and documentation

- New files only (core, render, tests); nothing existing changes.
- Documentation: `docs/requirements/visualization.md` (RES-VIS-019..021), ADR-000254,
  `docs/visualization/TECHNIQUES.md`, `IMPLEMENTATION_STATUS.md`, `docs/README.md`,
  `DECISIONS.md`, the requirement and decision manifests.

## Traceability

REQ-CHAT-20261128-014 -> RES-VIS-019, RES-VIS-020, RES-VIS-021 -> WORK-000081 -> evidence (pending)

## Transitions

- 2026-11-29T19:18:05.649747+00:00 created in active by agent-dev-20261129101237-91b41e
- 2026-11-29T19:52:50.243089+00:00 active -> completed by agent-dev-20261129101237-91b41e
