# Demonstration J: the energy-focusing metamaterial

*A flat slab of rods that gathers sound by its inner structure.*

Demonstration J of Demo Studio (`demo-j-energy-focusing-metamaterial`) and its
study EFM-1 (`examples/metamaterials/f-energy-focusing-lens.resonant`).
Requirements: `docs/requirements/metamaterials.md` RES-META-032..034. Decision:
ADR-000298. Request: REQ-CHAT-20261128-049 (Prompt 29 step 17).

Every number on the screen and below is calculated by the application. Nothing
is measured; the design is illustrative.

## Start it

- **Demo Studio:** *J. The Energy-Focusing Metamaterial*.
- **Command line:** `resonant --run-demo demo-j-energy-focusing-metamaterial`
  (add `--demo-output <folder>`; `--demo-video` records it).
- **By hand:** open the example; analyse `efm-lens` and `efm-uniform` in the
  Functional Structures panel; *Calculate* in the Living Wave Engine panel
  (the project's wave experiment); add layers in the Visualization dock.

## Is it a metamaterial?

The request forbids calling ordinary geometric focusing metamaterial
behaviour. EFM-1 is classified as a **non-resonant, gradient-index
metamaterial in the effective-medium sense**, on these grounds, each computed:

| Ground | Value |
|---|---|
| Cells much smaller than the wavelength | lattice constant 10 mm, wavelength 68.6 mm at 5 kHz: a / lambda = 0.146 |
| The wave sees one medium there | the axis cell's first band is straight; its long-wave speed (plane-wave Bloch analysis) is 290.7 m/s, an index of 1.180, against Rayleigh's design value 1.1804 |
| Below the lattice's own reflection | the first gap along the propagation direction starts at 11.30 kHz; the design's long-wave limit c0 / (4 a) is 8.58 kHz |
| Flat faces | the slab is a rectangle 80 x 210 mm: its outline does not focus |
| The graded filling focuses | the same rods with one radius and the same total cross-section (the reference geometry) barely concentrate |

What it is not: it is not locally resonant and has no negative index; the
uniform slab's weak concentration comes from its finite width (it delays the
middle of the wave against the air beside it) and is ordinary diffraction.
The solver never uses the effective index: every rod is resolved on the grid.

## EFM-1

