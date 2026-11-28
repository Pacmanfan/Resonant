# ADR-000237: Three-dimensional material visualization, CAD export and the Matter editor

**Status:** ACCEPTED
**Date:** 2026-11-28
**Request:** REQ-CHAT-20261128-008 (Prompt 27, Part VI)
**Requirements:** `docs/requirements/architected_matter.md` RES-FAM-025..027
**Builds on:**
- ADR-000232 (layered 3D solids) and ADR-000234 (tensor material fields);
- ADR-000236 (the 3D piezoelectric harvester);
- ADR-000216 (services behind every interface);
- the renderer's layers (scalar surfaces, meshes, lines).

## Context

Part VI asks for:
- **3D visualization** of regions, layer boundaries, interfaces, graded
  fields, directional properties, stress, strain, temperature, electric and
  magnetic fields and energy density, each layer with its own control, and
  colour scales with explicit units and ranges. Visual interpolation must not
  suggest a resolution the solver lacks.
- **CAD export**, STEP and STL first, keeping region boundaries where the
  format allows and stating what cannot survive.
- **A Matter editor** for regions, stacks, interfaces, graded fields,
  functions and processes, with traceable revisions and no silent change to
  a material record.

**What existed:**
- the viewport drew scene meshes, field planes, a per-vertex scalar surface
  (colour scale from 0) and lines;
- the Matter panel was read-only;
- STL and OBJ export of meshes, no STEP;
- no STEP reader is installed here to check files against (gmsh,
  FreeCAD and pythonocc are all absent).

## Decision

1. **The material view** (`coupling::buildMatterView`, `MatterService.GetMaterialView`)
   is built on the very body the layered-solid analyses solve, in the
   stack's own frame.
   - **Regions:** each region's boundary surface, closed and outward. It is
     triangulated from the quadratic element faces, so curved layers stay
     curved. Positions are identified within a tolerance, so faces across
     interface elements match.
   - **Overlays:** layer boundaries on the outer surface; each declared
     interface's perimeter with its mechanical and thermal model; the
     in-plane material axis of oriented layers and the principal axis of a
     tensor conductivity.
   - **One field on the surface:** density, Young's modulus (E_z = 1/S33 of a
     stiffness field) and conductivity (k_zz of a tensor); the static
     analysis's von Mises stress, equivalent strain, strain-energy density
     and displacement; the conduction temperature; the piezoelectric static
     electric field.
     - Each states its unit, range, solver and sampling: per element (one
       value at the centre, drawn flat on that element's faces) or per node
       (the solver's nodal values).
     - Nothing is smoothed beyond the solver; graded layers show their model
       sublayers, and a note says so.
     - The electric field lives only where the model solves a potential, the
       piezoelectric layers.
     - The magnetic field is listed and refused: no solver represents it for a
       stack.
   - **Display bodies:** a body built only for drawing notes an interface model
     the 3D solid does not represent (a cohesive zone) instead of refusing it.
     It uses `meshLayeredGeometry`, a geometry-only mesh that cannot be solved.
     Every solved field still uses the strict body.
2. **The renderer:**
   - the scalar surface gets a minimum, so its scale runs from the field's
     own range;
   - the mesh layer blends translucent items after the opaque ones, without
     depth writes, so translucent region surfaces show what lies inside;
   - the panel's colour bar uses the renderer's own palette.
3. **The GUI.** The Matter panel's 3D View tab has:
   - a field selector (the service's catalogue; unavailable fields disabled,
     with the reason);
   - independent switches for regions, layer boundaries, interfaces,
     directions and the field;
   - region opacity;
   - a legend stating label, unit, sampling, range and solver;
   - the view's notes.

   With a field shown, region surfaces draw only the boundaries between
   regions, so they never cover the field. The view is drawn beside the scene
   (shifted along x, the shift stated) and framed by the camera. The service's
   positions stay in the stack's frame. The window composes the view's
   meshes with the experiments' markers instead of replacing them.
4. **CAD export** (`geometry/StepWriter`, `MatterService.ExportArchitectureCad`):
   - **STEP:** ISO 10303-21, AP214, one product per region, named after it,
     with its material id in the description. Each product is a
     `FACETED_BREP` whose faces are `FACE_SURFACE`s on `PLANE`s bounded by
     `POLY_LOOP`s, as the faceted B-rep shape representation requires.
     Lengths are in metres.
   - **STL:** ASCII, one `solid <region>` block per region.
   - **Preserved:** region boundaries, as the solids' own surfaces.
   - **Lost, stated in the export's notes:** materials and properties,
     fields, anisotropy, interfaces and their models, processes, functions,
     colours, exact curvature (faceted).
   - **Validation:** the writer refuses degenerate triangles.
     `isClosedSurface` checks that every edge is used exactly twice in
     opposite directions. No external CAD reader was available to confirm
     the files.
5. **The Matter editor** (`MatterEditorDialog`, a `.ui` form), with tables for:
   - regions: name, role, the library material referenced, class, process;
   - layer stacks: add, remove, reorder, region, thickness, angle;
   - interface parameters: value and source;
   - material fields: analytic ones; sampled ones are kept as they are;
   - function assignments;
   - processes: kind and constraints as JSON.

   Apply makes all pending edits one revision through
   `MatterService.SetArchitecture`. The revision is undoable, in the audit
   trail, and described by its changes (old -> new; `description` is a new
   optional field of the request).
   - Only real changes count: unchanged cells keep their exact values, and
     both sides are compared normalized, so applying nothing changes nothing.
   - The editor never touches the material library.
   - A changed interface value needs a source.
   - What validation refuses (an invalid field, a dangling reference, JSON
     that does not parse) is shown, and nothing is applied.

## Consequences

- **Validation:**
  - **Region solids:** closed, enclosing each layer's volume exactly (1e-12).
  - **Graded layer:** the sublayer steps, with the note.
  - **A bar in uniform tension:** von Mises = F / A; the energy density gives
    E (nickel's); the equivalent strain lies between the nu = 0 and nu = 0.5
    bounds; displacement per node; a static field without a load refused.
  - **Conduction:** the temperature lies within its boundary values, per node.
  - **Electric field:** 10 V across 0.2 mm of PZT gives 5e4 V/m within 5 %.
  - **Refusals:** the magnetic field, and an unknown field.
  - **STEP structure:** every reference defined; 12 planar faces of one
    closed shell for a cube; units; product names.
  - **Display:** the energy converter's cohesive zones are drawn and noted,
    while a solve of the same body is refused.
  - **Service:** the export and the view.
  - **GUI:** the view's legend, scale range and layer switches; STEP and STL
    files written; the editor's revisions (one per Apply, described,
    undoable, the library unchanged), source-less values refused, an invalid
    field refused.
  - **Python:** the API's view and export.
- **Limits:**
  - no volume rendering or isosurfaces of 3D fields (surfaces only);
  - no STEP import;
  - no assemblies or colours in STEP;
  - the editor does not add regions, interfaces or interface models, only
    edits them; add those through the service or the project file.
