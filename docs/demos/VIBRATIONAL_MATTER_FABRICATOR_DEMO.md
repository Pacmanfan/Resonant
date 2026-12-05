# Demonstration W: The Vibrational Matter Fabricator

**Requirements:** RES-VMF-056..059 (`docs/requirements/matter_fabricator.md`).
**Decision:** ADR-000293 (the Studio and its demonstration). **Request:** REQ-CHAT-20261130-019 (Prompt 40, stage 9).
**Profile:** `demos/profiles/demo-w-vibrational-matter-fabricator.json`; **sequence:**
`demos/sequences/demo-w-vibrational-matter-fabricator.json`; **presenter notes:**
`demos/presenter_notes/demo-w-vibrational-matter-fabricator.md`; **project:** `examples/fabricator/demo-w.resonant`.

Three acts in which vibration and sound arrange matter: sand gathering on the nodal lines of two vibrating steel
plates, the water in a ringing singing bowl moving with its wall at two singing modes, and a disordered cloud of
polystyrene beads carried by a designed ultrasonic field into the corners of a cube, turned, measured and released.
Every result is calculated when the demonstration runs, by the Matter Fabricator Studio's experiments
(`docs/physics/MATTER_FABRICATOR_STUDIO.md`); nothing is placed, drawn by hand or stored with the demonstration.
What each model does not calculate is in the viewport beside its numbers, droplets among them.

Run it: **Demo Studio > W. The Vibrational Matter Fabricator**, or
`resonant --run-demo demo-w-vibrational-matter-fabricator` (add `--demo-video` to record it). Unattended it takes
about two minutes on a 16-thread machine: the five runs start together when the project is open, Act I plays while
the bowl and the assembly calculate, and a step that needs a run that is not finished waits for it.

## The project

`examples/fabricator/demo-w.resonant` holds five Studio experiments and one target design, written through the
automation API by the application's own serializer:

| Experiment | Kind | Settings |
|---|---|---|
| `plate-square` | Chladni plate | 240 mm square steel plate, 1 mm, free edges, clamped at its centre (Chladni's arrangement), driven at its tenth mode at 60 g peak; 4000 grains for 20 s |
| `plate-disc` | Chladni plate | a steel disc 120 mm in radius, 1 mm, free, clamped at its centre, at its eighth mode; the same grains |
| `bowl-second`, `bowl-third` | spouting bowl | the reference bell-bronze bowl with 40 mm of water at its second and third singing modes, at 0.8 of the first nonlinear onset; three drive periods |
| `vma-1` | three-dimensional assembly | VMA-1, the reference study's cube (`examples/fabricator/vma-1.resonant`): two opposed 16 x 16 arrays at 40 kHz 60 mm apart, eight 1 mm expanded polystyrene beads from a disordered cloud into the corners of a cube one wavelength across, turned an eighth of a turn |

## The acts and the numbers of a run

| Act | What is shown | The run's numbers (2026-12-05) |
|---|---|---|
| I | the square plate, its peak acceleration as colour and the sand spread evenly; the sand gathering grain by grain where the plate stays below one g, seen from above; a close-up of the nodal lines | mode 10 at 270 Hz; 81 % of the grains in the nodal band, which is 29 % of the plate |
| I | the disc: another outline, another mode, another pattern - rings about the clamp | mode 8 at 351 Hz; 44 % of the grains in a band that is 2 % of the plate |
| II | the bowl from above its rim: the wall's radial displacement and the water's elevation as two colour maps through three periods of the singing mode; where the wall moves out the water's edge follows it and waves run inwards | singing mode 2: 346 Hz dry, 340 Hz with water, 23.0 um at the rim, 9.13 um at the waterline, waves 1.59 mm long, k A 0.0723 (the linear model's limit is 0.3), 40.1 uW into the waves |
| II | the next singing mode: six lobes on the wall, a finer ripple ring in the water; then where the model stops | singing mode 3: 916 Hz dry, 910 Hz with water, waves 0.82 mm long, k A 0.0862, Faraday onset at 23.8 um at the rim against the drive's 19.1 um; droplets, jets and breaking waves stated as not calculated |
| III | the acoustic workspace and the disordered cloud; the field taking hold and carrying the beads; the lattice; the field changing and the cube turning; the structure measured; the field switched off and the beads falling | 8 of 8 placed within 0.5 mm (largest error 5.88 um) after 290 ms; 8 of 8 after the turn (7.66 um); geometric deviation 2.79 um; the arrangement falls within 5.00 ms of the field's removal: temporary, not bonded |
| - | the closing message over the turned cube: "We have moved from using sound to reveal the hidden geometry of vibration to using sound to manipulate and organize physical matter." | - |

The profile's verification reads six of these numbers from the steps' results and fails the run when one is out
of its range: the square plate's mode (10) and grains in the band (at least 0.6), the bowl's steepness below the
linear model's limit and its third singing mode, and the eight beads placed before and after the turn.

## How it is shown

The `fabricator` action of Demo Studio (`DEMO_SEQUENCE_FORMAT.md`; `src/app/FabricatorPresentationController`)
presents the Studio's runs:

- `prepare` starts the project's runs in one background job, each in its own thread, and ends the step at once;
  each run is available as soon as it has finished. A bowl's dry modes are kept for the session, so the second and
  third singing modes need one eigensolution.
- `show` draws a run through the Studio's controller - its datasets and layers in the one layer stack the viewport
  draws, no second renderer - with a heading, a panel of the run's own quantities, the simulated time with its
  program phase, the model and what it does not calculate, and a colour bar for each colour map.
- `play` plays a part of the run's span (between times or program phases) over a stated time of playback with an
  eased camera move; when a video is recorded it follows the recording's frames.
- A camera is placed by its angles, its distance or a zoom of the run's framing, and where its target appears in
  the viewport (`at`), so that the subject stays clear of the panels; `hide` takes layers out of a close-up (the
  force glyphs and the arrays while the lattice is shown).

Every colour map keeps one range over its run, so a colour means the same value at every time, and the colour bar
states what every frame shows.

## Found and fixed while building it

Looking at the captures of each act (RES-VMF-059) found what the tests had not:

- the water's surface was resampled on a 2 mm grid, which lost its 0.8-1.6 mm waves: it is now drawn on rings a
  sixth of a wavelength apart where the waves are;
- the bowl's layers were translucent, and a translucent layer does not write depth, so the wall below the
  waterline was drawn over the water: both are opaque;
- the renderer ranges an automatic colour scale frame by frame, so the colours changed meaning over time (the field
  that had been switched off was drawn in mid-scale colour): the Studio's colour maps keep the run's range;
- a zoom in a `play` was taken from the current camera and compounded; it is relative to the run's framing.

## Limitations

- The plate's grains are a reduced hop-diffusion model (no collisions between grains, no air streaming); the plate
  is drawn flat.
- The water is a linear reduced model: droplets, jets, breaking waves and the Faraday pattern above its onset are
  not calculated and not drawn; the wall and the water move as colour, not as a deformation.
- The assembly's sources are ideal point sources; acoustic streaming and forces between beads are not calculated;
  nothing consolidates the arrangement.

## Tests

`tests/app/test_matter_fabricator_demo.cpp` (`FabricatorDemo.*`: the action on the Studio example, its refusals,
and Demo W's three acts with every panel number equal to its run's); `tests/core/test_matter_fabricator.cpp`
(`MatterFabricator.TheBowlShowsTheComputedWaterSurface`: the wall's motion, the water's rings and the shared dry
modes); `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults/demo_w_vibrational_matter_fabricator`.