| | |
|---|---|
| Medium | air, 1.204 kg/m3, 343 m/s (the 3D runs: 343.23 m/s, the project's medium), lossless |
| Rods | aluminium, rigid to sound in air (no acoustic values given: the solver's rigid body); square lattice a = 10 mm |
| Engineered lens | 21 rows x 8 columns; radius from 3.5 mm on the axis to 1.5 mm at the edges: n(y) = 1.1804 sech(5.246 y), n from 1.180 to 1.035 (`designSechRodLens`); front face at x = 60 mm |
| Reference geometry | the same 168 rods, each 2.90 mm (the same total cross-section) |
| 2D experiments | plane source at x = 20 mm across the region 0.4 x 0.3 m, 1.25 mm cells (320 x 240), steady field at the frequency f with and without the slab; target disc 12 mm at x = 268 mm on the axis |
| 3D experiment | rods 130 mm tall; a plane of 91 emitters at x = 20 mm (y within 120 mm, z within 60 mm, 20 mm apart); a six-cycle 5 kHz burst under a Hann window; region 340 x 280 x 170 mm on 1.25 mm cells with absorbing layers of ten cells |
| 3D target | a sphere of 17 mm at x = 268 mm: where the plane calculation focuses (a design target, not a result) |

## What was calculated (full resolution, development machine)

### In the plane (per metre of rod length), 5 kHz

| | Graded lens | Uniform slab |
|---|---|---|
| Energy density in the target over the run without the slab (`focus.gain`) | 3.19 | 1.34 |
| Where the energy density peaks | x = 268 mm (128 mm behind the lens), on the axis | x = 280 mm, on the axis |
| Spot width across the axis (half peak energy density) | 53 mm (0.77 wavelength) | 170 mm |
| Power sent back (1 - power in with / without, box front) | 5.5 % | 12.2 % |
| Power drawn in through the box's sides (share of the power in) | 1.9 % | 3.6 % |
| Power balance around the slab (in - out) / in | 1.1 x 10^-6 | 1.1 x 10^-6 |
| Steadiness of the field | 0.08 % | 0.10 % |

The graded lens concentrates 2.39 times as much as the uniform slab
(`gainRatio`). The power balance is taken around the box from 50 to 150 mm
along the wave and +-120 mm across it; without either slab the power entering
it is 8.50 mW per metre of depth. The lens moves energy towards its axis: the
gain map is above one on the axis behind it and below one beside the focus.

The frequency sweep (gain in the same target, each point a calculation with
and without the lens):

| f | 3.5 kHz | 5.0 kHz | 6.5 kHz | 8.0 kHz |
|---|---|---|---|---|
| gain | 1.73 | 3.19 | 6.20 | 4.74 |

At 6.5 kHz the spot is 41 mm wide (0.77 wavelength) and 10.8 % of the power
is sent back; at 8.0 kHz the cell is 0.23 wavelength, close to the design's
long-wave limit, and the gain falls again.

### In three dimensions (the wave experiment)

Both configurations on one grid: 272 x 224 x 136 cells of 1.249 mm (41.2
cells per wavelength at the burst's highest frequency, phase-velocity error
0.07 %), 1118 steps of 2.00 us (2.23 ms), 17 to 19 s each on the
development machine's GPU (CUDA, double precision); a few minutes each on its
CPU.

| | Uniform slab (reference) | Graded lens (engineered) | Ratio |
|---|---|---|---|
| Largest pressure behind the rear face | 15.1 Pa, at the slab's rear face off the axis (y = 49 mm) | 20.1 Pa, on the axis 69 mm behind the lens | 1.33 |
| Target: mean peak pressure | 13.8 Pa | 17.4 Pa | 1.27 |
| Target: mean exposure (integral of p^2 dt) | 0.0424 Pa^2 s | 0.0695 Pa^2 s | 1.64 |
| Share of the target plane's exposure inside the target disc (the disc is 1.9 % of the plane) | 8.0 % | 13.6 % | 1.70 |
| Width of the spot across the rods / along them (half peak pressure) | 199 / 95 mm | 66 / 99 mm | |
| Energy through the target plane (plane-wave estimate) | 1.15 uJ | 1.10 uJ | 0.95 |
| Rise of the energy after the sources stopped | 0 | 0 | |

Read with care:

- **Weaker in three dimensions.** The rods end; the wave also passes above and
  below them. The lens-over-reference ratio of the exposure (1.64) is below
  the plane's 2.39, and the 3D maximum lies closer to the lens than the plane
  calculation's focus.
- **A focal line, not a point.** The grading runs across the rows only: the
  spot is elongated along the rods.
- **Transient against steady.** The 3D quantities are peak pressure and
  exposure of a burst; the plane's are time-averaged steady energy densities.
  They are compared only as ratios within each.
- **Energy is redistributed, not created.** The plane's power balance closes
  to 10^-6; in 3D about the same energy crosses the target plane in both
  configurations.

## How each scene is shown

| Step of the request | Scene | Technique |
|---|---|---|
| 1. Show the structure | the rods, the plane of sources, the target, the volume | scene geometry |
| 2. Reveal its internal geometry | the rods from above | view along the rods |
| 3. Display the material architecture | the cell's band structure, the design index row by row, the solver's material map | curves; a material map (cross-section) |
| 4. Introduce an incoming wave | the burst leaving the plane of sources | volume of the instantaneous pressure (3D) |
| 5. Propagation through the structure | the volume cut open through the slab | cut-away volume (3D) |
| 6. Focusing and interference | the focal line; the 3D wavefronts; the plane's steady field, its wavefronts, energy-flow streamlines, tracers; the energy density's lobes | volume (3D); isosurfaces of the instantaneous pressure (3D); colour map, zero contours (wavefronts), streamlines of the intensity, particle tracers, density map |
| 7. Compare against a reference geometry | the uniform slab's energy density; both 3D runs side by side on one scale | density maps; peak-pressure volumes (3D) |
| 8. Display energy distribution | the exposure of both 3D runs side by side; the gain over the empty run; the power balance | exposure volumes on one scale (3D); diverging map; verified numbers |
| 9. Explore parameter changes | the frequency swept; the field at 6.5 kHz; a geometry parameter changed: the axis rods 1 mm thinner in radius, the gain and the focus before and after | curve; density maps; computed values |
| 10. Comparison results | `efm-1-comparison.json`, `efm-1-wave-experiment.json` | files with SHA-256 in the manifest |

The isosurfaces are those of the instantaneous pressure (the snapshots,
which are interpolated linearly between cell centres); the peak pressure and
the exposure are statistics of each cell over time, which the adapters do not
interpolate, so they are shown as volumes and maps, never as isosurfaces.

The tracers are fluid markers displaced by the calculated particle
displacement (magnified, the factor in their legend); they show how the air
moves, not where the energy goes. The streamlines are those of the
time-averaged intensity, seeded downstream of the source line (traced
backwards on the whole region a streamline ends in the source line, where
every line of the flow begins).

## The request's nine scenes (REQ-CHAT-20261128-091)

Part X of Prompt 31 states the demonstration as nine scenes. Each is met by
steps of the same sequence:

| Scene | Steps | What is shown |
|---|---|---|
| 1. The problem | `open`, `structure` | the plane of sources, the slab and its reference slab, the target marker; the field appears with the wave (scene 3) |
| 2. The engineered structure | `inside`, `cell`, `architecture`, `material-layer` | the rods from above, the cell's band structure, the design index, the material map; no rod resonates, and the narration says so |
| 3. The incoming wave | `incoming`, `cut`, `through`, `wavefront-surfaces` | the volume of the instantaneous pressure and its isosurfaces (wavefronts) |
| 4. Wave interaction | `through`, `wavefronts`, `flow`, `lens-energy`, `balance`, `sent-back`, `drawn-in` | transmission and interference in the plane, the power sent back and drawn in; no local resonance is modelled (the rods are rigid), as the narration says |
| 5. Energy focusing | `focusing`, `lens-energy` | the camera moves to the target; the energy density with the focal position, the peak and mean energy density in the target and the concentration ratio as values computed in the run |
| 6. Reference comparison | `uniform-energy`, `difference`, `difference-map`, `compare-3d`, `exposure-3d` | the lens's energy density minus the uniform slab's (a diverging map), the gains and concentration ratios of both, the 3D runs side by side on one scale |
| 7. Frequency exploration | `sweep`, `sweep-peak`, `lens-high` | the gain over frequency, the frequency of the largest gain, the field at a higher frequency |
| 8. Engineering optimization | `geometry`, `geometry-energy`, `geometry-effect` | one geometry parameter changed (the axis rods' radius, `rmax`, from 3.5 to 2.5 mm): the experiment repeated, the gain about halved (3.2 to 1.8 at 5 kHz) and the focus moved; no optimization is run |
| 9. Conclusion | `compare`, `conclusion` | the structure, the operating frequency, the focal position, the concentration ratio and gain, the frequency of the largest gain, the power balance, what validates it and its limits, as computed values and labels |

## Validation

| What | How | Result |
|---|---|---|
| The rods of the scene against the design | `EnergyFocusingMetamaterial.TheExampleHoldsTheResolvedLensAndItsReferenceGeometry` | every radius equal to `designSechRodLens` to 10^-12; the uniform slab's total cross-section equal to 10^-6 |
| The power through a box | `FocusPowerBox.APlaneWaveCarriesItsIntensityThroughTheBoxAndBalances`: a plane wave's flux in closed form | exact to rounding; the continuum intensity within the grid's dispersion |
| Lossless balance around the rods | `EnergyFocusingMetamaterial.TheGradedLensFocusesTheUniformSlabBarelyAndThePowerAroundBothBalances` | below 10^-4 (1.1 x 10^-6 found) |
| The effective index | the cell's Bloch long-wave speed against Rayleigh's form | 1.180 against 1.1804 |
| The focusing experiment | RES-META-024 (`StructureFocusing.*`): a graded lens focuses short of the ray focus, a diffraction-limited spot, an empty structure changes nothing | unchanged |
| The 3D solver with layered materials | RES-LWE-013 (the exact layered-sphere series) | unchanged |
| The demonstration | `EnergyFocusingDemo.*`, `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults`: from a clean state to completion, six numerical criteria met | the tests run the 3D experiment at an eighth of its frequency, where the rods are not resolved; the 2D experiments at full resolution |
| Through Demo Studio, recorded (REQ-CHAT-20261128-092) | `EnergyFocusingDemo.DemoJThroughDemoStudioRecordsItsStepsCameraResultsComparisonScreenshotsVideoAndManifest`: a recording on the frame clock at 10 frames per second, the segments 25 times faster than presented | all 79 steps done and in the picture in order (98 frames); the five camera steps' poses exact; the five animated segments' cameras on their eased paths at the fraction of the simulated time shown (17 frames between poses); the picture changes at eight transitions; 11 verification values equal to the step results they read; the comparison's ratios and file equal to the focusing runs; 15 distinct captures; the video assembled and checked; the manifest's sequence, profile and project digests, keyframes, settings, solvers, timing and export digests |

## Limitations

- Illustrative design; nothing measured; no experiment validates EFM-1.
- Rigid rods, lossless air: no viscous or thermal boundary layers at the
  rods, which a real rod lens has.
- The plane experiments treat the rods as infinitely long; the 3D runs are
  transient bursts, not steady states.
- The band structure treats the rod as a dense fluid (the plane-wave
  expansion cannot hold a rigid body).
- No optimization is run in the demonstration: scene 8 changes one geometry
  parameter and computes its effect. `efm-lens` is a functional structure,
  its rod radius on the axis a design parameter, and it can be optimized in
  the Optimization Studio (RES-META-028).
