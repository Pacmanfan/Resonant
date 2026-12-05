# Demonstration K: architected matter

*How the internal organization of a material decides its behaviour.*

Demonstration K of Demo Studio (`demo-k-architected-matter`) and its study
AP-1 (`examples/matter/k-architected-panel.resonant`). Requirement:
`docs/requirements/architected_matter.md` RES-FAM-056 (and RES-FAM-055, amended). Decision: ADR-000329.
Request: REQ-CHAT-20261128-050.

Every number on the screen and below is calculated by the application in the
run. The material values are handbook values; the process limits and the
joints' strengths are stated and illustrative. Nothing is measured.

## Start it

- **Demo Studio:** *K. Architected Matter*.
- **Command line:** `resonant --run-demo demo-k-architected-matter`
  (add `--demo-output <folder>`; `--demo-video` records it).
- **By hand:** open the example and use the **Matter** panel: *Regions*,
  *Stack*, *Analyze*, *3D View* (fields, layers, *Visualize* for the lattice),
  *Explore*, *Manufacture* and *Compare*.

## AP-1

| Region | Material and process | Through the thickness |
|---|---|---|
| `skin-lower`, `skin-upper` | Al 6061, machined sheet | 1 mm each |
| `core` | cubic strut lattice of Al 6061, laser powder-bed fusion, 2.5 mm cells | 10 mm; solid fraction 0.12 at each skin, 0.06 at the mid-plane (field `fld-core-solid`, power law on the distance from the mid-plane) |
| `sensor` | PZT-5A, bonded | 0.2 mm |

| Interface | Mechanical | Thermal |
|---|---|---|
| `i-lower-core`, `i-core-upper` (vacuum braze) | perfect bonding, strengths 8 MPa normal, 6 MPa shear | contact resistance 1e-4 m^2 K/W |
| `i-upper-sensor` (epoxy bond line) | finite stiffness, kn 1e13 Pa/m, ks 4e12 Pa/m, strengths 25 and 15 MPa | perfect |

The printer (`proc-pbf-al`): build direction +z, minimum strut 0.4 mm,
minimum feature 0.3 mm, self-supporting from 45 degrees, bridges up to 5 mm.

Two alternatives, derived as revisions of AP-1 (`reason: alternative`):

- `ap-uniform`: the same mass with a uniform core (solid fraction 0.09, strut
  0.521 mm);
- `ap-fine`: the same grading with 1 mm cells (strut 0.169 mm).

The generator of the example is `tools/demo/make_architected_panel.py` (it
starts from `examples/matter/f-multimaterial-structure.resonant` and derives
the alternatives through the automation API).

## What was calculated

Static load: 50 kPa on the sensing face, clamped at both ends. Thermal: one
face at 373.15 K, the other at 293.15 K.

| Quantity | AP-1 (graded) | Uniform core | Fine lattice |
|---|---|---|---|
| Mass per area | 9.38 kg/m^2 | 9.38 kg/m^2 | 9.38 kg/m^2 |
| Largest displacement | 0.140 mm | 0.132 mm | 0.140 mm |
| Highest von Mises stress | 13.3 MPa | 12.9 MPa | 13.3 MPa |
| Joints' failure index (worst: lower braze) | 0.275 | 0.274 | 0.275 |
| Heat flux through the panel | 57.5 kW/m^2 | 58.7 kW/m^2 | 57.5 kW/m^2 |
| Temperature jump at a braze (q R) | 5.75 K | 5.87 K | 5.75 K |
| Cells across the core (scale separation) | 4: marginal | 4: marginal | 10: satisfied |
| Manufacturability | feasible (thinnest strut 422 um, limit 400 um) | feasible | infeasible (169 um struts) |

At equal mass the graded core is about 6 % more compliant and conducts about
2 % less heat. The fine lattice behaves like AP-1 at the scale of the panel
(the panel analyses use the same effective core) and satisfies the scale
separation, but the printer cannot make it.

## How each scene is shown

