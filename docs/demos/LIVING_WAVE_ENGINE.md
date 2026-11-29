# The Living Wave Engine

*Sculpting the movement of energy through matter.*

Demonstration V of Demo Studio (`demo-v-living-wave-engine`), its reference
study LWE-1 (`examples/living_wave_engine/lwe-1.resonant`) and the animated
wave experiment behind them. Requirements: `docs/requirements/living_wave_engine.md`
(RES-LWE-001..013). Decision: ADR-000245. Request: REQ-CHAT-20261128-182.

Everything that moves on the screen is a time step the acoustic FDTD solver
recorded. The sphere is the solver's own material map. Every number is read
from the two runs. Nothing is drawn by hand, and no focal point is placed.

## Start it

- **In the application:** Tools ▸ **THE LIVING WAVE ENGINE** (*Watch energy
  move through an engineered material.*), or the *Start the demonstration*
  button of the **Living Wave Engine** panel (Panels menu). The panel shows
  what will be calculated (cells, steps, memory, estimated time), the progress
  and *Cancel* before anything is animated.
- **From the command line:** `resonant --living-wave-engine` starts it when the
  window opens and leaves the result on screen; `resonant --run-demo
  demo-v-living-wave-engine` runs it unattended and exits (add `--demo-output
  <folder>`; `--demo-frames 30` to record frames).
- **By hand:** open the example, press *Calculate* in the panel, then *Show*
  and *Play*.

The calculation is two full-wave runs of about ten million cells each. On the
development machine each takes about a minute; nothing is shown as a result
before both are in.

## Capability audit (RES-LWE-001)

What exists was checked in the code, not in roadmap prompts.

| Asked for | Found | Used |
| --- | --- | --- |
| Acoustic wave solvers | Analytical free field, Kirchhoff reflectors, and the staggered-grid FDTD solver in 2D and 3D with per-cell materials, absorbing layers, probes, snapshots, an energy trace, CPU threads and CUDA | **The FDTD solver, in 3D** |
| Elastic wave solvers | Structural finite elements (modes, harmonic, transient of plates and solids), no transient elastic *field* solver with propagating shear and compression waves on a grid | Not used; an elastic version would have been invented physics |
| Frequency-domain solvers | Analytical acoustic fields; harmonic extraction from FDTD runs | Not used: a harmonic field is a steady state, not a wave entering a material |
| Focusing and lens models | A spherical-surface lens kind rasterized into FDTD; Kirchhoff reflectors; phased-array focusing | The rasterization of scene bodies into material cells |
| Metamaterials, periodic structures | Bloch analyses of lumped and layered cells, retrieval, effective media; resolved FDTD structures in progress on another track | Not used |
| Graded material fields, anisotropy | Scalar and tensor material fields in `materials` and `matter`; **not** read by the FDTD grid, which takes one of at most 255 uniform materials per cell | A grading built from ten nested uniform bodies |
| 3D layered solids | A layered-solid mechanical model (Lamé, radial conduction) | Not used (statics, not waves) |
| Field-programmable or evolving materials | Material-state models (plasticity, damage, phase change) with no coupling into the FDTD solver | Not used |
| Scientific Visualization Engine | A data model in progress on another track; in the viewport: slices of a complex field, coloured meshes, lines | Extended by one render layer (volume, material, slices) |
| GPU rendering | OpenGL 4.5 core layers; no volume display, no instancing | Extended |
| Demo Studio | Profiles, sequences, captions with provenance, exports, fixed-rate frames, manifests | Used as it is, plus one action (`animate`) |
| Animation and video | A phase animation of harmonic fields; snapshots shown one at a time; frames to be encoded outside the application | Playback of snapshots added; video still assembled outside |
| Camera paths | A pose per demonstration step | Eased moves between poses added |

**Choice.** Acoustic propagation, three dimensions, a transient burst, a
graded lens made of concentric layers: the strongest combination that is
implemented, and after this request also referenced in three dimensions
(below).

## LWE-1, the experiment (RES-LWE-002, -003)

