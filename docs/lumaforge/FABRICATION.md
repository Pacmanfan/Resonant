# Making the physical object

Step 6 turns the optic into printable geometry. LumaForge supports two ways of making a clear
optic, derives every solid from the optical design and checks it before you export it. The
optical design stays authoritative: nothing here changes the optical surface without saying so.

## The two workflows

| Workflow | What LumaForge makes | How you use it |
|---|---|---|
| **Direct negative mold** | The mold: an open box whose cavity floor is the optic's shaped face, turned down. It has a floor, a rim, two pouring and venting channels through the rim and four corner posts that hold a flat cover plate on the fill level. | Print the mold, pour the clear resin to the fill level, lay a flat cover plate (glass) on the posts and let it cure. The cover plate makes the optic's flat face. |
| **Positive master, then mold** | The master: the optic's shape on a support base, optionally with registration keys; a mold box to pour a secondary (silicone) mold around it; for an optic shaped on both faces, a parting plate for a two-part mold. | Print or machine the master, finish its optical face, cast the silicone mold around it in the box, then cast the optic in the silicone mold. |

Both also give the optic itself as a solid, for reference (to print a test piece or to check
the fit).

The direct mold is for an optic with one shaped face: a cavity cannot shape both faces of a
cast. For an optic shaped on both faces LumaForge refuses the direct mold and says to use the
positive master.

## Before a design exists

Step 6 opens once steps 1 to 4 are complete. Until a design has been calculated (step 5) the
optic is the **unshaped blank**, a flat plate. LumaForge can make its geometry, to try the
workflow, your printer and your mold, but says everywhere, in the step, the preview and the
report, that the blank **does not form your image**. Step 6 is complete only with an export of
a designed optic.

## Generating

Choose the workflow, then **Generate geometry**. It runs in the background; the step then lists:

- **What will be made**: every solid with its size, its triangle count and whether it is
  closed and valid;
- **How to make it**: the workflow's steps, with the sizes and quantities (the fill level, the
  resin or silicone volume);
- **Geometric quality (the mesh)**: whether every solid is closed (watertight), manifold,
  consistently oriented and free of self-intersections, and warnings about mesh density and
  mold features (a thin floor or rim, a narrow channel, a steep cavity that is hard to demold);
- **Optical surface quality (what the light will meet)**: for every optical face, how far the
  mesh is from the design at the design's samples (zero, to rounding) and between them, against
  the surface tolerance;
- **Intended changes**: any deliberate change, such as the shrinkage allowance.

The **Geometry** tab on the right shows the solids as they will be printed, side by side.

> A valid mesh is not an optically adequate surface. Closed, manifold geometry prints; the
> optic's quality depends on the printer's resolution, the layer lines, the finish (sanding,
> polishing or coating the optical face) and the casting material.

## How the geometry follows the design

- The optical faces are the design's surfaces as the optical engine traces them in the forward
  simulation: the mesh's vertices at the design's samples lie exactly on them, and the
  geometry resolution (Advanced) adds mesh points between the samples.
- The deviation between the samples is measured on every optical face and reported; a coarse
  mesh is reported as insufficient resolution.
- The shrinkage allowance enlarges the mold and the master (never the reference optic) by
  1/(1 - shrinkage) and is listed as an intended change.
- The design assumes its material's refractive index: cast the optic in that material, or in
  one with the same index.

## Advanced options

| Option | Default | What it does |
|---|---|---|
| Geometry resolution | 2 | Mesh cells per design cell along each side |
| Material shrinkage | 0 % | The mold and master are enlarged to allow for it |
| Mold wall | 6 mm | The rim around the cavity |
| Mold floor | 4 mm | The material under the deepest point of the cavity |
| Pouring and venting channels | on | Two channels through the rim |
| Cover alignment posts | on | Corner posts that hold the cover plate on the fill level |
| Support base | on | The base under the master |
| Registration keys | off | Keys on the support base for the secondary mold |
| Mold box | on | The box for the secondary mold |

The service interface accepts every option of the fabrication subsystem (`fabrication.options`
lists them with their defaults, in SI units).

## Exporting

Tick the formats and choose **Export...**. LumaForge writes every solid in every format into
the folder you choose, as `<name>-<solid>.<extension>`, with `<name>-fabrication-report.json`.
Every mesh file is read back after writing and checked to be the same closed solid.

| Format | Units | Notes |
|---|---|---|
| STL (binary) | mm | The usual format for printing |
| STL (ASCII) | mm | Written as `<name>-<solid>-ascii.stl` |
| OBJ | mm | |
| PLY (ASCII) | mm | |
| 3MF | mm | Declares its unit |
| STEP | m | A faceted solid (FACETED_BREP) for CAD |

The fabrication report records the design (its component, material and a fingerprint), the
options, the solids with their checks and the traced optical faces, the steps, the warnings and
the files with their SHA-256 checksums. The export is recorded in the project, with the report,
so it stays traceable to the design it came from.

## Limitations

- Plates only: a lens or a mirror cannot be made into geometry yet, and LumaForge says why.
- The geometry is a mesh; STEP carries it as faceted solids, not as smooth NURBS surfaces.
- Detailed process engineering (resin choice, curing, demolding, polishing) is outside
  LumaForge.
