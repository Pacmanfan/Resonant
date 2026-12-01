# ADR-000271: GPU performance on the existing OpenGL 4.5 stack: budgets that say what they leave out, diagnostics that say what they cannot measure

**Status:** ACCEPTED
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261128-028 (Prompt 28, Part XVI)
**Requirements:** `docs/requirements/visualization.md` RES-VIS-078..080.

**Builds on:** the render layers of Parts III-XIII, the viewport's frame timing.

## Context

Part XVI asks for GPU acceleration of volumes, particles, glyphs, streamlines, surfaces,
isosurfaces, LIC, transparency and large fields; zero-copy and GPU-resident data;
level of detail; diagnostics (frame rate, GPU and CPU memory, rendering and preparation
times, dataset dimensions, layer count); and graceful fallback that never substitutes a
lower-quality picture silently. The graphics stack had to be audited before choosing
anything new.

## Decision

1. **No new graphics dependency.** OpenGL 4.5 Core through Qt has everything the techniques
   need (instancing, 3D textures, timer queries, direct state access); every technique is a
   render layer; extraction (isosurfaces, contours, flow lines, LIC) stays in the tested core.
2. **Budgets and level of detail are data** (`visualization/Performance`): particles, glyphs,
   voxels, triangles and GPU bytes; above a budget, every n-th particle or glyph, or a volume
   sampled every n-th voxel on all axes - always with a notice in the legend and the
   diagnostics. Draft, normal and high quality state what they change.
3. **Diagnostics measure, and say what they cannot:** GPU time from timestamp queries read a
   frame later (never stalling), GPU memory from the NVX or ATI extensions where present,
   the process's resident memory, each layer's dimensions, items, GPU bytes and preparation
   time, gathered in `FrameStats`; a missing report is said, never shown as zero.
4. **Capabilities with their fallbacks** (`render::gpuCapabilities`): what the visualization
   relies on and what is done without it, stated.

## Consequences

- Measured numbers are the test machine's and are documented with it
  (`docs/visualization/PERFORMANCE.md`); nothing is claimed beyond them.
- CPU extraction of very large volumes is the bottleneck, not drawing.
