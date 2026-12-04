# Matter Visualization

**Status:** current (REQ-CHAT-20261128-008, RES-FAM-025, ADR-000237).
Code: `src/core/coupling/MatterVisualization.{h,cpp}`; the Matter panel's 3D View
tab (`src/app/MatterPanel`, `MatterController`). Tests:
`tests/core/test_matter_visualization.cpp`, `tests/app/test_matter_panel.cpp`.

The view of a stack is drawn on the body the three-dimensional analyses solve
(`LAYERED_SOLIDS.md`), in the stack's own frame: x along its length, y across
it, z its normal from the base, in metres.

In the viewport, the view is drawn beside the scene, shifted along x past the
scene's bounds and resting on its floor, and the camera frames it. The view
then neither hides the scene's objects nor overlaps them. The legend states
the shift; the positions given through the API stay in the stack's frame.

## Layers of the view

Each layer is switched on its own:

| Layer | What it shows |
|---|---|
| Regions | each region's closed boundary surface, from the quadratic element faces (curved layers stay curved); translucent with the opacity slider; with a field shown, only the boundaries between regions |
| Layer boundaries | lines on the outer surface where two layers meet |
| Interfaces | each declared interface's perimeter, coloured by its mechanical model (bonded green, finite stiffness orange, sliding blue, frictional contact red, others grey) |
| Directions | the in-plane material axis 1 of oriented layers (anisotropic regions, at their angle); the principal axis of a tensor conductivity |
| Field | one field on the surface (below) |

## Fields

| Field | Unit | Sampling | Computed by |
|---|---|---|---|
| density | kg/m^3 | per element | the layers' materials and density fields, at each element's centre |
| Young's modulus | Pa | per element | the layers' materials; for a stiffness field E_z = 1 / S33 |
| thermal conductivity | W/(m K) | per element | the layers' conductivities; k_zz of a tensor field |
| von Mises stress | Pa | per element | the static analysis (options.loads, supports) |
| equivalent strain | 1 | per element | sqrt(2/3 e_dev : e_dev) of the static analysis |
| strain-energy density | J/m^3 | per element | 1/2 sigma . epsilon of the static analysis |
| displacement magnitude | m | per node | the static analysis |
| temperature | K | per node | steady conduction (options.thermal; default 373.15 K inside, 293.15 K outside) |
| electric field magnitude | V/m | per element | the piezoelectric static solution with options.voltage across the piezoelectric layers (default 1 V); only in those layers |
| magnetic field | - | - | unavailable: no magnetic solver represents a stack (refused with the reason) |

**Sampling:**
- **Per element:** one value at the element's centre, drawn flat on that
  element's faces. Graded layers show the model's sublayers (`sublayers`), not
  a smooth gradient, and a note says so.
- **Per node:** the solver's own nodal values. The centre of a quadratic face
  takes the face's quadratic interpolation, as the element does.

No interpolation suggests a resolution the solver lacks.

**The legend** gives the label, the unit, the sampling, the range (the
solver's own extreme values) and what computed it. The colour bar is the
renderer's palette (viridis), from the minimum on the left to the maximum on
the right.

## Display and solve

A view without a solved field (the geometry, the material properties) uses a
geometry-only mesh (`mechanics::meshLayeredGeometry`). An interface model the
3D solid does not represent, such as a cohesive zone, is then drawn and noted
("not represented by the 3D solid"). Every solved field uses the strict body,
which refuses it.

## Through the API

`MatterService.GetMaterialView(architecture_id, stack_id, field, options)`
returns the view as JSON:
- regions: positions, triangles, an outer flag per triangle;
- lines, interfaces, directions;
- the field: positions, values, triangles, unit, range, sampling, source;
- notes.

`GetMatterCapabilities` lists `viewFields`, with what each needs.

## The internal architecture in the visualization engine

REQ-CHAT-20261128-110, RES-FAM-054, ADR-000315. Code: `src/core/coupling/ArchitectureVisualization.{h,cpp}`.
Test: `tests/core/test_architecture_visualization.cpp`.

The inside of a feature or region is shown through the visualization engine
(`docs/visualization/DATA_MODEL.md`): every view is a dataset its layers,
probes, glyphs and comparisons take like any other field.

| Level | Datasets | Representation |
|---|---|---|
| component | the cell's effective conductivity over the host region (tensor), its directional values (surface) | homogenized |
| representative | the periodic cell repeated (phases) | resolved |
| cell | phases with their roles, interfaces, grain axes; temperature gradient and heat flux, or electric field, displacement and energy density; thin-feature and overhang maps | resolved |
| local | the same fields over a box of voxels around the largest flux | resolved |

Ids are `<architecture>/<feature or region>/<scale>/<name>`; the Matter panel
registers them under `matter/`. The levels come with how the cell contributes
to the component: the homogenization of the same voxel model, whether the
model resolves every phase, and the scale-separation assessment.

The manufacturing maps answer only what the host region's process states:
the local thickness against the minimum feature size (known to a voxel, so a
third class marks the voxels within one voxel of the minimum; the corners of
a thick body are thin by this measure), and the support of each solid voxel by
the layer below within the self-supporting angle along an axis-aligned build
direction. Anything else is reported not assessed, with the reason.

A comparison with measurements keeps the measured values at the measured
points; the prediction is read there, and the residual and the combined
standard uncertainty sit on the same points. A reconstructed or interpolated
measurement is derived data, said so in its assumptions and its legend.

In the application: Matter panel, 3D View tab, "Inside" (JSON options) and
"Open in the visualization workspace". Through the API:
`MatterService.EvaluateArchitecture` with the operation `visualization`
(`"datasets": true` returns the datasets themselves).

## Limits

- The stack view: surfaces only in the panel's own drawing; as a dataset
  (`visualization` evaluation with a stack and one of its fields) the
  engine's techniques apply.
- The internal architecture: voxel models only (no conformal meshes); the
  local fields are conduction and electrostatics (no local stress or strain of
  a cell: the elastic homogenization gives its effective tensor only); the
  component level shows the conduction tensor; manufacturing maps for
  axis-aligned build directions; no process-induced field.
- The view's field is one at a time.
- Positions are in the stack's frame: a stack bound to a scene object is not
  moved to it.
