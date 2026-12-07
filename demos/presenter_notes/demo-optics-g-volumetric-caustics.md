# Optics G. Three-Dimensional Caustic Formation - presenter notes

A numerical simulation throughout (geometric optics, preview fidelity): say so when asked; nothing is fabricated or measured.
The configuration is `examples/optics/g-volumetric-caustics.json`; the Configuration tab restores it.

## Steps

1. **Open the Sculpting Light project: the eight configurations kept as scenes** - Can one plate place light at several depths at once, not just on a screen? The application designs it and traces the energy through the volume.
2. **The Optical Engineering workspace**
3. **Keep configuration G in the project as 'Sculpting Light G'** - The configuration is kept in the project as the engine reads it: one undoable step, restorable to its original at any time.
4. **The scene editor: the document's members as the engine reads them** - A collimated beam and a PMMA plate; the targets are places in space: points, a line, a helix and two planes.
5. **The target editor** - The Target tab lists the spatial targets: each is a part of the design with its own position and share of the light.
6. **The design editor: the design's parameters** - The design's parameters: the plate, the source and the sampling.
7. **The inverse design as a job, at preview fidelity** - The spatial design: the aperture is shared in tiles, each designed to send its light to one place in space, then traced in three dimensions.
8. **The solver: progress, convergence and metrics** - The metrics per part: the peak energy density near each target and its share of the light.
9. **The volumetric view** - The volumetric view: the energy density accumulated in the volume behind the plate, brightest where the light concentrates.
10. **The ray paths** - The rays: bundles converging at different depths, each towards its own target.
11. **The engineering view** - The engineering view: the plate, the volume and the targets' planes, with the ledger of the trace.
12. **The surface geometry** - The computed surface: tiles of different relief, one for each target.
13. **Forward validation: the designed element traced again on its own** - The designed plate traced again on its own, independently.
14. **The forward validation's irradiance** - The forward validation's irradiance on the first of the target planes.
15. **The cinematic presentation** - The cinematic presentation of the light on the nearer target plane.
16. **The View tab: every view of the result, and the Solver tab to run it again** - Every view, every number and every picture came from this run. The configuration can be edited, designed again and restored to its original.

## Interactive controls

* Configuration tab: keep this configuration in the project, restore its original, delete it
* Scene tab: every member of the document as the engine's JSON (sources, element, materials, target, settings), applied as one undoable step
* Target tab: the target from text, an image, an SVG drawing, a geometric pattern or a grid of spots, with gamma, floor, background, blur and inversion
* Design tab: element size and material, source kind, power, wavelength and angle, target distance, orientation and size, fidelity, rays, surface nodes, target cells, iterations and corrections
* Solver tab: start and cancel the design, forward validation, analysis and sensitivity sweeps, with progress, convergence and metrics
* View tab: the six views (engineering, ray paths, surface geometry, irradiance heat map, volumetric, cinematic presentation)