| | |
| --- | --- |
| Medium | Air as an ideal gas at 293.15 K: 343.23 m/s, 1.2041 kg/m³, no loss |
| Source | A monopole at x = −50 mm, 1 Pa at 1 m, six cycles at 40 kHz under a Hann envelope (150 µs) |
| Structure | A sphere of radius R = 25 mm at the origin (5.8 wavelengths across) |
| Engineered | Ten concentric layers, 2.5 mm each, sampling n(r) = √(2 − (r/R)²) at their mid radii: n from 1.412 (centre) to 1.048 (surface). Each layer: density n² ρ₀, speed c₀/n, no loss |
| Reference | The same sphere of one material with n² = 7/5 (n = 1.183): the volume mean of n² of the Luneburg profile, hence the same mass (within 0.3 %) |
| Target region | A sphere of radius 4.29 mm (half a wavelength) at x = +50 mm: the paraxial geometric image of the source, 1/s + 1/s′ = 1/R with s = 2R |
| Observation region | x ≥ 0 (behind the sphere's centre plane) and more than 20 mm from the source: where the peak is searched |
| Probes | On the axis at −30, 0 and +30 mm, and at the target |
| Simulated region | 120 × 76 × 76 mm with absorbing layers of ten cells on every face |

The layers are **idealized effective fluids**. The constitutive choice
(density n² ρ₀ with the bulk modulus of air) is the long-wavelength picture of
a rigid-frame medium whose tortuosity slows the wave; no microstructure is
modelled, no such part was built and nothing was measured. In the project the
materials carry the provenance *theoretical* and say this.

The target is a **design intention**, not a result. The demonstration reports
where the calculated maximum lies relative to it.

## Numerical conditions (RES-LWE-004)

Both configurations run on one grid, with one time step, duration, signal and
set of boundaries.

| | |
| --- | --- |
| Cells | 264 × 167 × 167 in the region (7.36 million), 9.93 million with the absorbing layers |
| Cell size | 0.4554 mm: ten cells per wavelength at the burst's highest significant frequency (53.3 kHz) in the slowest layer (11.9 in the reference's material) |
| Time step | 0.7276 µs (0.95 of the stability limit), 770 steps, 560.3 µs |
| Numerical phase-velocity error | up to 1.4 % along a grid axis at the highest frequency |
| Display data | 320 snapshots of every third cell (88 × 56 × 56); statistics, probes and energy from every cell and every step |
| Memory | 566 MiB of solver state and 508 MiB of recordings per configuration |
| Cost | 7.6 × 10⁹ cell updates per configuration; about one minute each on the development machine |

The solver's plan warns that the simulated time is shorter than one crossing
of the region's diagonal in the slowest material: the far corners are not
reached by the burst. They are not part of what is measured.

## What was measured (RES-LWE-005)

From the full-resolution run recorded as evidence (the numbers also appear in
`lwe-1-report.json` of every run):

| | Reference: uniform sphere | Engineered: graded lens | Ratio |
| --- | --- | --- | --- |
| Peak pressure in the observation region | 74.4 Pa | 132.4 Pa | 1.78 |
| … where | x = 23.6 mm (inside the sphere, at its back) | x = 34.5 mm (9.5 mm behind the sphere) | |
| … distance from the design target | 26.4 mm | 15.5 mm | |
| Target region: largest peak pressure | 30.2 Pa | 109.5 Pa | 3.63 |
| Target region: mean peak pressure | 19.6 Pa | 86.1 Pa | 4.38 |
| Target region: mean exposure ∫p² dt | 0.0115 Pa² s | 0.216 Pa² s | 18.8 |
| Share of the target plane's exposure inside the target disc (the disc is 0.99 % of the plane) | 1.7 % | 40.8 % | 23.9 |
| Spot width across the axis (half peak pressure) | 3.7 mm | 8.3 mm | |
| Spot width along the axis | 21.4 mm | not bounded inside the region | |
| Highest sidelobe of the ring-averaged peak pressure around the peak | −7.6 dB at 5.0 mm | −27.8 dB at 32 mm | |
| Energy in the grid: maximum | 1.094 µJ | 1.094 µJ | 1.00 |
| Energy left at the end | 0.05 % | 0.006 % | |
| Largest rise of the energy after the source stopped | 0 | 0 | |
| Energy through the target plane, plane-wave estimate | 75 nJ | 69 nJ | 0.92 |

Read with care:

- **The graded lens does not put the focus on the design target.** The
  paraxial image lies at 50 mm; the wave field's maximum lies at 34.5 mm. With
  a lens 5.8 wavelengths across the Fresnel number is about 1.5, and
  diffraction pulls the focus towards the lens; a Luneburg profile is also
  exact only for a source at infinity. The demonstration shows the difference.
- **The reference sphere focuses too**, in its own way: its largest pressure
  is a narrow axial caustic inside and just behind the sphere (3.7 mm wide,
  21 mm long), 74 Pa against 132 Pa. Whether that is "worse" depends on the
  purpose. At the target region the graded lens delivers 4.4 times the peak
  pressure and 19 times the exposure.
- **Both spheres pass about the same energy through the target plane**
  (within 8 %, by the plane-wave estimate). The grading redistributes the
  energy; it does not create any.
- **Fluence and plane energy are estimates**: the integral of p² dt divided by
  ρ₀ c₀ equals the energy through a unit area only for a progressive plane
  wave.
- **Reflected and transmitted energy are not separated** by this solver, and
  the materials are lossless, so no energy is dissipated in them: it leaves
  through the absorbing boundaries. These rows are left out rather than filled
  with a guess.

## Validation (RES-LWE-013 and the rest)

