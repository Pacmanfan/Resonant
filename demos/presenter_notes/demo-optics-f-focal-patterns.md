# Optics F. Multiple Focal Points and Illumination Patterns - presenter notes

A numerical simulation throughout (geometric optics, preview fidelity): say so when asked; nothing is fabricated or measured.
The configuration is `examples/optics/f-focal-patterns.json`; the Configuration tab restores it.

## Steps

1. **Open the Sculpting Light project: the eight configurations kept as scenes** - Not every target is a picture. Here the light must gather into several spots, each with its own power, and the application measures every one.
2. **The Optical Engineering workspace**
3. **Keep configuration F in the project as 'Sculpting Light F'** - The configuration is kept in the project as the engine reads it: one undoable step, restorable to its original at any time.
4. **The scene editor: the document's members as the engine reads them** - A collimated beam, a PMMA plate and a screen: the same kind of scene, a different kind of target.
5. **The target editor** - The target is a set of focal points, each with a position, a power and a size. Other patterns are a selection away.
6. **The design editor: the design's parameters** - The design's parameters, as before; the pattern is chosen in the Target tab or as the configuration's selected target.
7. **The element as given, traced: a forward simulation of the unshaped scene** - The flat plate: the beam passes straight through and lights an even square.
8. **The irradiance of the unshaped element** - The unshaped element's irradiance on the target: the starting point the design improves on.
9. **The inverse design as a job, at preview fidelity** - The design gathers the beam into the requested spots: transport, surface, then corrections checked by tracing.
10. **The solver: progress, convergence and metrics** - The metrics: how much of the light reaches the spots, and how the pattern compares with what was asked.
11. **The irradiance heat map** - The spots on the screen, each formed by refraction through its part of the plate.
12. **The ray paths** - The rays gather into separate bundles, one for each focal spot.
13. **The surface geometry** - The computed surface: a mosaic of lens-like facets, one for each focal point.
14. **Forward validation: the designed element traced again on its own** - The designed plate traced again on its own, independently.
15. **The forward validation's irradiance** - The validated spots: the pattern holds in an independent trace.
16. **The analysis of the design's beam** - The spot analysis: each spot's power, its size and where its centre lies against the request.
17. **The cinematic presentation** - The cinematic presentation of the focal points.
18. **The View tab: every view of the result, and the Solver tab to run it again** - Every view, every number and every picture came from this run. The configuration can be edited, designed again and restored to its original.

## Interactive controls

* Configuration tab: keep this configuration in the project, restore its original, delete it
* Scene tab: every member of the document as the engine's JSON (sources, element, materials, target, settings), applied as one undoable step
* Target tab: the target from text, an image, an SVG drawing, a geometric pattern or a grid of spots, with gamma, floor, background, blur and inversion
* Design tab: element size and material, source kind, power, wavelength and angle, target distance, orientation and size, fidelity, rays, surface nodes, target cells, iterations and corrections
* Solver tab: start and cancel the design, forward validation, analysis and sensitivity sweeps, with progress, convergence and metrics
* View tab: the six views (engineering, ray paths, surface geometry, irradiance heat map, volumetric, cinematic presentation)
