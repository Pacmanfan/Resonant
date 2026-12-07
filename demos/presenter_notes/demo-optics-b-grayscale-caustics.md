# Optics B. Grayscale Image Caustics - presenter notes

A numerical simulation throughout (geometric optics, preview fidelity): say so when asked; nothing is fabricated or measured.
The configuration is `examples/optics/b-grayscale-caustics.json`; the Configuration tab restores it.

## Steps

1. **Open the Sculpting Light project: the eight configurations kept as scenes** - Can light alone paint a portrait in shades of grey? Here the application computes a plate whose refraction does it, then measures how faithful the picture is.
2. **The Optical Engineering workspace**
3. **Keep configuration B in the project as 'Sculpting Light B'** - The configuration is kept in the project as the engine reads it: one undoable step, restorable to its original at any time.
4. **The scene editor: the document's members as the engine reads them** - The same kind of scene as before: the sun, a PMMA plate and a screen, all stated in the document the engine reads.
5. **The target editor** - This time the target is a photograph's tones: every cell of the screen asks for its own share of the light, from dark to bright.
6. **The design editor: the design's parameters** - The parameters stay editable: material, sizes, distances, fidelity and sampling, each change one undoable step.
7. **The element as given, traced: a forward simulation of the unshaped scene** - The flat plate first: a plain bright square, with no picture in it.
8. **The irradiance of the unshaped element** - The unshaped element's irradiance on the target: the starting point the design improves on.
9. **The inverse design as a job, at preview fidelity** - The inverse design moves the light gently across the screen: an optimal-transport map, its surface, then corrections checked by forward tracing.
10. **The solver: progress, convergence and metrics** - The convergence of the corrections and the metrics of the picture: correlation, structural similarity and contrast.
11. **The surface geometry** - The computed surface: soft, broad undulations, because a continuous-tone picture needs gentle redistribution of light.
12. **The irradiance heat map** - The portrait in light on the screen, every shade the result of refraction through the computed surface.
13. **The ray paths** - The ray paths through the plate: where the rays crowd, the picture is bright; where they spread, it is dark.
14. **Forward validation: the designed element traced again on its own** - The designed plate traced again, on its own, as an independent forward validation.
15. **The forward validation's irradiance** - The forward validation's picture: the tones survive an independent trace.
16. **The analysis of the design's beam** - The analysis of the picture in light: efficiency, uniformity, contrast and the share of light where the picture wants it.
17. **The cinematic presentation** - The cinematic presentation of the computed portrait, tone-mapped for display.
18. **The View tab: every view of the result, and the Solver tab to run it again** - Every view, every number and every picture came from this run. The configuration can be edited, designed again and restored to its original.

## Interactive controls

* Configuration tab: keep this configuration in the project, restore its original, delete it
* Scene tab: every member of the document as the engine's JSON (sources, element, materials, target, settings), applied as one undoable step
* Target tab: the target from text, an image, an SVG drawing, a geometric pattern or a grid of spots, with gamma, floor, background, blur and inversion
* Design tab: element size and material, source kind, power, wavelength and angle, target distance, orientation and size, fidelity, rays, surface nodes, target cells, iterations and corrections
* Solver tab: start and cancel the design, forward validation, analysis and sensitivity sweeps, with progress, convergence and metrics
* View tab: the six views (engineering, ray paths, surface geometry, irradiance heat map, volumetric, cinematic presentation)
