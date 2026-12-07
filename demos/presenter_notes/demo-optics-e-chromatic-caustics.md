# Optics E. Chromatic and Multispectral Caustics - presenter notes

A numerical simulation throughout (geometric optics, preview fidelity): say so when asked; nothing is fabricated or measured.
The configuration is `examples/optics/e-chromatic-caustics.json`; the Configuration tab restores it.

## Steps

1. **Open the Sculpting Light project: the eight configurations kept as scenes** - Sunlight is not one colour. What happens to a caustic designed for green light when the whole spectrum passes through it? The application traces it.
2. **The Optical Engineering workspace**
3. **Keep configuration E in the project as 'Sculpting Light E'** - The configuration is kept in the project as the engine reads it: one undoable step, restorable to its original at any time.
4. **The scene editor: the document's members as the engine reads them** - The scene: a PMMA plate in sunlight, designed at one wavelength, then traced at several and as a white spectrum.
5. **The target editor** - The target is a drawing, the Resonant logo, read from its SVG file.
6. **The design editor: the design's parameters** - The wavelength of the design is one of the parameters; the chromatic study traces the result at the others.
7. **The element as given, traced: a forward simulation of the unshaped scene** - The flat plate first: a plain patch, the same in every colour.
8. **The irradiance of the unshaped element** - The unshaped element's irradiance on the target: the starting point the design improves on.
9. **The inverse design as a job, at preview fidelity** - The design at one wavelength, then the chromatic study: the same surface traced at red, green and blue and as a white spectrum, and in other glasses.
10. **The solver: progress, convergence and metrics** - The study's metrics: each wavelength's picture against the target, and each variant's.
11. **The irradiance heat map** - The irradiance at the design wavelength: the logo, sharp.
12. **The cinematic presentation** - The spectral picture in colour: the logo's edges split into fringes, because each wavelength bends by its own amount.
13. **The cinematic presentation (variant fused-silica)** - The same design in fused silica, which disperses less: narrower fringes.
14. **The cinematic presentation (variant polycarbonate)** - And in polycarbonate, which disperses more: wider fringes.
15. **The analysis of the design's beam** - The analysis of the design wavelength's beam: efficiency, contrast and the light outside the logo.
16. **The cinematic presentation** - The cinematic presentation of the white-light picture through the PMMA plate.
17. **The View tab: every view of the result, and the Solver tab to run it again** - Every view, every number and every picture came from this run. The configuration can be edited, designed again and restored to its original.

## Interactive controls

* Configuration tab: keep this configuration in the project, restore its original, delete it
* Scene tab: every member of the document as the engine's JSON (sources, element, materials, target, settings), applied as one undoable step
* Target tab: the target from text, an image, an SVG drawing, a geometric pattern or a grid of spots, with gamma, floor, background, blur and inversion
* Design tab: element size and material, source kind, power, wavelength and angle, target distance, orientation and size, fidelity, rays, surface nodes, target cells, iterations and corrections
* Solver tab: start and cancel the design, forward validation, analysis and sensitivity sweeps, with progress, convergence and metrics
* View tab: the six views (engineering, ray paths, surface geometry, irradiance heat map, volumetric, cinematic presentation)
