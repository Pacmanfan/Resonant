# WORK-000084: Volumes with transfer functions, clipping and empty-space skipping in the existing volume layer

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-iv-volumetric-cloud-and-s-req-chat-20261128-015.md
**Requirements:** RES-VIS-022, RES-VIS-023, RES-VIS-024, RES-VIS-025
**Decision:** ADR-000256
**Evidence:** VER-000085
**Test-Suites:** core, app
**Test-Run:** 20261129T162959-2962539

## Scope

Prompt 28, Part IV (step 4 of 21): volume rendering of scalar fields with transfer
functions, density and opacity control, nonlinear transfer curves, colour mapping,
emission-absorption, clipping planes, region isolation, cropping and the volume
appearance presets (soft cloud, dense smoke, fine mist, luminous energy, transparent
density, high-contrast scientific, multilayer), with GPU ray marching, empty-space
skipping, adaptive sampling, level of detail and memory-efficient storage - extending
the Living Wave Engine's volume layer, not duplicating it.

## Implementation

- `src/core/visualization/TransferFunction`: the transfer function (scale, opacity curve
  with gamma, threshold, contrast, brightness, gradient response, extinction per metre),
  its 256-entry table, JSON, the seven presets on the data's own range,
  `sampleOpacity` (1 - exp(-k h)).
- `src/render/VolumeLayer` (extended): `setDataset` for data-model datasets (packed floats
  uploaded from the dataset's own memory, other types converted once and said), the
  transfer function in the ray marcher (opacity per metre of ray, emission, gradient
  response), clipping boxes and up to six planes on the volume and the slices, 8^3 brick
  ranges for empty-space skipping, steps from the resolution when not set, `gpuBytes`,
  `notes`; `displayTransfer` converts a transfer function. Without a transfer function
  the existing display is unchanged.

## Tests

- `tests/core/test_visualization_volume.cpp` (4): the opacity curve with threshold,
  contrast and gamma; opacity per metre (the transmission of a slab does not depend on
  the step); presets are appearances of the same data; JSON round trips and refusals.
- `tests/app/test_volume_render.cpp` (4, the real OpenGL pipeline): a uniform medium has
  the emission-absorption colour of its extinction per metre (and the dataset's memory is
  uploaded without a copy), clipping planes and boxes remove what they cut, empty-space
  skipping does not change the picture, and without a transfer function the existing
  display is unchanged.

## Regression impact and documentation

- `render::VolumeLayer` is the Living Wave Engine's: its existing display is unchanged
  without a transfer function (tested), and the engine's own tests run in the t2 tier.
- Documentation: `docs/requirements/visualization.md` (RES-VIS-022..025), the ADR,
  `docs/visualization/TECHNIQUES.md`, `IMPLEMENTATION_STATUS.md`, `docs/README.md`,
  `DECISIONS.md`, the requirement and decision manifests.

## Traceability

REQ-CHAT-20261128-015 -> RES-VIS-022, RES-VIS-023, RES-VIS-024, RES-VIS-025 -> WORK-000084 -> evidence (pending)

## Transitions

- 2026-11-29T19:53:47.688349+00:00 created in active by agent-dev-20261129101237-91b41e
- 2026-11-29T21:39:11.949251+00:00 active -> completed by agent-dev-20261129101237-91b41e
