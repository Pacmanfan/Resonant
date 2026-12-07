# WORK-000306: LumaForge Prompt 2 phase 5: multi-condition and broadband design

**Test-Run:** 20261207T045312-2040335

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-lumaforge-prompt-2-phase-5-mul-req-chat-20261206-026.md
**Requirements:** RES-WOPT-011, RES-WOPT-012, RES-WOPT-013, RES-WOPT-009, RES-LUMA-029, RES-LUMA-034, RES-LUMA-035, RES-LUMA-027, RES-LUMA-037, RES-LUMA-038, RES-LUMA-026, RES-LUMA-030, RES-LUMA-036
**Decision:** ADR-000338
**Evidence:** VER-000313
**Test-Suites:** core, lumaforge, layering

## Scope

LumaForge Prompt 2 phase 5 (the prompt's Phase 5, sections 9, 10, 15 and 29.5): designs for
several conditions, broadband and partially coherent light, colour from structure, the hybrid
ray-wave coordinator and the Hybrid Optical Assembly, and demonstrations G (Two Images, One
Surface) and I (Structural Color).

Decisions (within ADR-000338; no new ADR):
- Several conditions are a new engine file, `optics/WaveConditions`, beside `WaveDesign` (this
  track's own phase 3 file). It holds one design phase shared by two to four conditions (angle,
  wavelength through the relief's optical path, plane). The design is a joint iterative Fourier
  transform (when every condition sees the same phase) and a joint L-BFGS whose gradient sums
  each condition's adjoint. The fast model is shared through the internal header
  `optics/WaveFastModel.h`, extracted from `WaveDesign.cpp` without changing its behaviour
  (`initialDesignPhase` is now public).
- Every figure of a multi-condition design comes from an independent propagation of the one
  element under each condition (`reconstructHologram`). Each condition is also designed alone,
  so the compromise is measured, not asserted. Each output is correlated with every target, so
  "told apart" is a number.
- Polarization is stated as not a condition a scalar thin element can tell apart; it is not
  offered. LumaForge offers two conditions (the engine takes up to four). Three conditions would
  need a target layout the designer's picture controls do not have.
- The two-images default is a heart and a star on 64 cells over 1 mm, 8 levels, 1.2° between
  the lights. Speckle limits the correlation on 64 cells to about 0.8 (lone designs: 0.85 to
  0.9). A continuous phase gave no real gain, so the default stays 8 levels and the acceptance
  thresholds are 0.7 (demo) and 0.75 (tests), with the reason stated. Larger grids raise the
  correlation but make the demonstration slow.
- Broadband and partially coherent light is a new engine file, `optics/BroadbandWave`: mutually
  incoherent plane waves over the spectrum's quantiles and the source's disc (centre and rings),
  each propagated coherently, their irradiances summed. It also states the coherence length
  λ̄²/Δλ and width 0.16 λ̄/ρ. Nothing else is claimed: the sum carries no phase.
- Colour from structure is a new engine file, `optics/StructuralColour`. A grating's orders are
  integrated over the source's and viewer's cones (discs in direction cosines), with the scalar
  efficiencies, the coating's Fresnel reflectance, the illuminant and CIE 1931. The pigment beside
  it is a Lambertian reflector with the structure's response, so it is constant with the angle.
  The thin film is in LumaForge's `ColourDesign` through `electromagnetics/ObliqueLayers` (the
  optics domain may not include electromagnetics; the LumaForge model may). It is free-standing
  only: a film on a substrate needs a substrate half-space, which that solution does not take
  (recorded as an engine need).
- The hybrid coordinator is a new engine file, `optics/HybridOptics`. The engine's tracer cannot
  start from given rays, so coupling 1 turns collimated light meeting a flat diffractive face
  into new collimated engine sources, one per order and wavelength, traced by the engine's tracer
  through the rest of the scene (`traceBeyondFace`). Light that is not collimated is refused.
  Coupling 2 carries a Gaussian by ABCD to the element and propagates it through ideal thin lenses
  after it. A lens the grid cannot sample (k · reach · dx / |f| > π) is refused. Coupling 2
  returns rays read off the field's local spatial frequencies, leaving out samples across speckle
  or singularities and counting them.
- LumaForge's Hybrid Optical Assembly (`HybridBench`, a project of kind `hybrid`) is one plate
  (a linear grating) plus converging lenses on one axis. The ray route uses the engine's real
  thick lenses; the wave route uses ideal thin lenses. For a laser both run and their spots are
  compared, and every spot is compared with the paraxial grating equation. Two plates, a lens
  before the plate on the ray route and a point source are refused with the reason (the tracer
  starting from given rays). The assembly has its own page, `HybridWorkspace`, not the nine
  steps: an assembly is configured, not designed from a goal.
- The Playground's hybrid optics sends a linear or blazed grating through the hybrid bench (any
  light) and any other structure through coupling 2 (a laser along the axis). Partially coherent
  light in the Playground uses `BroadbandWave` (5 wavelengths in the preview, 9 in full; the
  source's disc as one ring), resampled onto the coherent screen grid and shown in colour.
- The capability matrix marks coherence effects, structural colour and hybrid optics as
  modelled, each with its scope. The hologram's multi-plane algorithm stays listed as not
  available, now pointing to the two-images goal.
- Screens of the hybrid bench are shown on a logarithmic scale over three decades (stated), so
  the weak orders show beside the strong ones; a profile across the screen and, in broadband
  light, a colour strip (each 20 nm band through CIE 1931) are added.

## Implementation

- Engine (`src/core/optics`, new files): `WaveConditions.{h,cpp}`, `BroadbandWave.{h,cpp}`,
  `StructuralColour.{h,cpp}`, `HybridOptics.{h,cpp}`, `WaveFastModel.h`. Changed (this track's
  own): `WaveDesign.{h,cpp}` (the fast model extracted, `initialDesignPhase` public),
  `WaveSources.h` and `Hologram.{h,cpp}` (comments and the multi-plane reason). No file of the
  engine's owner is changed.
- LumaForge model: `ConditionDesign.{h,cpp}` (the two-images goal), `ColourDesign.{h,cpp}` (the
  structural-colour goal and the thin film), `HybridBench.{h,cpp}` (the assembly and its
  simulation), `DiffractiveDesign` (the goals' fields and dispatch), `DemoStudio` (G and I),
  `Playground` (hybrid and partial coherence), `DiffractiveOperations` and `LumaForgeService`
  (`hybrid.*`, `colour.*`, `wave.coherence`, `project.new {kind: hybrid}`, two-images design),
  `LumaProject` (the hybrid kind), `CapabilityMatrix`, `PropagationModels`.
- LumaForge app: `HybridWorkspace` (new page and `.ui` form); `DiffractiveWorkspace` (the
  two-images and colour conditions in its `.ui` form); `PlaygroundWindow` (hybrid optics,
  partially coherent light, the light and the source size); `LumaMainWindow`, `HomeScreen`,
  `LumaProjectController` (the Hybrid Optical Assembly choice, File > New Hybrid Optical
  Assembly, its page and status).
- Demonstrations: `examples/lumaforge-demos/two-images-one-surface/demo.json` and
  `structural-color/demo.json` with their parameters, criteria and limitations.

## Tests

- Core (`tests/core`): `test_wave_conditions.cpp` (WaveConditions.*), `test_broadband_wave.cpp`
  (BroadbandWave.*), `test_structural_colour.cpp` (StructuralColour.*), `test_hybrid_optics.cpp`
  (HybridOptics.*, including a lens after the element).
- LumaForge: `test_lumaforge_conditions.cpp` (LumaDiffractive.*: two angles, two wavelengths and
  two planes, the refusals with the range, a grating's and a film's colour, a surface of patches,
  the hybrid assembly on both routes). `test_lumaforge_diffractive.cpp` (the goals, the
  Playground's hybrid and partial light, the service operations).
  `test_lumaforge_demos.cpp` (G and I with their criteria), `test_lumaforge_demos_gui.cpp`,
  `test_lumaforge_launch.cpp` (all nine available). `test_lumaforge_diffractive_gui.cpp` (the
  home screen's hybrid choice, the Playground's hybrid and white-LED benches, and a new test
  through the two-images and colour conditions and the Hybrid Optical Assembly page).
  `test_lumaforge_model.cpp` (the capability matrix).

## Regression impact and documentation

- `WaveDesign`'s fast model moved into a shared header without changing its results: the phase 3
  and 4 tests (WaveDesign.*, WaveHolograms.*, the H, D and E demonstrations) cover it.
- The home screen, the goal list and the Playground no longer show phase 5 as "arrives with";
  the GUI tests' expectations were updated with them.
- Documentation: `docs/optics/WAVE_OPTICS.md` (several conditions, broadband and partially
  coherent light, colour from structure, hybrid optics, validation, limitations),
  `docs/lumaforge/HYBRID.md` (new), `DIFFRACTIVE_DESIGNER.md`, `DEMO_STUDIO.md`, `PLAYGROUND.md`,
  `CAPABILITIES.md`, `API.md`, `PROJECT_FORMAT.md`, `ADVANCED.md`, `SCIENCE.md`, `README.md`;
  `docs/requirements/wave_optics.md` and `lumaforge.md` (delivered notes),
  `docs/requirements/requirements.txt` (the wave-optics row),
  `docs/architecture/LUMAFORGE_OPTICAL_ENGINEERING.md` (§4.7, §4.8, §7.2 as built; §10.2 needs).
  `docs/README.md` is held by another request (REQ-CHAT-20261206-010) and already lists
  wave_optics.md; it is not changed.
- Needs from the engine (unchanged by this phase, recorded in §10.2): the tracer starting from
  given rays (for a point source, a lens before the plate and two plates), and a thin film on a
  substrate in the layered-media solution.

## Traceability

REQ-CHAT-20261206-026 -> RES-WOPT-011, RES-WOPT-012, RES-WOPT-013, RES-WOPT-009, RES-LUMA-029, RES-LUMA-034, RES-LUMA-035, RES-LUMA-027, RES-LUMA-037, RES-LUMA-038, RES-LUMA-026, RES-LUMA-030, RES-LUMA-036 -> WORK-000306 -> evidence (pending)

## Transitions

- 2026-12-07T08:15:20.066149+00:00 created in active by agent-dev-20261206131719-ff86ad
- 2026-12-07T10:06:40.980633+00:00 active -> completed by agent-dev-20261206131719-ff86ad
