# WORK-000120: Isosurfaces by marching tetrahedra, cross-sections and values on surfaces

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-3-4-isosurfaces-implement-thre-req-chat-20261128-018.md
**Requirements:** RES-VIS-035, RES-VIS-036, RES-VIS-037
**Decision:** ADR-000261
**Evidence:** VER-000114
**Test-Suites:** core, app
**Test-Run:** 20261130T015839-165987 20261130T014100-17703

## Scope

Prompt 28, Part III, section 3.4 (step 7 of 21): single and multiple isosurfaces,
transparent isosurfaces, isosurfaces coloured by another quantity, smooth normals,
cross-sections, independent thresholds and animated isosurfaces (one per frame), never
misrepresenting the data with smoothing.

## Implementation

- `src/core/visualization/Isosurfaces`: `isosurfaces` (marching tetrahedra on six
  tetrahedra per cell, shared vertices at exact linear crossings, oriented triangles,
  gradient normals, masked cells counted, areas), `surfaceGeometry`, `sampleOnSurface`,
  `crossSection`.
- `src/render/IsosurfaceMesh`: isosurfaces as meshes and draw items of the mesh layer,
  coloured by their level, opaque or translucent.

## Tests

- `tests/core/test_visualization_isosurfaces.cpp` (4): the level set of a linear field is
  its exact plane; a sphere is closed, oriented and found to second order; masked cells are
  left out and what has no level set is refused; cross-sections and values on a surface
  read the data by its interpolation.
- `tests/app/test_isosurface_render.cpp` (1, the real OpenGL pipeline): nested spheres are
  seen through each other.

## Regression impact and documentation

- New files only (core, render, tests).
- Documentation: `docs/requirements/visualization.md` (RES-VIS-035..037), the ADR,
  `docs/visualization/TECHNIQUES.md`, `IMPLEMENTATION_STATUS.md`, `docs/README.md`,
  `DECISIONS.md`, the requirement and decision manifests.

## Traceability

REQ-CHAT-20261128-018 -> RES-VIS-035, RES-VIS-036, RES-VIS-037 -> WORK-000120 -> evidence (pending)

## Transitions

- 2026-11-30T06:58:20.083888+00:00 created in active by agent-dev-20261129101237-91b41e
- 2026-11-30T06:58:52.299028+00:00 active -> completed by agent-dev-20261129101237-91b41e
