# ADR-000254: Vector glyphs: glyph sets computed on the data model with a stated length scale, drawn by one instanced layer per field

**Status:** ACCEPTED
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261128-014 (Prompt 28, Part VI, sections 6.1 and 6.2)
**Requirements:** `docs/requirements/visualization.md` RES-VIS-019..021.

**Builds on:** ADR-000248 (the data model), ADR-000253 (colour maps and scales).

## Context

The renderer has no vector display: directions are drawn as marker lines by
the panels that need them (material axes in the matter view). Part VI asks for
arrows, cones, lines, ribbons, oriented and direction-only glyphs with their
density, scale, size, colour, opacity, sampling and normalization controlled
independently, and for several vector fields shown together.

## Decision

1. **Glyph sets are computed in the core** (`visualization/Glyphs`): where the
   glyphs are (a stride over the samples, or a resampling grid read by the
   data's own interpolation), their direction and length, the length scale as
   a number and a sentence, normalization, colour values and what was left out.
   Rendering only draws a glyph set.
2. **Glyphs never claim what the data lacks:** phasors are refused until an
   instant is chosen; principal directions (sign arbitrary) are drawn only as
   axes.
3. **One instanced render layer per field** (`render::GlyphLayer`): one mesh per
   shape, one draw for all glyphs, per-glyph base, direction, length and colour
   value; colour through the same table as the scalar-field layer. Several
   fields are several layers, each with its own style.

## Consequences

- Hundreds of thousands of glyphs cost one buffer upload and one draw.
- Point location for resampling on meshes is brute force (fine for glyph grids,
  slow for very large meshes).
- Ribbons face the camera; they are not stream ribbons (those follow the flow,
  Part VI.6).