| Scene | Steps | Shown in |
|---|---|---|
| 1. The material | `material`, `material-view` | Matter panel *Regions*; the 3D material view (region surfaces) |
| 2. Regions and layers | `layers-tab`, `layers-view`, `lattice`, `lattice-layer` | *Stack*; layer boundaries on the body; the cell and the representative block in the visualization workspace (`matter/ap-graded/core-lattice/...`) |
| 3. Interfaces | `interfaces-view`, `interfaces-run` | the declared interfaces outlined by model; the through-thickness response (*Analyze*) |
| 4. Graded fields | `graded`, `graded-data`, `graded-layer`, `graded-modulus`, `modulus-layer` | the body's `property.density` (its numbers); the body's density and Young's modulus as a dataset in the visualization workspace, coloured on a range that spans the core alone (200-330 kg/m^3, 0.2-1 GPa) so that the grading shows |
| 5. The physical model | `model`, `tensor-cell`, `tensor`, `separation` | *Analyze* (modes, assumptions); the homogenized conductivity as a tensor glyph beside the cell it replaces; *Explore* (scale separation) |
| 6. Structural response | `stress`, `deformation`, `structure-run` | `stress.vonMises`, `displacement.magnitude` |
| 7. Thermal response | `thermal`, `thermal-run` | `temperature` |
| 8. Stress concentrations | `concentration`, `joint-check` | `energy.strainDensity` with the interfaces; the failure index |
| 9. Manufacturing | `make`, `make-fine`, `make-fine-layer` | *Manufacture* (full report); the fine cell's thin features in the visualization workspace |
| 10. Alternatives | `compare` | *Compare*: every metric per architecture, no single score |

Each matter step is an operation of the Matter panel (`matter.analyze`,
`matter.view`, `matter.visualize`, `matter.manufacturability`,
`matter.compare`, `matter.evaluate`; listed in `src/app/DemoController.cpp`
above `runMatter`). A refusal of the service fails the step with its reason.
Eight numerical criteria (`verify` steps) check the numbers the narration
states. The stack's body and the cell's voxels are both drawn in the
architecture's frame, so a step that shows the cell first takes the body out
of the viewport (`clearView`); the panel's outline in the scene is hidden for
the same reason. Each scene has its camera step.

## What the demonstration changed in the application

Building the comparison exposed two defects, fixed with it:

- **The comparison and the Manufacture tab judged only the layers.** A
  lattice the printer cannot make was reported feasible. Both now read the
  full manufacturability report (feature size, support, orientation, access,
  deviation, layers): `manufacturing.status`, `manufacturing.violations` and
  `manufacturing.unassessed` in the comparison; violated, then not assessed,
  then satisfied findings in the tab.
- **A graded region was read at one point.** The comparison's effective
  properties and mass per area evaluated a graded region at its mid-plane
  (for AP-1, a core of solid fraction 0.06 instead of its mean 0.09). They are
  now the mean through the thickness (64 midpoints).

The Matter panel also gained what the scenes needed: its Analyze tab offers
the through-thickness response with the interfaces, its Explore tab writes an
evaluation (scale separation, finite cells) out, and opening a stack's field
in the visualization workspace no longer ends the application (the report of
a stack's field has no levels, and the null was read as an object).

## The flagship specification

REQ-CHAT-20261128-112 (Part XIV) specifies the same demonstration in more
detail. Its unit-cell zoom, its multiscale comparison of a resolved and a
homogenized component, its optimization and its experimental-correlation
scenes are not in this demonstration: AP-1 has no measured counterpart, and
the panel analyses do not resolve the struts. They are left to that request.

## Validation

- `tests/core/test_architected_matter_demo.cpp` (`ArchitectedMatterDemo.*`):
  the numbers above, from the services, on the example.
- `tests/app/test_architected_matter_demo.cpp` (`ArchitectedMatterDemo.*`):
  the demonstration in the real main window from a clean state, every step
  done and every criterion met; the matter steps' refusals.
- `DemoStudioTest` runs it with every bundled demonstration;
  `DemoNarration.EveryBundledDemonstrationIsNarratedHonestly` checks its
  narration.

## Limitations

- The core is an effective open-cell material (Gibson-Ashby) in sublayers of
  constant properties: the panel analyses do not resolve the struts. The
  cell is resolved only in its own voxel model.
- Linear elasticity and steady conduction. The joints' failure index is an
  initiation criterion, with no damage evolution.
- The piezoelectric skin counts with its stiffness and mass only.
- The deformed shape is not drawn: the displacement is shown as a colour.
- Handbook values and illustrative limits; simulated data only.
