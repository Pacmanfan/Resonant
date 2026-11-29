# V. The Living Wave Engine: presenter notes

Nothing in this demonstration is drawn by hand. The wave is the acoustic FDTD solver's recorded time steps, the sphere is the solver's material map, and every number on screen is read from the two runs. Say so. Say also what it is not: the layers are idealized effective fluids, not a manufactured part, and nothing was measured.

The calculation takes a minute or two at full resolution; use it to explain the two configurations. The design target (the yellow rings) is the paraxial geometric image of the source; the computed focus lies closer to the lens, and the demonstration reports that difference instead of hiding it.

## Steps

1. **Open the LWE-1 reference study** (`open-project`)
2. **The viewport and the Living Wave Engine panel** (`workspace`)
3. **Calculate both configurations with the full-wave solver** (`animate`): Takes a minute or two at full resolution; the panel shows the plan, the progress and Cancel. Nothing is animated until both runs are in.
4. **The viewport alone** (`workspace`)
5. **The engineered material on its own** (`animate`)
6. **Establishing shot: the whole experiment** (`animate`)
7. **Cut the sphere open** (`animate`)
8. **Look inside: the graded layers** (`animate`)
9. **Close the sphere and show the field** (`animate`)
10. **Move to the source** (`animate`)
11. **Wave generation** (`animate`)
12. **Follow the wave to the sphere** (`animate`)
13. **Cut away the near half** (`animate`)
14. **Inside the material** (`animate`)
15. **The whole sphere again** (`animate`)
16. **The transformed wave converges** (`animate`)
17. **Capture the focus** (`capture`)
18. **The complete transformed field** (`animate`)
19. **The largest pressure of the whole run** (`animate`)
20. **Where the pressure was largest** (`animate`)
21. **Both configurations side by side** (`animate`)
22. **The same wave through two spheres** (`animate`)
23. **The comparison as peak pressure** (`animate`)
24. **Where each sphere sent the energy** (`animate`)
25. **Capture the comparison** (`capture`)
26. **Engineering mode** (`animate`)
27. **Geometry, probes and the instrument readings** (`animate`)
28. **Capture the engineering view** (`capture`)
29. **Analytical mode** (`animate`)
30. **Cross-sections and the measured comparison** (`animate`)
31. **Capture the analytical view** (`capture`)
32. **Check that the two runs are comparable and passive** (`animate`)
33. **Export the experiment's report** (`animate`)
34. **Leave the focus on screen** (`animate`)
35. **The panel, for taking over by hand** (`workspace`)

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
- video is assembled from the captured frames outside the application (docs/demos/VIDEO_PRODUCTION_GUIDE.md)
