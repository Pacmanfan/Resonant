# Demonstration J - The Energy-Focusing Metamaterial: presenter notes

*A flat slab of rods that gathers sound by its inner structure.*

Everything on screen is calculated by the application in this run from the
example's definition (EFM-1). It is a **simulation**: nothing is measured. The
captions say where each result comes from. The narration states no numbers;
read them from the Functional Structures panel, the step results in the run
manifest, `efm-1-comparison.json` and `efm-1-wave-experiment.json`.

Why "metamaterial" is the right word here, and where it is not: the cells are
far smaller than the wavelength (a seventh of it at 5 kHz), the slab's faces
are flat, and the focusing comes from the graded filling of the cells - an
effective index that the solver never uses, because it resolves every rod. It
is a non-resonant, gradient-index metamaterial; it is not a locally resonant
or negative-index one. The uniform slab's weak concentration is ordinary
diffraction at a finite opening; say so.

| Scene | Show | Say |
|---|---|---|
| 1. The structure | The slab, the plane of sources, the target marker, the simulated volume | Flat faces: nothing in the outline focuses. |
| 2. Internal geometry | The rods from above | Thickest on the axis, thinner towards the edges. |
| 3. Material architecture | The cell's band structure (band 1), the design index across the lens, the solver's material map | Below the first gap the rods act as one smooth medium; the index follows the filling. |
| 4. Incoming wave | The three-dimensional burst leaving the plane of sources | Flat wavefronts approach the slab. |
| 5. Propagation | The volume cut open through the slab | Slowest on the axis: the fronts curve. |
| 6. Focusing and interference | The focal line in three dimensions; the 3D wavefronts as surfaces of equal pressure; in the plane: the steady field, its wavefronts, the streamlines, the tracers, the energy density's lobes | The tracers show the air's motion, magnified; they do not carry energy. |
| 7. Reference geometry | The uniform slab's energy density against the lens's, and the difference of the two; both three-dimensional runs side by side | Same rods, same mean index, no gradient: barely any concentration. |
| 8. Energy distribution | The exposure of both three-dimensional runs side by side; the gain over the empty run; the power balance | Lossless: what goes in comes out; more on the axis, less beside it. Weaker in three dimensions: the rods end. |
| 9. Parameter change | The frequency sweep of the gain; the field at a higher frequency; the axis rods made thinner | Rises with frequency, falls near the long-wave limit. A weaker gradient gathers about half as much. |
| 10. Comparison results | `efm-1-comparison.json`, `efm-1-wave-experiment.json` | The numbers behind every statement. |

The three-dimensional runs start in the background with the second step (tens
of seconds each on a GPU, a few minutes each on a CPU); the incoming-wave
scene waits for the first only if it is not ready.

Run it unattended: `resonant --run-demo demo-j-energy-focusing-metamaterial`
(add `--demo-output <folder>`, and `--demo-video` to record it).
