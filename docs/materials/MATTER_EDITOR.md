# Matter Editor

**Status:** current (REQ-CHAT-20261128-008, RES-FAM-027, ADR-000237).
Code: `src/app/MatterEditorDialog.{h,cpp}`, `src/app/forms/MatterEditorDialog.ui`;
`MatterService::setArchitecture(context, architecture, description)`. Tests:
`tests/app/test_matter_editor.cpp`.

Open it with **Edit...** in the Matter panel. It edits the selected
architecture in tables:

| Tab | What can be changed |
|---|---|
| Regions | name, role, the library material the region refers to, material class, process |
| Layer Stacks | per stack: add, remove and reorder layers; each layer's region, thickness (um) and angle (degrees). Patterns and tolerances are kept. |
| Interfaces | each interface model's parameter values, with their source |
| Material Fields | analytic fields: region, property, rank, profile, the values at q0 and q1, the coordinate, q0, q1, exponent, source and provenance. Fields can be added and removed; sampled fields are shown and kept as they are. |
| Functions | the regions each function is assigned to |
| Processes | processes with their kind and constraints (JSON); added and removed |

## Revisions

- **Apply** makes every pending edit one revision through
  `MatterService.SetArchitecture`. It is in the undo history and the audit
  trail, and its description lists the changes (path: old -> new; the first
  three, then a count). **Edit > Undo** reverts it.
- **Applying nothing changes nothing.** Unchanged cells keep their exact
  values, and both versions are compared after normalizing them.
- **Reset** returns the tables to the architecture as it is.

## What is refused

Shown in the dialog; nothing is applied:
- a changed interface value without its source;
- a material field that is invalid (for example a negative density, or a
  stiffness that is not positive definite) or that names an unknown region;
- process constraints that are not JSON;
- anything else the architecture's validation refuses.

## Library materials

The editor never changes a library material. A region refers to a material of
the library: choosing another changes the reference, not the material. To
change a material, edit the library (Materials).

## Not in the editor

Adding regions, interfaces or interface models, and stacks themselves. Use
the service (`SetArchitecture`) or the project file for those.
