# WORK-000089: Particles: views of recorded frames, encodings by attribute and one instanced impostor layer

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-v-particle-visualization--req-chat-20261128-016.md
**Requirements:** RES-VIS-026, RES-VIS-027, RES-VIS-028, RES-VIS-029
**Decision:** ADR-000257
**Evidence:** VER-000090
**Test-Suites:** core, app
**Test-Run:** 20261129T182302-3980136

## Scope

Prompt 28, Part V (step 5 of 21): particles by position, velocity, species,
charge, mass, temperature, energy or another attribute; trajectories, trails, velocity
vectors, density-dependent opacity, size and colour by attribute, millions of particles,
time playback, scrubbing, reverse playback, interpolation between frames, selection and
inspection; spheres, discs, points, streaks, directional glyphs and custom shapes,
GPU-instanced, without an object per particle.

## Implementation

- `src/core/visualization/ParticleEncoding`: `particleView` (the recorded frame at or
  before a time, interpolated only where the dataset allows it), colour, size, opacity by
  density, direction, trails, the display limit; `inspectParticle`, `pickParticle`.
- `src/render/ParticleLayer`: camera-facing quads as sphere impostors with true depth,
  discs, points or streaks, one instanced draw, colours through the scale's table or the
  categories' colours, fading trails, GPU-timed draws; `particleGlyphs` for directional
  and custom shapes through the glyph layer.

## Tests

- `tests/core/test_visualization_particles.cpp` (4): the instant shown is a recorded frame
  unless interpolation is allowed; encodings with their units; density opacity, trails and
  the display limit; inspection and ray picking.
- `tests/app/test_particle_render.cpp` (3, the real OpenGL pipeline): spheres where the
  particles are in their colours, a nearer sphere hides a farther one and streaks need
  directions, trails are drawn and a large population is one measured draw.

## Regression impact and documentation

- New files only (core, render, tests).
- Documentation: `docs/requirements/visualization.md` (RES-VIS-026..029), the ADR,
  `docs/visualization/TECHNIQUES.md`, `IMPLEMENTATION_STATUS.md`, `docs/README.md`,
  `DECISIONS.md`, the requirement and decision manifests.

## Traceability

REQ-CHAT-20261128-016 -> RES-VIS-026, RES-VIS-027, RES-VIS-028, RES-VIS-029 -> WORK-000089 -> evidence (pending)

## Transitions

- 2026-11-29T21:39:55.847126+00:00 created in active by agent-dev-20261129101237-91b41e
- 2026-11-29T23:33:38.971034+00:00 active -> completed by agent-dev-20261129101237-91b41e
