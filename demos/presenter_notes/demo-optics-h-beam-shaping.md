# Optics H. Precision Beam Shaping - presenter notes

A numerical simulation throughout (geometric optics, preview fidelity): say so when asked; nothing is fabricated or measured.
The configuration is `examples/optics/h-beam-shaping.json`; the Configuration tab restores it.

## Steps

1. **Open the Sculpting Light project: the eight configurations kept as scenes** - A laser beam is brightest at its centre and fades at its edges. Can one plate make it perfectly even over a rectangle? The application designs it and measures it.
2. **The Optical Engineering workspace**
3. **Keep configuration H in the project as 'Sculpting Light H'** - The configuration is kept in the project as the engine reads it: one undoable step, restorable to its original at any time.
4. **The scene editor: the document's members as the engine reads them** - A Gaussian laser beam, a fused-silica plate and a work plane, as an engineer would specify them.
5. **The target editor** - The target is a uniform rectangle: the same irradiance everywhere inside it, nothing outside.
6. **The design editor: the design's parameters** - The beam's power, wavelength and angle, the plate's material and size and the work plane's distance are all parameters.
7. **The element as given, traced: a forward simulation of the unshaped scene** - The unmodified beam on the work plane: bright at the centre, fading towards the edges.
8. **The irradiance of the unshaped element** - The unshaped element's irradiance on the target: the starting point the design improves on.
9. **The inverse design as a job, at preview fidelity** - The beam-shaping design: the transport from the Gaussian profile to the rectangle, the surface, and corrections checked by tracing.
10. **The solver: progress, convergence and metrics** - The figures of merit: uniformity inside the rectangle, the steepness of its edges and the efficiency.
11. **The irradiance heat map** - The shaped beam: an even rectangle where there was a Gaussian spot.
12. **The irradiance heat map (case initial)** - For comparison, the unmodified beam again, traced in the same run.
13. **The surface geometry** - The shaper's computed surface: a gentle relief that spreads the bright centre and gathers the edges.
14. **Forward validation: the designed element traced again on its own** - The designed shaper traced again on its own, independently.
15. **The forward validation's irradiance** - The validated beam: the rectangle holds in an independent trace.
16. **The analysis of the design's beam** - The beam-shaping analysis: uniformity, edge width, efficiency and the light outside the rectangle, against the unmodified beam.
17. **The cinematic presentation** - The cinematic presentation of the shaped beam on the work plane.
18. **The View tab: every view of the result, and the Solver tab to run it again** - Every view, every number and every picture came from this run. The configuration can be edited, designed again and restored to its original.

## Interactive controls

* Configuration tab: keep this configuration in the project, restore its original, delete it
* Scene tab: every member of the document as the engine's JSON (sources, element, materials, target, settings), applied as one undoable step
* Target tab: the target from text, an image, an SVG drawing, a geometric pattern or a grid of spots, with gamma, floor, background, blur and inversion
* Design tab: element size and material, source kind, power, wavelength and angle, target distance, orientation and size, fidelity, rays, surface nodes, target cells, iterations and corrections
* Solver tab: start and cancel the design, forward validation, analysis and sensitivity sweeps, with progress, convergence and metrics
* View tab: the six views (engineering, ray paths, surface geometry, irradiance heat map, volumetric, cinematic presentation)
