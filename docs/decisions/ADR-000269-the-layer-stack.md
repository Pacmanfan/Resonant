# ADR-000269: The layer stack: what a viewport shows, as data over one dataset registry

**Status:** ACCEPTED
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261128-026 (Prompt 28, Part XIII)
**Requirements:** `docs/requirements/visualization.md` RES-VIS-071..073.

**Builds on:** ADR-000248 and the technique decisions of Parts III-XI.

## Context

Part XIII asks for any number of layers - geometry, contours, volumes, glyphs, streamlines,
particles, isosurfaces, labels, probes - each with its own visibility, opacity, colour scale,
quantity, time source and quality, layered without corrupting depth, and several layers over
the same simulation state.

## Decision

1. **The stack is data** (`visualization/VisualizationScene`, Qt- and OpenGL-free): an ordered
   list of layers, each one technique on one dataset of a shared registry, with its quantity as
   a named derivation (never an implicit one), scale, opacity, glyph scale, stride, levels, time
   source and quality; it saves and restores as `resonant.vis-layers` version 1.
2. **The registry holds shared pointers:** several layers read one dataset, never a copy.
3. **A layer is checked against its data** (a colour map needs a real scalar on a plane or a
   surface, a volume a three-dimensional grid, glyphs a real vector, tensor glyphs a real
   symmetric tensor; phasors need a quantity chosen).
4. **One render layer draws the stack** (`render::LayerStackRenderer`): it builds each
   technique's layer, rebuilds only what changed (description, dataset, frame), keeps why a
   layer is not drawn, and draws the visible ones in the stack's order with depth testing.

## Consequences

- Translucent layers blend in stack order, not sorted per fragment.
- Labels and probe markers are drawn by the application over the viewport (Part XIX).
