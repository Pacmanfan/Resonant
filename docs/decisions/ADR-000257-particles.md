# ADR-000257: Particles as views of recorded frames, drawn by one instanced impostor layer

**Status:** ACCEPTED
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261128-016 (Prompt 28, Part V)
**Requirements:** `docs/requirements/visualization.md` RES-VIS-026..029.

**Builds on:** ADR-000248 (particle datasets: simulated or tracers), ADR-000253 (colour scales),
the vector glyph layer (directional glyphs).

## Context

Atoms of the molecular-dynamics runs, the crystal structures and visualization tracers are
particle datasets of the data model. Part V asks for particles drawn by position, velocity,
species and other attributes, with trails, density-dependent opacity, millions of particles,
time playback, interpolation between frames and inspection.

## Decision

1. **A particle view is an instant of the data** (`visualization::particleView`): a recorded
   frame, the one at or before the time asked; between frames only when the dataset says its
   positions may be interpolated (linear, particles keeping their identity).
2. **Encodings by attribute**, each with its unit: colour (scalar, magnitude, species), size,
   opacity by local density (rule stated), direction, trails from recorded positions; a display
   limit keeps every n-th particle and says so.
3. **One instanced draw, no object per particle** (`render::ParticleLayer`): camera-facing
   quads turned into sphere impostors with their true depth, discs, points or streaks; colours
   through the scale's table; trails as fading lines; GPU time from timer queries read a frame
   later. Directional and custom shapes go through the glyph layer.
4. **Inspection and picking** read the dataset, not the picture.

## Consequences

- Sphere impostors are exact spheres at any distance and cost two triangles each.
- Interpolation between frames is refused for populations that change identity.