| What | How | Result |
| --- | --- | --- |
| The 3D scheme with layered materials | A monopole behind a three-layer Luneburg sphere three quarters of a wavelength in radius, steady state, against the exact spherical-harmonic series (implemented in the test, no shared code) | Amplitude on the axis behind the sphere within 1.2 % at ten cells per wavelength (5 % allowed; 2.6 % was found at one wavelength of radius); in front within 3 % |
| The uniform baseline | No sphere at all: the burst's peak pressure on the axis | A/r within 4 % plus the source's cell offset |
| A null change | A sphere made of the surrounding medium | The peak-pressure map is unchanged (below 10⁻⁹ Pa) |
| A material change | The uniform sphere against free field: the lag of the recording behind the sphere | (n − 1)·2R/c₀ = 26.7 µs within 25 % |
| Comparable runs | Grid, time step, duration, signal, boundaries, source, medium | Identical; a difference is named |
| Reproducibility | The same configuration twice on the CPU | Bit-identical statistics, snapshots and probe recordings |
| Energy accounting | The energy trace after the source has stopped | Never rises (below 10⁻⁹ of its maximum); less than 1 % is left at the end |
| Recording | Stride snapshots against full ones; statistics against a probe's recording | Equal samples; equal to 10⁻⁶ |
| Measurement accuracy | Width, concentration and sidelobe level of analytic fields | Within 2 %, 2 % and 0.6 dB |
| Playback | Order, the frame shown for a time, the end state, speed, stepping, restart | `LivingWaveEngineUi.*` |
| Camera | The same move twice | Identical poses at every frame |
| Labels | The quantity named in the overlay and the report against the data handed to the renderer | `LivingWaveEngineUi.*` |
| Stale results | A changed parameter, undo, cancel | Marked, kept, never shown as current |
| The demonstration | From the interface, to completion, twice | Report with checksum, four captures |

The core suite runs the experiment at a fifth of its frequency (the same
geometry 1.2 wavelengths across, about 1/600 of the work) and the GUI suite at
an eighth, which are different physical cases used only where the statement tested does not depend
on the frequency. The full-resolution run is recorded as evidence.

## What is shown, and what is not (RES-LWE-006..010)

- **Instantaneous pressure**: the solver's snapshot nearest before the
  playback clock. Warm is positive, cool is negative, quiet is dark.
- **Peak pressure of the run**: each cell's largest |p| over every time step,
  at the simulation's resolution. For this narrow-band burst it is the peak of
  the envelope. It is not an instant.
- **Exposure**: each cell's integral of p² dt.
- **Not shown**: phase (a transient has none), intensity vectors (the solver
  does not record the flux), isosurfaces.
- **Time.** One second of playback shows 28 µs of simulated time at speed 1
  (the run in twenty seconds). The solver's wall-clock time is shown in the
  engineering mode. Frames are never blended in time: at slow speeds the same
  recorded instant is shown for several frames.
- **Resolution.** The volume is sampled from every third cell of the
  simulation grid; the ray marcher's step count is a display setting. Neither
  changes a result.
- **Depth.** The volume is blended over the frame: scene objects in front of
  it do not hide it. While a presentation is shown the scene's own meshes and
  markers are not drawn.

## Recording a video

The existing pipeline (`docs/demos/VIDEO_PRODUCTION_GUIDE.md`):

```bash
resonant --run-demo demo-v-living-wave-engine --demo-frames 30 --demo-output <folder>
```

While frames are captured the presentation advances by exactly one frame's
playback time per captured frame, so the simulated time and the camera in the
frames are those of a 30 frames-per-second playback whatever the machine's
speed. The frames are the application window at the size it had at the start;
the video is assembled from them outside the application.

## Hooks for previews and tests

Two environment variables, recorded with every run they affect:

- `RESONANT_WAVE_EXPERIMENT_SCALE` — scales every frequency of the
  experiment's calculations (the panel's *Preview* is 0.5). The overlay and
  the report state the scale.
- `RESONANT_WAVE_PLAYBACK_SCALE` — plays a demonstration's segments that many
  times faster. It changes no result and no simulated time shown.

## Limitations

- Linear acoustics of fluids at rest: no shear waves, no structural
  vibration, no viscous or thermal losses, no nonlinearity.
- Idealized effective fluids for the layers; no microstructure; nothing
  measured.
- The sphere is represented in steps of one cell; the source is a monopole in
  one cell, up to 0.87 cells from its nominal position.
- The reference of the solver is at three quarters of a wavelength of radius
  and three layers (and was also run at one wavelength); the demonstration's
  case (2.9 wavelengths, ten layers) is larger than the referenced one.
- CPU and CUDA runs agree to rounding, not bit for bit; the demonstration
  asks for the fastest available backend and records which one ran.
- A graded structure must be built from uniform bodies (at most 254
  materials); continuous material fields are not read by the FDTD grid.
- Reflected and transmitted energy are not separated; fluence is an estimate.
- No isosurfaces, no occlusion of the volume by scene objects, no video
  encoding in the application.
- The per-cell statistics cost a pass over the field every time step.
