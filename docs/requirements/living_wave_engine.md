# The Living Wave Engine: an animated wave experiment (RES-LWE)

**Owner of:** the flagship animated demonstration "The Living Wave Engine", its
reference study LWE-1, the animated display of transient full-wave results
(volume, material, slices, playback, camera moves, overlay) and the measured
comparison of two configurations of a structure.

**Request:** REQ-CHAT-20261128-182 (Prompt 39); REQ-CHAT-20261129-001 (the faster cut). **Decisions:** ADR-000245, ADR-000250.

**Builds on:** `full_wave_acoustics.md` (the acoustic FDTD solver, RES-FULLWAVE),
`wave_manipulators.md` (objects as material cells), `automation.md` (Demo
Studio, RES-DEMO), `application_foundation.md` (the viewport and its render
layers). It adds no solver and no physics.

The rule behind every requirement here: **what moves on the screen is what
the solver calculated.** No wavefront is drawn, no focal point is placed, no
number is typed in.

### RES-LWE-001 — Audit before the scenario

The capabilities that could carry the demonstration are audited against the
code, not against roadmap prompts, and the scenario is chosen from what is
implemented and validated (`docs/demos/LIVING_WAVE_ENGINE.md`, "Capability
audit"). What is missing is named there and is not imitated.
*Verification:* the audit; `scripts/doc_integrity.py`.

### RES-LWE-002 — A wave experiment is data in the project

A project may define one wave experiment (the extension `waveExperiment`):
the simulated region, the source, the target region and its radius, the
source exclusion and the observation region for ranking, the structure's
bounding sphere, the shared numerical conditions (cells per wavelength, travel
time) and two or more configurations, each a list of scene objects to show
and to hide, one with the role `reference` and one `engineered`. It holds no
result and no expected value. A missing object, region, source, target or
radius is refused with its name.
*Verification:* `LivingWaveEngine.TheReferenceStudyDefinesItsExperimentAndItsMaterialsFollowTheStatedProfile`.

### RES-LWE-003 — LWE-1, the reference study

`examples/living_wave_engine/lwe-1.resonant`: a monopole in air, a 50 mm
sphere two radii away, a target region at the paraxial geometric image of the
source. *Engineered:* ten concentric layers sampling the Luneburg profile
n(r) = sqrt(2 - (r/R)^2) at their mid radii, each an idealized lossless
effective fluid (density n² times that of air, the bulk modulus of air),
stated as theoretical. *Reference:* the same sphere of one such material with
the same mass (n² = 7/5). The materials, the design basis of the target and
the model's fidelity are stated in the project.
*Verification:* the same test; `Examples.*`.

### RES-LWE-004 — Comparable runs

Every configuration runs with the same grid, time step, duration, signal,
boundaries and source: the cell size is set from the slowest material of
*any* configuration (a fixed cell size in the solver's settings,
RES-FULLWAVE-019), the simulated time from the travel time plus the signal's
length. `fdtd::comparability` says what differs when two runs may not be
compared. Running a configuration never changes the project. A run is
reproducible bit for bit on the CPU. The frequency of the whole experiment
can be scaled for previews and tests; the scale and the backend that ran are
recorded with every run.
*Verification:* `LivingWaveEngine.BothConfigurationsShareOneGridAreReproducibleAndPassive`.

### RES-LWE-005 — Measurements read from the run

From the solver's per-cell statistics (the largest |p| and the integral of
p² dt of every cell, every time step, at the simulation's resolution,
RES-FULLWAVE-019), its probe recordings and its energy trace:
the peak pressure and where it is (searched in the observation region and
outside the source exclusion, never assumed), its distance from the target;
the target region's largest and mean peak pressure and mean exposure; the
spot's full width at half the peak pressure along the three grid axes
(reported as unbounded when the half level is not reached); the share of the
target plane's exposure inside the target disc, next to the disc's share of
the area; the highest sidelobe of the ring-averaged peak pressure; the
energy's maximum, what is left at the end and its largest rise after the
sources have stopped (zero for a passive system). Fluence and plane energy
are plane-wave estimates and named so. Reflected and transmitted energy are
not separated; the materials are lossless, so nothing is dissipated in them;
this is stated, not filled in. The comparison gives both sets of numbers and
their ratios, with no judgement of which is better.
*Verification:* `TransientMetrics.WidthConcentrationAndSidelobesOfKnownFields`; the baselines of
`LivingWaveEngine.TheBaselinesBehaveAsPhysicsSays` (free field A/r, a sphere of the surrounding medium changes
nothing, a slower sphere delays the wave by its extra travel time).

