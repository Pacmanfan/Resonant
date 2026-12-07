# WORK-000305: LumaForge Prompt 2 phase 4: holography and image reconstruction

**Test-Run:** 20261207T031018-1674610

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-lumaforge-prompt-2-phase-4-hol-req-chat-20261206-025.md
**Requirements:** RES-WOPT-010, RES-LUMA-028, RES-LUMA-034, RES-LUMA-027, RES-LUMA-037, RES-LUMA-038
**Decision:** ADR-000338
**Evidence:** VER-000310
**Test-Suites:** core, lumaforge, layering

## Scope

LumaForge Prompt 2 phase 4 (the prompt's Phase 4, sections 8 and 29.4): computer-generated
holograms in the shared engine, the hologram designer in LumaForge, and demonstrations D (Hidden
Message) and E (Holographic Portrait).

Decisions (within ADR-000338; no new ADR):
- The hologram is the inverse-design problem of `optics/WaveDesign` with a picture as its target
  (`optics/Hologram`, a new engine file). There is no separate hologram target or specification
  type: the problem is `WaveDesignProblem`, the encoding and settings `HologramSettings`. No
  file of the engine's owner is changed; `WaveDesign` and `DiffractiveStructure` are this
  track's own phase 2 and 3 files.
- Encodings: phase (an algorithm of `WaveDesign`: Gerchberg-Saxton, the validated one; the
  adjoint gradient; both), complex and amplitude (the `direct` algorithm: the picture's
  amplitude with a seeded random phase carried back once, divided by the incident light, scaled
  so that 99 % of the incident power meets |t| ≤ 1). Hybrid input-output and multi-plane
  optimization are listed by `hologramAlgorithms()` as not available. Multi-plane names the
  request that brings it (REQ-CHAT-20261206-026); hybrid input-output is left for a later
  increment of the holography subsystem.
- A hologram starts by default from a smooth quadratic phase that spreads the light over the
  picture, not a random one. The iterations keep the phase smooth: less speckle, no phase
  vortices, and pixels the engine's sampling check accepts. A random start was refused off axis
  because 2.6 % of the light reached the Nyquist angle. A random start (the classic diffuse
  hologram) stays a choice.
- An absorbing element (complex, amplitude) is judged against the light that meets it, not the
  light it passes. The energy ledger gains `absorbed`: incident = absorbed + window + beyond +
  unaccounted. Before, a complex hologram's efficiency was quoted against the transmitted
  power, about four times too high.
- An amplitude hologram's picture must clear its twin and the halo about the axis (as wide as
  twice the picture). The bounding box is checked in cells; the picture goes into one quadrant,
  at least its own width and height from the axes. The workspace moves a picture to 0.14 × 0.14
  at (0.24, 0.24) of the window when the type becomes amplitude.
- The picture's size and centre are shares of the reconstruction window (λf/dx or λz/dx). They
  stay valid when the light, the lens or the distance change. An image file is read into the
  design as a `values` picture (grey levels, 4 decimals, at most 160 pixels a side), so a project
  does not depend on the file.
- The built-in portrait (and the moon) are drawn procedurally from fixed numbers, 2 × 2
  supersampled: nothing third-party is shipped and the picture is the same everywhere.
- The Fresnel geometry's distance bound. Found while testing the workspace: an off-axis message
  on 64 cells at 1.2 m passed the old bound (N dx²/λ = 0.89 m), was designed, and was
  reconstructed with a correlation of −0.16. The element's cells must carry the light's local
  spatial frequencies, from the Fresnel chirp at the element's edge to the picture's far side:
  z ≥ 2 dx ξ / (λ (1 − 2x/W)) per axis, with ξ and x the half-widths holding all but 10⁻³ of the
  incident and target power. `validateWaveDesignProblem` now refuses nearer distances, naming
  the bound; the diffractive design checks the same from the picture's rectangle and the beam.
  Beyond the bound, the same message at 2.3 m reaches a correlation of 0.93.
- A Fresnel hologram's preview uses all its cells: coarser cells would need a longer distance.
  When the plane becomes Fresnel in the workspace, the distance moves to the nearest allowed
  (`hologramNearestDistance`), rounded up to 10 cm, so the choice is never refused outright.
- The independent validation tries 9 samples a pixel after 3, 5 and 7 (within the existing
  4096-sample cap). Light near the cells' own Nyquist frequency leaves a sidelobe of about
  sinc²(U/2) at the grid's: a wide word on 64 cells at 2.3 to 3 m was refused at 1.0 to 1.1 % with
  7 samples and is reconstructed with 9 (correlation 0.92 to 0.93).
