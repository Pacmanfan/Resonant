---
id: ui.energy-focusing-demo
title: Demonstration J: The Energy-Focusing Metamaterial
category: User Interface Reference
order: 129
status: available
summary: Watch a flat slab of graded aluminium rods gather a sound wave into a focus in ten scenes - the structure, its graded rods, the cell's band structure and the material map, a burst crossing it in three dimensions with its wavefronts as surfaces of equal pressure, the steady field's wavefronts, interference, energy-flow streamlines and tracers, the uniform slab as the reference geometry, the exposure of both slabs in three dimensions, the power balance, a frequency sweep and the comparison. Simulation-based.
keywords: [demonstration, metamaterial, gradient index, graded-index lens, sonic crystal, rod lens, focusing, energy density, streamlines, isosurface, volume, Demo Studio]
related: [ui.demo-studio, opt.metamaterials, opt.engineered-wave-structures, ui.visualization-workspace]
---

**Demo Studio > J. The Energy-Focusing Metamaterial** runs the demonstration
on the example `examples/metamaterials/f-energy-focusing-lens.resonant`
(EFM-1). From the command line, run
`resonant --run-demo demo-j-energy-focusing-metamaterial`; add `--demo-video`
to record it.

The demonstration is **simulation-based**. Every number is calculated in the
run: the Functional Structures panel analyses the structures, the full-wave
solver calculates the fields in the plane through the middle of the rods
(with every rod resolved) and a burst through both slabs in three
dimensions. The captions and the narration state no numbers; they say what is
shown and where it comes from.

**Why it is called a metamaterial.** The cells are far smaller than the
wavelength, the slab's faces are flat, and the focusing comes from how much
of each cell is rod: a graded effective index. It is a non-resonant,
gradient-index metamaterial. The reference geometry, the same rods with one
radius and the same total filling, concentrates only a little, by ordinary
diffraction at its finite width; the demonstration says so.

The scenes:
1. **The structure:** the slab between a plane of sources and the target.
2. **Internal geometry:** the rods from above, thickest on the axis.
3. **Material architecture:** the axis cell's band structure (the operating
   frequency below its first gap), the design index row by row, and the
   solver's material map.
4. **An incoming wave:** a burst leaves the plane of sources (three
   dimensions).
5. **Propagation:** the volume cut open; the wavefronts curve inside the slab.
6. **Focusing and interference:** the focal line behind the slab; the
   wavefronts in three dimensions as surfaces of equal pressure; in the plane,
   the steady field with its wavefronts, streamlines of the energy flow, fluid
   tracers (magnified, and shown as tracers: they do not carry energy) and the
   energy density's interference lobes.
7. **The reference geometry:** the uniform slab's energy density against the
   lens's, and both three-dimensional runs side by side.
8. **The energy distribution:** the exposure of both three-dimensional
   runs side by side; the gain over the run without the slab; the power
   through a box around the lens, which balances.
9. **A parameter change:** the frequency swept in the Functional Structures
   panel, and the field at a higher frequency.
10. **The comparison results:** `efm-1-comparison.json` and
    `efm-1-wave-experiment.json` in the run folder, with their SHA-256 in the
    manifest.

The three-dimensional runs start in the background with the second step and
take tens of seconds each on a GPU, a few minutes each on a CPU. Their layers
stay in the **Visualization** dock after the run; the **Living Wave Engine**
panel replays them.
