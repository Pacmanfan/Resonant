# ADR-000260: Flow lines integrated through the data model's sampling, kept apart by kind

**Status:** ACCEPTED
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261128-017 (Prompt 28, Part VI, sections 6.3-6.7)
**Requirements:** `docs/requirements/visualization.md` RES-VIS-030..034.

**Builds on:** ADR-000248 (sampling by the stated interpolation), ADR-000253 (colour scales),
the particle layer (tracers).

## Context

Part VI asks for streamlines, pathlines, streaklines, animated tracers and line integral
convolution. They are easy to confuse: a streamline of one instant is not a particle path,
and a time of flight along a streamline is a time only for a steady velocity field.

## Decision

1. **Every integrator reads the field through the data model's sampling**
   (`visualization::sampleValidated`, the validated form of `sampleAt` for repeated reads), so
   the dataset's interpolation and mask are honoured and a line ends where the data has no
   value, with its reason.
2. **Streamlines** are integrated in arc length (RK4 fixed step or Dormand-Prince 5(4) with a
   position tolerance); the time of flight is recorded and named for what it is.
3. **Pathlines and streaklines** need a time series of a velocity (unit m/s), read linearly
   in time between frames; a single frame is refused.
4. **Animated tracers** are a tracer population (`simulated = false`) moved by the time of
   flight, drawn by the particle layer.
5. **LIC** is a derived, dimensionless dataset that says it is a texture of direction; it is
   drawn like any scalar.
6. **Flow lines are drawn as line items** of the existing line layer (`render::flowLineItems`).

## Consequences

- Point location on meshes is brute force (fine for probes and moderate meshes).
- LIC of volumes is done on slices; there is no 3D LIC.
