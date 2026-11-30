# ADR-000261: Isosurfaces by marching tetrahedra on the data model, with cross-sections

**Status:** ACCEPTED
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261128-018 (Prompt 28, Part III, section 3.4)
**Requirements:** `docs/requirements/visualization.md` RES-VIS-035..037.

**Builds on:** ADR-000248, ADR-000253.

## Context

Part III.4 asks for single and multiple isosurfaces, transparency, colouring by another
quantity and cross-sections, without the surface ever showing something the data does not.

## Decision

1. **Marching tetrahedra** (Freudenthal split of each grid cell into six tetrahedra; no
   ambiguous cases, a watertight surface) on point data with linear interpolation; vertices
   are the exact linear crossings; normals are the data's gradient; masked cells are left out
   and counted; the area is reported.
2. **A surface is a geometry** (`surfaceGeometry`), so another quantity is read on it by the
   data model's sampling (`sampleOnSurface`), and colour maps draw it like any surface.
3. **Cross-sections** sample a volume on a plane grid by its interpolation; per-sample
   uncertainty is not carried onto the plane and that is said.
4. **Drawn by the mesh layer** (`render::isosurfaceItems`), opaque or translucent.

## Consequences

- Marching tetrahedra gives about twice the triangles of marching cubes.
- Cell data has no isosurface (cell-constant values have no crossing inside a cell).
