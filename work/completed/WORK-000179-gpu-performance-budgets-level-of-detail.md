# WORK-000179: GPU performance: budgets, level of detail, decimation and rendering diagnostics

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-xvi-gpu-performance-and-r-req-chat-20261128-028.md
**Requirements:** RES-VIS-078, RES-VIS-079, RES-VIS-080
**Decision:** ADR-000271
**Evidence:** VER-000170
**Test-Suites:** core, app
**Test-Run:** 20261130T193258-250304 20261130T191450-68683

## Scope

Prompt 28, Part XVI (step 17 of 21): GPU acceleration of volumes, particles, glyphs,
streamlines, surfaces, isosurfaces, LIC, transparency and large fields; zero-copy access,
GPU-resident data, efficient buffers, caching and reuse, memory budgeting; level of detail
(particle sampling, glyph decimation, volume resolution, adaptive quality); diagnostics
(frame rate, GPU and CPU memory, rendering and data-preparation times, dataset dimensions,
active layers); graceful, stated fallback - after auditing the graphics stack.

## Implementation

- `src/core/visualization/Performance`: `Budget`, `decimate`, `volumeResolution`,
  `Quality` and `qualitySettings`, `FrameClock`, `LayerCost`, `FrameStats` with `toJson`
  and `summary`, `Capability` and `fallbackNotices`.
- `src/render/GpuDiagnostics`: `GpuTimer` (timestamp queries read a frame later),
  `queryGpuMemory` (NVX / ATI extensions), `processResidentBytes`, `gpuCapabilities`.
- `src/core/visualization/Glyphs`: `decimateGlyphs`; `ParticleEncoding`: the display limit
  through `decimate` (one wording); `src/render/VolumeLayer`: `setVoxelBudget` (a volume
  sampled every n-th voxel on all axes, said in its notes).
- `docs/visualization/PERFORMANCE.md`: the audit of the graphics stack, where the GPU does
  the work, budgets, diagnostics, fallbacks and the measurements of the test machine.

## Tests

- `tests/core/test_visualization_performance.cpp` (2): decimation keeps within the budget
  and says so (particles, glyphs, volumes on all axes); the frame clock, quality levels,
  fallbacks and the statistics' line and JSON.
- `tests/app/test_gpu_performance.cpp` (2, the real OpenGL pipeline): a million particles
  and 300 000 glyphs decimated to their budgets with the notices and drawn as one
  instanced draw each, CPU and GPU frame times measured and printed; the GPU time,
  memory and capabilities reported or said missing.

## Regression impact and documentation

- The particle view's display-limit note now has the budget's wording; glyph sets and
  volumes are unchanged unless a budget is set.
- Documentation: `docs/requirements/visualization.md` (RES-VIS-078..080), the ADR,
  `docs/visualization/PERFORMANCE.md`, `IMPLEMENTATION_STATUS.md`, `docs/README.md`,
  `DECISIONS.md`, the requirement and decision manifests.

## Traceability

REQ-CHAT-20261128-028 -> RES-VIS-078, RES-VIS-079, RES-VIS-080 -> WORK-000179 -> evidence (pending)

## Transitions

- 2026-12-01T00:32:49.700529+00:00 created in active by agent-dev-20261129101237-91b41e
- 2026-12-01T00:33:52.103751+00:00 active -> completed by agent-dev-20261129101237-91b41e
