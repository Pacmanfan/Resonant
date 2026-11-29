# V. The Living Wave Engine: presenter notes

Nothing in this demonstration is drawn by hand. The wave is the acoustic FDTD solver's recorded time steps, the sphere is the solver's material map, and every number on screen is read from the two runs. Say so. Say also what it is not: the layers are idealized effective fluids, not a manufactured part, and nothing was measured.

Both configurations are calculated in the background from the second step on, the engineered one first, while the set-up is shown; with CUDA each takes about a quarter of a minute, so the presentation does not wait. The overlay states where the results come from: computed in this run, or loaded from a cached computation of the same configuration (a repeated run in the same session). The playback line states the true rate: the simulated time one second of the presentation shows. The design target (the yellow rings) is the paraxial geometric image of the source; the computed focus lies closer to the lens, and the demonstration reports that difference instead of hiding it.

## Steps

1. **Open the LWE-1 reference study** (`open-project`)
2. **Start both calculations in the background, the engineered configuration first** (`animate`): Both configurations are calculated in the background from here on, the engineered one first; nobody waits for a progress bar. A repeated run in the same session takes them from the session's cache, and the overlay says so.
3. **The viewport alone** (`workspace`)
4. **The set-up, while the solver works** (`animate`)
5. **The engineered configuration's result** (`animate`): Waits only if the engineered calculation is not finished yet (a machine without CUDA); the overlay then says what it waits for.
6. **The engineered material on its own** (`animate`)
7. **Establishing shot: the whole experiment** (`animate`)
8. **Cut the sphere open** (`animate`)
9. **Look inside: the graded layers** (`animate`)
10. **Both results, before the field is shown on one colour scale** (`animate`)
11. **Close the sphere and show the field** (`animate`)
12. **Move to the source** (`animate`)
13. **Wave generation** (`animate`)
14. **Follow the wave to the sphere** (`animate`)
15. **Cut away the near half** (`animate`)
16. **Inside the material** (`animate`)
17. **The whole sphere again** (`animate`)
18. **The transformed wave converges** (`animate`)
19. **Capture the focus** (`capture`)
20. **The complete transformed field** (`animate`)
21. **The largest pressure of the whole run** (`animate`)
22. **Where the pressure was largest** (`animate`)
23. **Both configurations side by side** (`animate`)
24. **The same wave through two spheres** (`animate`)
25. **The comparison as peak pressure** (`animate`)
26. **Where each sphere sent the energy** (`animate`)
27. **Capture the comparison** (`capture`)
28. **Engineering mode** (`animate`)
29. **Geometry, probes and the instrument readings** (`animate`)
30. **Capture the engineering view** (`capture`)
31. **Analytical mode** (`animate`)
32. **Cross-sections and the measured comparison** (`animate`)
33. **Capture the analytical view** (`capture`)
34. **Check that the two runs are comparable and passive** (`animate`)
35. **Export the experiment's report** (`animate`)
36. **Leave the focus on screen** (`animate`)
37. **The panel, for taking over by hand** (`workspace`)

## The story

- **problem**: Show, not tell, that a material's internal structure decides where a wave's energy goes.
- **configure**: A point source, a 50 mm sphere in air, a target region behind it. The sphere is either ten graded layers (a Luneburg profile) or one uniform material of the same mass.
- **calculate**: The transient pressure field of both, by the three-dimensional acoustic FDTD solver on one grid, with every cell's peak pressure and exposure and the probes' recordings.
- **meaning**: The graded sphere turns a spreading wave into a converging one; the uniform sphere of the same mass does not. Where the focus lies and how strong it is are results, not inputs.
- **inspect**: Play, pause and step through the recorded time steps; cut the sphere open; switch between instantaneous pressure, peak pressure and exposure; read the target's pressure and the measured comparison.
- **value**: The same solver, material map and measurements apply to any structure a user builds: the demonstration is an ordinary project.
- **assumptions**: Idealized lossless effective fluids, linear acoustics, a staircase sphere on a uniform grid; the design target is the paraxial geometric image, which the wave field need not honour.

## Limitations to state

- linear acoustics of fluids at rest in three dimensions (staggered-grid FDTD); no shear waves, no structural vibration, no viscous or thermal losses
- the layers are idealized lossless effective fluids (density n² times that of air, the bulk modulus of air); the microstructure that would realize them is not modelled and nothing was measured
- the sphere is represented in steps of one cell; the source is a monopole in one cell
- the field is shown at every third cell of the simulation grid and one recorded time step per frame; time steps are never blended
- fluence and plane energy are plane-wave estimates; reflected and transmitted energy are not separated
- the volume display is blended over the frame and is not hidden by scene objects in front of it
- a recording's smoothness depends on how fast the machine captures frames (on integrated graphics three to ten per second); its length and the playback rates it states do not
- the result cache lives in the running application only; a new session calculates again (in the background)
- a recording's smoothness depends on how fast the machine captures frames (on integrated graphics three to ten per second); its length and the playback rates it states do not
- the result cache lives in the running application only; a new session calculates again (in the background)
- a recording's smoothness depends on how fast the machine captures frames (on integrated graphics three to ten per second); its length and the playback rates it states do not
- the result cache lives in the running application only; a new session calculates again (in the background)
