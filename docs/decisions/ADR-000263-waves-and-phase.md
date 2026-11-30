# ADR-000263: Waves from their phasors: phase and magnitude drawn together, fronts and speeds from the data

**Status:** ACCEPTED
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261128-020 (Prompt 28, Part VIII)
**Requirements:** `docs/requirements/visualization.md` RES-VIS-042..046.

**Builds on:** ADR-000248 (harmonic datasets with their convention and amplitude), ADR-000253
(cyclic maps, the scalar-field layer).

## Context

Resonant's acoustic, full-wave and electromagnetic results are phasors under e^{+j omega t}.
Part VIII asks for phase and magnitude together, wavefronts, interference, standing waves,
phase and group velocity and propagation animation - all of which are easy to fake by
animating a colour, and wrong if the phase is interpolated through its wrap or a group
velocity is read off one frequency.

## Decision

1. **Phase and magnitude together in the scalar-field layer:** a complex scalar is drawn with
   the real and imaginary parts interpolated (the phasor, never its wrapped phase), hue the
   phase (with a stated offset) through a cyclic map, brightness the magnitude over its scale,
   optionally opacity too; the legend (`phaseMagnitudeLegend`) states all three.
2. **Wavefronts are zero crossings** of the instantaneous field Re{P e^{j phi}} - contours on a
   plane, isosurfaces in a volume - so every front is where the solver's phasors put it.
3. **Speeds from the data:** the local wave vector -Im(grad P / P) (no unwrapping) and the phase
   speed omega / |k|; a group speed only from two frequencies, refused from one.
4. **Interference and standing waves** from the phasors (the interference factor, nodes,
   antinodes, the standing-wave ratio), refused across frequencies.
5. **Animation is a time series computed from the phasors** (one period, or several
   components each at its own frequency); a time-domain record plays as recorded.

## Consequences

- The phase-and-magnitude view of a vector field needs a component (or a polarization)
  chosen first.
