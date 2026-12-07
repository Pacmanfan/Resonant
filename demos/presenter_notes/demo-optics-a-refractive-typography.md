# Optics A. Refractive Typography - presenter notes

A numerical simulation throughout (geometric optics, preview fidelity): say so when asked; nothing is fabricated or measured.
The configuration is `examples/optics/a-refractive-typography.json`; the Configuration tab restores it.

## Steps

1. **Open the Sculpting Light project: the eight configurations kept as scenes** - Can a clear plate of plastic write a word in sunlight? In this demonstration the application computes the shape that does it, then checks it by tracing the light again.
2. **The Optical Engineering workspace**
3. **Keep configuration A in the project as 'Sculpting Light A'** - The configuration is kept in the project as the engine reads it: one undoable step, restorable to its original at any time.
4. **The scene editor: the document's members as the engine reads them** - The scene as the engine reads it: the sun as a source, a PMMA plate, the air around it and a white screen behind it.
5. **The target editor** - The target is the word RESONANT, drawn into a grid of relative irradiance: bright where the letters are, nearly dark around them.
6. **The design editor: the design's parameters** - The design's parameters: the plate's size and material, the source, the distance and orientation of the screen, and the sampling.
7. **The element as given, traced: a forward simulation of the unshaped scene** - First, the plate as it is: flat. The light passes through almost unchanged and lights a plain square on the screen, nothing more.
8. **The irradiance of the unshaped element** - The unshaped element's irradiance on the target: the starting point the design improves on.
9. **The inverse design as a job, at preview fidelity** - Now the inverse design: an optimal-transport map from the light arriving to the word, a surface whose slopes realise it, then corrections checked by tracing.
10. **The solver: progress, convergence and metrics** - The Solver tab follows the design: its progress, the convergence of each forward-validated correction, and the metrics of the result.
11. **The engineering view** - The engineering view: the plate, the screen and the light that reaches it, with the energy ledger of the trace.
12. **The ray paths** - The ray paths: each line is one traced ray, from the sun through the shaped plate to the screen.
13. **The surface geometry** - The designed surface, exaggerated so that its relief is visible: the computed height field of the plate's exit face.
14. **The irradiance heat map** - The irradiance on the screen: the word, formed by refraction alone.
15. **Forward validation: the designed element traced again on its own** - An independent check: the designed plate is traced again on its own, with fresh rays, as any other scene would be.
16. **The forward validation's irradiance** - The forward validation's irradiance: the word survives an independent trace.
17. **The analysis of the design's beam** - The analysis measures the beam on the screen: efficiency, uniformity of the lit letters, contrast and the light outside them.
18. **The cinematic presentation** - The cinematic presentation: the same computed irradiance, tone-mapped with a soft glow, as the eye would see it on a wall.
19. **The View tab: every view of the result, and the Solver tab to run it again** - Every view, every number and every picture came from this run. The configuration can be edited, designed again and restored to its original.

## Interactive controls

* Configuration tab: keep this configuration in the project, restore its original, delete it
* Scene tab: every member of the document as the engine's JSON (sources, element, materials, target, settings), applied as one undoable step
* Target tab: the target from text, an image, an SVG drawing, a geometric pattern or a grid of spots, with gamma, floor, background, blur and inversion
* Design tab: element size and material, source kind, power, wavelength and angle, target distance, orientation and size, fidelity, rays, surface nodes, target cells, iterations and corrections
* Solver tab: start and cancel the design, forward validation, analysis and sensitivity sweeps, with progress, convergence and metrics
* View tab: the six views (engineering, ray paths, surface geometry, irradiance heat map, volumetric, cinematic presentation)
