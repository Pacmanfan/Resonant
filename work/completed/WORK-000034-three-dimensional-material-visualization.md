# WORK-000034: Three-dimensional material visualization, CAD export (STEP faceted and STL) and the Matter editor

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-vi-geometry-and-visualiza-req-chat-20261128-008.md
**Requirements:** RES-FAM-025, RES-FAM-026, RES-FAM-027
**Decision:** ADR-000237
**Evidence:** VER-000036
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261128T170440-4152417 20261128T171631-50605 20261128T172340-104799

## Scope

Three-dimensional material visualization, CAD export (STEP faceted and STL) and the Matter editor

## Implementation

**Audit first.** Before this request:
- the viewport drew scene meshes, field planes, a scalar surface (with a colour scale from 0) and lines;
- the Matter panel was read-only;
- there was STL / OBJ export of meshes, but no STEP;
- no STEP reader is installed here (FreeCAD, gmsh and pythonocc are absent).

**6.1, 3D visualization (RES-FAM-025):**
- `src/core/coupling/MatterVisualization.{h,cpp}` (new): the material view on the stack's solved body.
  - Region solids are closed and outward, triangulated from the quadratic faces, with positions identified within a tolerance across interface elements, and an outer flag per triangle.
  - Overlays: layer boundaries; interface perimeters with their models; directions (oriented layers, tensor conductivity).
  - Fields with unit, range, solver and sampling (per element, flat; per node): density, E_z, k_zz, von Mises, equivalent strain, energy density, displacement, temperature, electric field. The magnetic field is refused, and a graded layer's sublayers are noted.
- `src/core/coupling/MatterAnalyses.{h,cpp}`:
  - `layeredBodyOfStack` and `piezoelectricBodyOfStack` (from `piezoBodyOf`, out of the 3D harvester);
  - `layeredSupportsOf` and `layeredLoadsOf` (a shared `loadsOf`);
  - a display mode in `bodyOf`, which notes an unrepresented interface model instead of refusing it.
- `src/core/mechanics/LayeredSolid.{h,cpp}`: `meshLayeredGeometry` (geometry only, not a model to solve); the conduction result carries its elements and their layers.
- `src/render/ScalarMeshLayer.{h,cpp}`: a minimum for the colour scale, and `sequentialPalette()`.
- `src/render/Layers.cpp`: translucent items drawn after the opaque ones, blended, without depth writes.
- `src/app/MatterController.{h,cpp}`: `showView` / `clearView` turn the view into the viewport's items, lines and scalar surface, each layer switched on its own; `exportCad`; `setArchitecture` with a description; `materialIds`; `viewFields`.
- `src/app/MainWindow.{h,cpp}`: the view connected to the viewport, its items composed with the experiments' markers.
- `src/app/ViewportWidget.{h,cpp}`: `sceneBounds()` and `frameBox()`. The view is placed beside the scene and framed: a screenshot taken during the first run showed it overlapping the example's own plate.
- `src/app/MatterPanel.{h,cpp}` and `forms/MatterPanel.ui`:
  - the 3D View tab: field selector (unavailable fields disabled with the reason), switches, opacity, options, a legend with a colour bar, notes;
  - Export CAD...;
  - Edit....

**6.2, CAD export (RES-FAM-026):**
- `src/core/geometry/StepWriter.{h,cpp}` (new):
  - STEP AP214 faceted B-reps (FACE_SURFACE / PLANE / POLY_LOOP), one product per solid, in metres;
  - ASCII multi-solid STL;
  - `isClosedSurface` and `enclosedVolume`.
- `MeshChecks.h`'s comment now points to it.
- `MatterService::exportCad` and `materialView`, also listed in the capabilities as `viewFields` and `cadFormats`.
- The contract:
  - `matter_service.proto`: `GetMaterialView`, `ExportArchitectureCad`, and the optional `description` of `SetArchitectureRequest`;
  - the handlers in `Handlers.cpp`;
  - `PROTOBUF_API.md` regenerated.

**6.3, the Matter editor (RES-FAM-027):**
- `src/app/MatterEditorDialog.{h,cpp}` and `forms/MatterEditorDialog.ui` (new), with tabs for regions (library material reference, class, process, name, role), layer stacks (add / remove / reorder, region, thickness, angle), interface parameters (value and source), material fields (analytic; sampled ones kept), function assignments and processes.
- Each Apply is one revision via `SetArchitecture`, described by its changes, and applying nothing changes nothing.
- A changed interface value without a source is refused, and so are invalid fields and constraints that are not JSON.
- `MatterService::setArchitecture` gains an optional description.

**Hygiene:** compiler warnings in two tests of earlier requests (`test_engine_adapters.cpp`, `test_piezoelectric_solid.cpp`) are fixed.

## Tests

- `tests/core/test_matter_visualization.cpp` (8):
  - region solids are closed and enclose the layer volumes exactly;
  - graded sublayers are shown and noted;
  - a bar in uniform tension: von Mises = F/A, the energy density gives E, the equivalent strain lies within the Poisson bounds, displacement is per node, and no load is refused;
  - the temperature lies within its boundaries, per node;
  - the electric field is 5e4 V/m within 5 %;
  - the magnetic field and an unknown field are refused;
  - STEP structure (references, faces, shell, units, names) and STL;
  - the service's export and view;
  - cohesive zones are drawn and noted, while the solve is refused.
- `tests/app/test_matter_panel.cpp` (+2): the rendered frame changes and shows the field palette's colours (saved with `RESONANT_TEST_SCREENSHOTS`); the view's legend (unit, sampling, range), the scale's range and the layer switches; the magnetic field refused; STEP and STL files.
- `tests/app/test_matter_editor.cpp` (new, 5): a described, undoable revision with nothing applied for no change; a region's material reference changed while the library is unchanged (checked after every test); an interface value without a source refused; an invalid field refused with nothing applied; layers, processes and functions.
- `python/tests/test_matter_api.py` (+1): `GetMaterialView`, `ExportArchitectureCad`, the capabilities' view fields and CAD formats. Its host now starts with `--no-discovery`.
- By hand: MatterVisualization (8), Matter* / Layered* / Piezo* (112), MatterPanelTest and MatterEditorTest (12), and test_matter_api (3) pass. t2 is linked below as **Test-Run:**.

## Regression impact and documentation

- **Callers:**
  - the layered-solid analysis now reads its loads and supports through the shared parsers (the same behaviour);
  - the 3D harvester builds its body through `piezoBodyOf` (the same behaviour);
  - the experiments' viewport markers are composed with the matter view rather than replaced;
  - the scalar surface's minimum defaults to 0, as before.
- **Documentation:**
  - ADR-000237;
  - RES-FAM-025..027;
  - `docs/materials/MATTER_VISUALIZATION.md`, `CAD_EXPORT.md` and `MATTER_EDITOR.md` (new);
  - `ARCHITECTED_MATTER.md`, the help page `core-concepts/architected-matter.md`, `IMPLEMENTATION_STATUS.md`, the gap analysis and the indexes.
- **Limits:**
  - surfaces only: no volume rendering or isosurfaces;
  - no STEP import, and no third-party confirmation of the STEP files;
  - the editor does not add regions, interfaces or interface models.

## Traceability

REQ-CHAT-20261128-008 -> RES-FAM-025, RES-FAM-026, RES-FAM-027 -> WORK-000034 -> evidence (pending)

## Transitions

- 2026-11-28T22:00:00.041678+00:00 created in active by agent-dev-20261126151713-76f632
- 2026-11-28T22:29:11.046339+00:00 active -> completed by agent-dev-20261126151713-76f632