- The feasibility of a phase hologram tries pixels of 7, 5 then 3 samples, continuing on a
  Nyquist or a paraxial refusal: a Fresnel hologram's 7 × 7 pixels fail the paraxial check.
- On 256 cells over 6 mm a Fresnel hologram's pixels fail the paraxial check at every distance.
  The design's refusal names the lens plane; demonstration E's cells say so.
- Complex and amplitude holograms are masks or modulators (`phase-map` with `amplitudeMap`).
  Their relief, feasibility and geometry are refused with that reason until the fabrication
  phase (REQ-CHAT-20261206-027).
- The image goal is a phase-only Fourier hologram. The hologram goal adds the type and the
  plane. A hologram project (kind `hologram`) opens the same diffractive workspace at the
  conditions.
- Demonstration D measures the message's scale and shift from the centroid of the light above a
  quarter of the peak, above the axis. The plain centroid was biased by the scattered light and
  the undiffracted spot: 6.6 % scale error, against 0.3 % now.

## Implementation

- `src/core/optics/Hologram.{h,cpp}` (new): `HologramEncoding`, `HologramPicture`,
  `HologramPlacement`, `hologramTarget`, `hologramAlgorithms`, `HologramSettings`,
  `designHologram` (phase, complex, amplitude), `HologramCondition` and `reconstructHologram`
  (another wavelength, distance, depth and incidence; the incident power from the lit pixels),
  `hologramSensitivity`.
- `src/core/optics/WaveDesign.{h,cpp}`: `absorbed` in `WaveEnergyLedger`; `unaccounted` is
  transmitted − window − beyond; the Fresnel validation honours `acceptUnreliable`; the Fresnel
  geometry's spatial-frequency bound in `validateWaveDesignProblem`; 9 samples a pixel as the
  validation's last choice.
- `src/core/optics/DiffractiveStructure.{h,cpp}`: `amplitudeMap` on the `phase-map` primitive
  (JSON `phaseMap.amplitude`, validated); `structureHeights` refuses a phase map with amplitudes.
- `src/lumaforge/model/HologramPictures.{h,cpp}` (new): the six built-in pictures,
  `hologramPicture` (built-in, text, image, SVG, shapes, values), `pictureFromImageFile`,
  `pictureDescription`.
- `src/lumaforge/model/DiffractiveDesign.{h,cpp}`:
  - the image and hologram goals; `DiffractiveHologram` (picture, size, centre, encoding,
    plane, distance, initial phase, seed) with its JSON and validation, the Fresnel bound
    included;
  - `defaultHologramDesign`, `hologramWindow`, `hologramNearestDistance`, `hologramKey`,
    `hologramDesigned`,
    `hologramProblem`, `hologramSettings`, `designHologramElement`, `outputPlaneView`;
  - the hologram figure: the metrics, the energy with what is absorbed, the views (picture,
    phase, relief or amplitude, reconstruction, error, convergence, energy, sensitivities to the
    wavelength, distance and depth), results and limitations;
  - feasibility: masks refused, the pixel fallback continuing on a paraxial refusal.
- `src/lumaforge/model/DemoStudio.cpp`, `examples/lumaforge-demos/hidden-message` and
  `holographic-portrait`: demonstrations D and E computed with their criteria, values,
  limitations and feasibility; string and file parameters.
- `src/lumaforge/model/DiffractiveOperations.cpp`, `LumaForgeService.cpp`: `hologram.algorithms`,
  `hologram.picture` (files access), `project.new {kind: "hologram"}`, `diffractive.design` and
  `diffractive.set` for holograms.
- `src/lumaforge/model/CapabilityMatrix.cpp`, `PropagationModels.cpp`, `LumaProject.h`:
  holograms named; the coherence row says the wave optics is fully coherent (speckle computed).
- `src/lumaforge/app/DiffractiveWorkspace.{h,cpp}`, `forms/DiffractiveWorkspace.ui`: the picture
  (text, built-in, an image file through `setPictureFile`), its size and centre, the type, the
  plane and the distance in the conditions, the starting phase under the advanced conditions;
  each goal's own controls; the hologram designed when calculated, not when a condition changes.
- `src/lumaforge/app/HomeScreen.{h,cpp}`, `forms/HomeScreen.ui`, `LumaMainWindow.cpp`,
  `forms/LumaMainWindow.ui`, `LumaProjectController.{h,cpp}`: the Computer-Generated Hologram
  choice enabled, `File > New Computer-Generated Hologram`, `diffractiveKind()` routing hologram
  projects to the diffractive workspace at the conditions.
- `src/lumaforge/app/DemoStudioWindow.cpp`: text parameters (a line edit), file parameters (a
  **Choose...** button), and readable names for the new choices.

