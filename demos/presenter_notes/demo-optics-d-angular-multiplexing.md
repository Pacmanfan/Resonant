# Optics D. Angularly Multiplexed Images - presenter notes

A numerical simulation throughout (geometric optics, preview fidelity): say so when asked; nothing is fabricated or measured.
The configuration is `examples/optics/d-angular-multiplexing.json`; the Configuration tab restores it.

## Steps

1. **Open the Sculpting Light project: the eight configurations kept as scenes** - Can one mirror show different pictures as the sun moves? Here the application designs a single surface for three positions of the sun, then shows each.
2. **The Optical Engineering workspace**
3. **Keep configuration D in the project as 'Sculpting Light D'** - The configuration is kept in the project as the engine reads it: one undoable step, restorable to its original at any time.
4. **The scene editor: the document's members as the engine reads them** - The document holds the mirror, the screen and three conditions: the same sun at three moments, each with its own picture.
5. **The target editor** - Each condition names its own target. The Target tab lists the conditions and what each one lights.
6. **The design editor: the design's parameters** - The design's parameters: the mirror, the screen, the sampling. The sources belong to the conditions, edited in the Scene tab.
7. **The inverse design as a job, at preview fidelity** - The joint design: the mirror's aperture is shared between the conditions, and each share is designed for its own sun and picture.
8. **The solver: progress, convergence and metrics** - The metrics now come per condition: each picture measured against its own target.
9. **The irradiance heat map (condition earlier)** - The sun in its earlier position: the first picture appears on the screen.
10. **The irradiance heat map (condition middle)** - The middle position: the same mirror, a different picture.
11. **The irradiance heat map (condition later)** - And the later position: the third picture, from the same unchanged surface.
12. **The surface geometry** - The mirror's computed relief: three designs interleaved in one surface.
13. **Forward validation: the designed element traced again on its own** - An independent forward trace of the designed mirror under the later sun.
14. **The forward validation's irradiance** - The validated picture under the later sun.
15. **The cinematic presentation** - The cinematic presentation of the picture under the later sun.
16. **The View tab: every view of the result, and the Solver tab to run it again** - Every view, every number and every picture came from this run. The configuration can be edited, designed again and restored to its original.

## Interactive controls

* Configuration tab: keep this configuration in the project, restore its original, delete it
* Scene tab: every member of the document as the engine's JSON (sources, element, materials, target, settings), applied as one undoable step
* Target tab: the target from text, an image, an SVG drawing, a geometric pattern or a grid of spots, with gamma, floor, background, blur and inversion
* Design tab: element size and material, source kind, power, wavelength and angle, target distance, orientation and size, fidelity, rays, surface nodes, target cells, iterations and corrections
* Solver tab: start and cancel the design, forward validation, analysis and sensitivity sweeps, with progress, convergence and metrics
* View tab: the six views (engineering, ray paths, surface geometry, irradiance heat map, volumetric, cinematic presentation)