### RES-LWE-006 — The animated field

The viewport shows a real scalar field on a grid as a ray-marched volume and
as slices (`render::VolumeLayer`), together with the material: the solver's
own material map, cell by cell, as levels of refractive-index contrast, with
its interfaces drawn. A new time step replaces the texture's contents without
reallocating; quantity, colour scale, opacities, cut-away and camera are
uniforms. Signed quantities use a diverging scale around zero, magnitudes a
sequential one. Three quantities are offered and never relabelled: the
instantaneous pressure (the solver's snapshot), the peak pressure of the run,
the exposure. One colour scale serves every configuration and every instant.
Every frame shows one recorded snapshot; snapshots are never blended in time.
The display resolution (every Nth cell of a snapshot) is independent of the
simulation's and is stated on screen.
*Verification:* `LivingWaveEngineUi.BothConfigurationsAreCalculatedShownPlayedAndCompared`.

### RES-LWE-007 — Playback and three kinds of time

Simulated time, playback time and the solver's wall-clock time are kept
apart and shown. Play, pause, restart, step to the next or previous recorded
instant, a time slider and a speed: the speed changes how fast recorded
instants are shown and nothing else. Playback ends on the final state.

The overlay's playback line states the true rate at every moment: the
simulated time one second of playback shows, during a demonstration's
segment as during free play, including any demonstration tempo
(`RESONANT_WAVE_PLAYBACK_SCALE`), and that simulated time stands still while
only the camera moves. A recording advances the presentation by the time
between its captured frames, which is the time the video holds each frame, so
one second of the video is one second of playback and the stated rate is the
video's rate however fast frames are captured; a slow capture gives fewer
distinct frames, not a slower wave (REQ-CHAT-20261129-001, ADR-000250). Each
frame is measured from the previous frame's reading of one running clock, so
the frames' times add up to exactly the wall-clock time since the segment or
playback began, and a segment ends at the first frame after its duration
(REQ-CHAT-20261202-005).
*Verification:* the same test; `LivingWaveEngineUi.ASegmentMovesTheCameraTheSameWayEveryTimeAndCanBeSwitchedOff`;
`LivingWaveEngineUi.ThePlaybackLineStatesTheTrueRateAndARecordingFollowsTheVideoClock`, which takes
frames until the segment reports its end and bounds every frame's playback time by clocks started
before and after the segment, so it holds at any machine load (REQ-CHAT-20261202-005).

### RES-LWE-008 — Material, inside and comparison

The material can be shown alone, more or less transparent, and cut open; a
cross-section through the axis shows field and material in one plane. The
reference and the engineered configuration can be shown side by side at the
same simulated time on one colour scale, the engineered one at its true
place.
*Verification:* the same test.

### RES-LWE-009 — Three modes on the same results

Cinematic (dark, the volume, a minimal overlay), engineering (grid, axes,
source, probes, target region, structure outline with names, the solver's
grid and boundaries, the target's recorded pressure over time) and analytical
(cross-sections, the measured comparison, the pressure recording). A mode
selects display options and never touches a result.
*Verification:* the same test.

### RES-LWE-010 — Camera moves

Poses blend the short way round with an ease-in/ease-out curve, so the camera
rests at the start and the end of a move; a move is a function of playback
time only and gives the same camera every time. The viewer can switch the
moves off and keep the view.
*Verification:* `CameraPath.PosesBlendTheShortWayAndPathsRestAtTheirKeys`; the segment test.

### RES-LWE-011 — Stale results are never shown as current

A result is tied to what it was calculated from (the project with its
configuration applied, and the frequency scale). When the project changes,
the result stays as the last valid one and is marked so in the overlay, the
panel and the report until it is recalculated; undoing the change makes it
current again. Source frequency, source amplitude and target position can be
changed from the panel as undoable edits. A calculation states its plan
before it starts, shows its progress and can be cancelled; the last valid
results are kept.

Calculations run ahead of the presentation: the configuration shown first
(the engineered one) is calculated first, and a demonstration may start them
in the background (`prepare` with `wait: false`) and wait later only for the
configurations a step needs (`await`), so the viewer watches the opening
instead of a progress bar. A step that needs a result that is not ready waits
for it and says so; nothing is shown before it exists. The material display
levels of every configuration use one scale whatever order they finish in.
*Verification:* `LivingWaveEngineUi.AChangedParameterMakesTheResultsStaleAndTheLastValidOnesStay`;
`LivingWaveEngineUi.ADemonstrationCalculatesInTheBackgroundAndAwaitsOnlyWhatItNeeds`.

### RES-LWE-012 — The demonstration

"V. The Living Wave Engine" (`demo-v-living-wave-engine`) is a Demo Studio
profile and sequence: it opens LWE-1, calculates both configurations,
presents the material, the wave's generation, its passage through the lens
and its focus with camera moves keyed to events the run recorded (arrivals at
the probes, the largest pressure at the target), the peak-pressure map, the
side-by-side comparison, the engineering and analytical modes; it checks that
the runs are comparable and passive, exports the report with its checksum and
captures four views. It is started from the Tools menu entry "THE LIVING WAVE
ENGINE" or the panel's button, and from the command line like every
demonstration. Stopping it cancels its calculation.

It is paced for watching (REQ-CHAT-20261129-001): both calculations start in
the background as its first steps open the study and glide over the scene, the
narration runs while the camera and the wave move, its segments last about as
long as their narration, and a narrated recording runs about three minutes. A
segment never plays simulated time backwards unless it says so (`backwards`).
*Verification:* `LivingWaveEngineUi.TheDemonstrationRunsFromTheInterfaceAndRecordsItsReportAndCaptures`,
`LivingWaveEngineUi.StoppingTheDemonstrationCancelsItsCalculation`,
`LivingWaveEngineUi.TheExperimentIsLaunchedFromTheInterfaceAndAProjectWithoutOneSaysSo`.

### RES-LWE-014 — A result cache of the session, and the origin of every result shown

A completed calculation is kept in a cache of the running application, keyed
by everything the result depends on: the project with the configuration
applied (geometry, materials, source, grid and solver settings), the
frequency scale, the requested backend and the application's version and
build. A later calculation of exactly that key, in a repeated demonstration or
after reopening the study, adopts the kept result at once instead of solving
again; any difference in the key calculates anew. At most four results are
kept. Every result states its origin: "computed in this run" (with when, how
long and on which backend) or "loaded from a cached computation of the same
configuration (key ...)", with the time it was originally computed, in the
overlay of every mode, the panel, the report and the steps of a demonstration
(`await` records each configuration's origin in the run manifest). A
demonstration can refuse the cache (`prepare` with `cache: false`). Nothing is
kept on disk.
*Verification:* `LivingWaveEngineUi.ARepeatedCalculationOfTheSameConfigurationIsLoadedFromTheCacheAndSaysSo`.

### RES-LWE-013 — The solver is referenced in three dimensions

The acoustic FDTD solver's three-dimensional scheme with layered materials is
checked against a solution that shares no code with it: the
spherical-harmonic series of a monopole outside a sphere of concentric fluid
layers (three of them, three quarters of a wavelength in radius). At ten
cells per wavelength the steady-state amplitude behind the sphere agrees
within 5 % (1.2 % found; 2.6 % at one wavelength of radius), in front of it
within 3 %.
*Verification:* `FdtdPropagation3D.AMonopoleBehindALayeredSphereMatchesTheExactSeries`;
`docs/verification/REFERENCE_RESULTS.md`.

## Not claimed

Elastic waves, shear, viscous or thermal losses; a manufacturable
microstructure for the layers; measured data; separated reflected and
transmitted energy; isosurfaces; occlusion of the volume by scene objects;
video encoding inside the application; a result cache that outlives the
application; a recording rendered offline, frame by frame, independent of how
fast the machine captures (REQ-CHAT-20261128-041).
