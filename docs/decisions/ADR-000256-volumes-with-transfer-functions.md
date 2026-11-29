# ADR-000256: Volumes through transfer functions, in the existing volume layer

**Status:** ACCEPTED
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261128-015 (Prompt 28, Part IV)
**Requirements:** `docs/requirements/visualization.md` RES-VIS-022..025.

**Builds on:** ADR-000248 (the data model), ADR-000253 (colour scales), the Living Wave
Engine's volume layer (`render::VolumeLayer`).

## Context

The Living Wave Engine already ray-marches a real scalar in a box (`render::VolumeLayer`),
with a signed or magnitude colour scale, slices, a cut-away and the material it travels
through. Part IV asks for volumes through transfer functions with appearances (cloud, smoke,
mist, luminous energy, transparent density, high contrast, multilayer), clipping and isolation,
and the performance of large volumes, without the appearance ever changing what the data says.

## Decision

1. **Extend, not duplicate:** the transfer function, clipping, dataset input, empty-space
   skipping and GPU accounting are additions to `render::VolumeLayer`; without a transfer
   function the layer draws exactly as before.
2. **The transfer function is data** (`visualization/TransferFunction`, Qt-free): a colour
   scale (range and map), a piecewise-linear opacity curve with gamma, threshold and contrast, a
   brightness and a gradient response, and an **extinction per metre**: a sample of length h
   has opacity 1 - exp(-k h), so the picture does not depend on the number of steps.
3. **Presets are appearances of the same data:** each is a transfer function on the data's own
   resolved range; none rescales, moves or invents density.
4. **No copy of the volume:** a dataset that stores packed single-precision values is uploaded
   from its own memory; other types and masked data are converted once and say so.
5. **Empty-space skipping by bricks:** the range of every 8^3 brick is uploaded; a brick the
   transfer function makes fully transparent is stepped over. The image is unchanged.

## Consequences

- One scalar per volume; emission-absorption only (no scattering, no shadows).
- Progressive refinement is not implemented; very large grids are shown at a stated level of
  detail (every n-th sample).
