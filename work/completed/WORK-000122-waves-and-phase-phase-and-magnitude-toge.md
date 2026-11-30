# WORK-000122: Waves and phase: phase and magnitude together, wavefronts, wave vectors, interference and animation

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-viii-wave-and-phase-visua-req-chat-20261128-020.md
**Requirements:** RES-VIS-042, RES-VIS-043, RES-VIS-044, RES-VIS-045, RES-VIS-046
**Decision:** ADR-000263
**Evidence:** VER-000127
**Test-Suites:** core, app
**Test-Run:** 20261130T024514-641544

## Scope

Prompt 28, Part VIII (step 9 of 21): phase by hue, magnitude by brightness, amplitude
by opacity, wavefronts, phase fronts, interference, standing waves, nodes and antinodes,
phase and group velocity (never one inferred from the other), amplitude envelopes and
propagation animation from frequency- and time-domain data, with the phase convention
and wrapping explicit.

## Implementation

- `src/render/ScalarFieldLayer` (extended): complex scalars drawn as phase and magnitude
  - the real and imaginary parts interpolated per fragment (the phasor, never its wrapped
  phase), hue the phase plus a stated offset through a cyclic map, brightness the
  magnitude over its scale, optionally opacity; `PhaseView`, `setPhaseView`.
- `src/core/visualization/WaveAnalysis`: `localWavenumber` (-Im(grad P / P) under
  e^{+j omega t}), `localPhaseSpeed`, `groupSpeedBetween` (two frequencies only),
  `interferenceFactor`, `superpose`, `standingWave` (nodes, antinodes, ratio),
  `harmonicAnimation`, `superposeInTime`, `phaseMagnitudeLegend`.

## Tests

- `tests/core/test_visualization_waves.cpp` (5): a plane wave's local wave vector and
  phase speed (the discrete wavenumber of central differences), group speed only from two
  frequencies; counter-propagating waves interfere with nodes where the closed form says;
  animation and superposition in time from each component's own phasors; the phase
  legend's hue, brightness and reference; wavefronts are the zero crossings of the
  instantaneous field and move with the phase.
- `tests/app/test_wave_render.cpp` (1, the real OpenGL pipeline): the hue is the cyclic
  map's colour of the phasor's phase (also across the wrap, where interpolating the phase
  would be wrong), the brightness its magnitude, the offset turns the hues and the opacity
  follows the magnitude.

## Regression impact and documentation

- `ScalarFieldLayer`: real datasets are drawn as before (its tests run); complex ones were
  refused before and are now drawn.
- Documentation: `docs/requirements/visualization.md` (RES-VIS-042..046), the ADR,
  `docs/visualization/TECHNIQUES.md`, `IMPLEMENTATION_STATUS.md`, `docs/README.md`,
  `DECISIONS.md`, the requirement and decision manifests.

## Traceability

REQ-CHAT-20261128-020 -> RES-VIS-042, RES-VIS-043, RES-VIS-044, RES-VIS-045, RES-VIS-046 -> WORK-000122 -> evidence (pending)

## Transitions

- 2026-11-30T06:59:54.580950+00:00 created in active by agent-dev-20261129101237-91b41e
- 2026-11-30T07:57:09.953133+00:00 active -> completed by agent-dev-20261129101237-91b41e
