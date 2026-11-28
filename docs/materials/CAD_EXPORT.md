# CAD Export

**Status:** current (REQ-CHAT-20261128-008, RES-FAM-026, ADR-000237).
Code: `src/core/geometry/StepWriter.{h,cpp}`, `MatterService::exportCad`; the
Matter panel's Export CAD button. Tests: `MatterVisualization.StepAndStlCarryClosedNamedSolids`,
`-TheServiceExportsTheStacksRegionsAsSolids`, `MatterPanelTest.TheStackExportsAsStepAndStlSolids`.

A stack exports as one closed solid per region, in metres, in the stack's own
frame (`MATTER_VISUALIZATION.md`).

| Format | What it contains |
|---|---|
| STEP (`.stp`) | ISO 10303-21, AP214 ("automotive design"). One product per region, named after it, with its material id in the description. Each is a `FACETED_BREP` whose faces are planar triangles: `FACE_SURFACE` on a `PLANE`, bounded by a `POLY_LOOP`, as the faceted B-rep shape representation requires. Lengths in metres (`SI_UNIT($,.METRE.)`), a distance accuracy of 1e-9 m. |
| STL (`.stl`) | ASCII, one `solid <region>` block per region. Many readers keep only the first block or merge them. |

## What survives

- **The regions as separate named solids.** Their common boundaries are the
  solids' own coincident surfaces.
- **The geometry:** the quadratic element faces, each as 8 triangles around
  its centre.

## What does not survive

Stated in the export's notes:
- materials and their properties (only the material id, as text);
- graded and tensor material fields;
- anisotropy and orientation;
- interfaces and their models;
- processes and functions;
- colours and an assembly structure;
- exact curvature, since curved layers are faceted.

## Checks

- **The writer refuses** a solid without triangles, with a degenerate
  triangle, or with an index out of range.
- **`isClosedSurface`:** every edge is used by exactly two triangles, once
  each way, by position. `enclosedVolume` gives the enclosed volume. Region
  solids of a flat stack enclose their layer volumes exactly.
- **The STEP test** checks that every entity referred to is defined, and
  counts the faces, planes, loops, shells and B-reps.
- **No independent check:** no STEP reader (FreeCAD, gmsh, pythonocc) is
  installed on the development machine, so no third-party reader has
  confirmed the files.
