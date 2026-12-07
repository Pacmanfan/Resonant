# Optics C. Reflective Caustic Sculpture - presenter notes

A numerical simulation throughout (geometric optics, preview fidelity): say so when asked; nothing is fabricated or measured.
The configuration is `examples/optics/c-reflective-caustics.json`; the Configuration tab restores it.

## Steps

1. **Open the Sculpting Light project: the eight configurations kept as scenes** - A mirror usually returns the sun as a bright patch. Can a sculpted mirror return a word instead? The application computes the relief, then checks it.
2. **The Optical Engineering workspace**
3. **Keep configuration C in the project as 'Sculpting Light C'** - The configuration is kept in the project as the engine reads it: one undoable step, restorable to its original at any time.
4. **The scene editor: the document's members as the engine reads them** - The scene: the sun at an angle, an aluminium mirror and a screen placed along the reflected direction.
5. **The target editor** - The target is a word; the mirror must send each part of the reflected light to its place in the letters.
6. **The design editor: the design's parameters** - The angle of incidence is a design parameter: change it here and the mirror is designed again for the new geometry.
7. **The element as given, traced: a forward simulation of the unshaped scene** - The flat mirror first: the reflected sunlight is a plain patch on the screen.
8. **The irradiance of the unshaped element** - The unshaped element's irradiance on the target: the starting point the design improves on.
9. **The inverse design as a job, at preview fidelity** - The reflective design: the transport map, the mirror's slopes that realise it by reflection, and corrections checked by tracing.
10. **The solver: progress, convergence and metrics** - The convergence and the metrics of the reflected picture.
11. **The ray paths** - The rays arrive at an angle, strike the sculpted mirror and leave towards the screen, each one traced.
12. **The surface geometry** - The mirror's computed relief, exaggerated to be seen: reflection doubles every slope, so it is shallow.
13. **The irradiance heat map** - The word in reflected light on the screen.
14. **The engineering view** - The engineering view with the energy ledger: what the coating absorbs and what reaches the screen.
15. **Forward validation: the designed element traced again on its own** - The sculpted mirror traced again on its own: an independent forward validation.
16. **The forward validation's irradiance** - The validated reflection: the word holds in an independent trace.
17. **The analysis of the design's beam** - The analysis of the reflected beam: efficiency, contrast and the light outside the letters.
18. **The cinematic presentation** - The cinematic presentation of the reflected word.
19. **The View tab: every view of the result, and the Solver tab to run it again** - Every view, every number and every picture came from this run. The configuration can be edited, designed again and restored to its original.

## Interactive controls

* Configuration tab: keep this configuration in the project, restore its original, delete it
* Scene tab: every member of the document as the engine's JSON (sources, element, materials, target, settings), applied as one undoable step
* Target tab: the target from text, an image, an SVG drawing, a geometric pattern or a grid of spots, with gamma, floor, background, blur and inversion
* Design tab: element size and material, source kind, power, wavelength and angle, target distance, orientation and size, fidelity, rays, surface nodes, target cells, iterations and corrections
* Solver tab: start and cancel the design, forward validation, analysis and sensitivity sweeps, with progress, convergence and metrics
* View tab: the six views (engineering, ray paths, surface geometry, irradiance heat map, volumetric, cinematic presentation)