## Tests

- `tests/core/test_wave_holograms.cpp` (new, `WaveHolograms`, 8 cases):
  - the picture's cell means on the output grid, and the refusals;
  - Gerchberg-Saxton from a random phase: a word with correlation > 0.9 and efficiency > 0.8;
  - the reconstruction computed from the element: recomputed identically, and no picture from a
    flat element or another problem's element;
  - each encoding's energy (absorbed + window + beyond = incident), the amplitude hologram's twin
    and efficiency below 1/16;
  - the sensitivities against λ/λ_d, |⟨e^{isφ}⟩|², f sin θ and the design depth;
  - a Fresnel hologram at 1 m, sharpest there; one too near refused; an off-axis picture refused
    nearer than the spatial-frequency bound and reconstructed beyond it;
  - reproducibility; the algorithms' list.
- `tests/lumaforge/test_lumaforge_diffractive.cpp`: `TheHologramsPicturesAreDrawnAndReadIntoTheDesign`,
  `AHologramReconstructsItsPictureAndIsKept` (the kept design, a round trip, feasibility of a
  phase hologram, the complex and amplitude masks refused as reliefs, the Fresnel bound and a
  Fresnel message reconstructed, refusals); the goals of phase 4 available; the service test
  extended with a hologram project, `hologram.algorithms`, `hologram.picture` and
  `diffractive.design`.
- `tests/lumaforge/test_lumaforge_demos.cpp`: `HiddenMessageShowsItsMessageOnlyUnderItsConditions`
  (the defaults; a star at 700 nm and −0.15°; text and file refusals),
  `HolographicPortraitIsReconstructedFromItsPhase` (the portrait at 1 m, its reconstruction not
  the picture; the moon from a file in a lens plane; refusals); the catalogue with D and E
  computed.
- `tests/lumaforge/test_lumaforge_diffractive_gui.cpp`: `AHologramDrawsAPictureThroughTheSteps`
  (the home screen's hologram, a text message designed and kept, the Fresnel plane refused too
  near and computed farther, the amplitude mask moved into a quadrant, a picture file); the home
  screen test updated.
- `tests/lumaforge/test_lumaforge_demos_gui.cpp`: demonstration D's text and file parameters and
  a run from the window.
- `tests/lumaforge/test_lumaforge_launch.cpp`: the later-phase demonstration that `--run-demo`
  refuses is now G (E is computed).
- t2 run 20261207T025317-1613272: FAIL (one case: the launch test still expected E to be of a
  later phase); fixed above.
- t2 run 20261207T031018-1674610: PASS (lumaforge model 74, diffractive 15, demos 14, gui 40,
  examples 8; core/unit, app/gui and app/gui-demos cached from the first run, where they passed:
  core/unit 2242 cases, app/gui 333, app/gui-demos 54; the audits and layering rules).
- The new cases fall in the registered groups (`core/unit`, `LumaDiffractive/*`,
  `LumaDemoStudio/*`, `LumaForgeDiffractiveGui/*`, `LumaForgeDemoStudioGui/*`):
  `scripts/test_manifest.json` is unchanged.

## Regression impact and documentation

- The energy ledger's `unaccounted` is now transmitted − window − beyond (it was incident −
  window − beyond, identical for a phase-only element). The beam shaper and demonstrations F and
  H are phase-only and unchanged.
- The Fresnel geometry's new bound refuses problems the old one accepted: those whose design
  aliased. The beam shaper's Fresnel test (a Gaussian beam, a centred ring) is within it.
- Documentation: `docs/optics/WAVE_OPTICS.md` (the geometry's bound, Holograms, validation rows,
  limitations), `docs/lumaforge/DEMO_STUDIO.md` (D, E), `DIFFRACTIVE_DESIGNER.md`, `API.md`,
  `PROJECT_FORMAT.md`, `CAPABILITIES.md`, `README.md`,
  `docs/architecture/LUMAFORGE_OPTICAL_ENGINEERING.md` (§4.6 as delivered, §8, §9.1, §10.1),
  `docs/requirements/wave_optics.md` and `lumaforge.md` (delivered notes), `docs/README.md`.

## Traceability

REQ-CHAT-20261206-025 -> RES-WOPT-010, RES-LUMA-028, RES-LUMA-034, RES-LUMA-027, RES-LUMA-037, RES-LUMA-038 -> WORK-000305 -> evidence (pending)

## Transitions

- 2026-12-07T06:36:31.927752+00:00 created in active by agent-dev-20261206131719-ff86ad
- 2026-12-07T08:13:44.865934+00:00 active -> completed by agent-dev-20261206131719-ff86ad
