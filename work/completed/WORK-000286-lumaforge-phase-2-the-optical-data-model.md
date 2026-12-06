# WORK-000286: LumaForge phase 2: the optical data model and forward simulation

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-lumaforge-phase-2-the-optical--req-chat-20261206-014.md
**Requirements:** RES-LUMA-010, RES-LUMA-011, RES-LUMA-012, RES-LUMA-017, RES-LUMA-018
**Decision:** ADR-000337
**Evidence:** VER-000290
**Test-Suites:** lumaforge, core, layering
**Test-Run:** 20261206T150206-2210263

## Scope

Phase 2 of LumaForge (the prompt's section 23, Phase 2; plan in
`docs/architecture/LUMAFORGE_ARCHITECTURE.md` §9): the optical assembly and its components,
the light presets as the shared engine's sources, materials from the engine's catalogue, the
projection geometry, the project's optical scene, the forward simulation through the shared
engine as a background job, the irradiance view and the 3D view of the setup and the rays.
LumaForge traces nothing itself: every simulated result is the engine's `trace()`.

Decisions made without asking (the owner's standing instruction not to block on questions):
- Each light preset is one engine source with documented parameters; sunlight, the laser and
  ambient light are limited to the optic's aperture (an opaque holder); the flashlight's and
  the LED's light that misses the optic is traced too.
- Ambient light is a Lambertian emitter over the aperture, which on the optic equals a uniform
  sky of the stated irradiance.
- Distances are measured from the optic's centre; the image's and the optic's heights follow
  the target's proportions; the screen records 1.5 times the image in each direction.
- Until a design exists the optic is an unshaped blank (a flat plate, or a flat mirror at 45°
  for a reflective projection), and the result says so.
- A reflective projection needs a metal, a refractive one a transparent material; a custom 3D
  projection surface is refused with its reason until mesh import (phase 7).
- A run is recorded with the engine's summary and ledger and a SHA-256 of the scene (thread
  count excluded); a different hash marks it as from an earlier setup. Only the newest run
  keeps its irradiance and ray files; older runs keep their records.
- The engine's `OpticalSource::emit` member collides with Qt's `emit` macro. The engine's file
  belongs to the lead, so LumaForge reads the engine through `lumaforge/model/OpticsEngine.h`,
  which sets the macro aside (push/pop) while the engine's headers are read.
- The 3D view draws through `src/render`; without OpenGL it shows its reason instead.
- CMake: `lumaforge`, `resonant_lumaforge_tests` and `resonant_core_tests` were built with
  CMake (`build/cmake-debug`, Ninja, Debug), as WORK-000284 said phase 2 would, and run: the
  40 LumaForge tests under Xvfb and the 5 `OpticalAssembly` tests passed. That build's Qt
  assertions found a real defect the qmake build did not show: the 3D view's slot could be
  reached by its OpenGL context's `aboutToBeDestroyed` after the view's destructor had run; the
  destructor now disconnects it first.

## Implementation

- `src/core/optics/OpticalAssembly.{h,cpp}` (new; the engine's existing files are unchanged):
  `AssemblyFace`, `AssemblyComponent` (plate, lens, mirror, absorber; material, pose, outline,
  flat or height-field faces), `OpticalAssembly` (validation with reasons, JSON, `addTo` the
  engine's scene as its element descriptions).
- `src/lumaforge/model/OpticsEngine.h`: the engine's headers, read with Qt's `emit` macro set
  aside.
- `src/lumaforge/model/SourcePresets.{h,cpp}`: the six presets, their parameters (SI units,
  ranges, help, assumptions), checking, and `buildSource` over the optic's aperture.
- `src/lumaforge/model/LumaScene.{h,cpp}`: the optic's geometry, the blank assembly, the
  projection surface (flat, curved, reflective), `buildScene` (fidelity, rays, seed,
  resolution) and the configuration hash.
- `src/lumaforge/model/SimulationRecord.{h,cpp}`: preparing and recording a run in the
  project (history entry, `results/<id>/irradiance.f64` and `paths.json`), finding runs,
  whether a run is current, the screen image, the recorded paths, the plain summary.
- `src/lumaforge/model/LumaForgeService.{h,cpp}`: `light.presets`, `scene.get`,
  `assembly.get|set|reset`, `simulation.run|list|get|irradiance`; checked light parameters
  and advanced geometry in `workflow.update`.
- `src/lumaforge/app/LumaProjectController.{h,cpp}`: the simulation as the engine's
  `OpticsTraceJob` on a `JobManager` thread (progress, cancel, record on success).
- `src/lumaforge/app/IrradianceView.{h,cpp}`: the simulated projection, as seen or as a
  heatmap with its W/m² scale, the intended image's outline and the earlier-setup banner.
- `src/lumaforge/app/OpticalSceneView.{h,cpp}`, `SceneWindow.{h,cpp}`,
  `forms/SceneWindow.ui`: the 3D setup (light, optic, surface, recorded rays coloured by
  wavelength) and its details.
- `src/lumaforge/app/StagePages.{h,cpp}` and the stage forms: the light's parameters and the
  custom source (step 2), the curved surface's radius (step 3), the optic's width and
  thickness (step 4), Simulate / Cancel / progress / result / 3D (step 5).
- `src/lumaforge/app/DesignWorkspace.{h,cpp}`, `forms/DesignWorkspace.ui`: the Simulation tab
  beside the target, a scrolling preview panel.
- `src/lumaforge/app/LumaMainWindow.{h,cpp}`, `forms/LumaMainWindow.ui`: the Design menu
  (Simulate the Light Ctrl+R, Cancel, Optical Setup in 3D Ctrl+3).

## Tests

- `tests/core/test_optical_assembly.cpp` (suite `OpticalAssembly`, core unit group): JSON
  round trip; refusals with reasons; compilation into the engine's boundaries; a flat PMMA and
  N-BK7 plate's transmission against Fresnel's multiple-reflection sum within 2e-5, the
  reflected part plus the truncated third internal reflection, and ledger closure; a 45°
  aluminium mirror's reflected power on the side screen against Fresnel within 1e-6.
- `tests/lumaforge/test_lumaforge_optics.cpp` (model group): `LumaSources` (each preset's
  engine source and power), `LumaScene` (the blank, the screen, reflective/curved/custom
  surfaces built or refused), `LumaSimulation` (sunlight through the blank lands as a 100 mm
  patch at 1000·(1-R)/(1+R) W/m²; runs kept, marked stale and files released; the service's
  simulation operations).
- `tests/lumaforge/test_lumaforge_simulation_gui.cpp` (gui group, `LumaForgeSimulationGui`):
  step 5 simulates and the Simulation tab shows the trace (as seen and heatmap); cancelling;
  the advanced light and optic settings; the 3D window draws the scene and the rays (or states
  why it cannot).
- `scripts/test_manifest.json`: the new cases in the lumaforge model and gui groups.

## Regression impact and documentation

- The engine's existing files and the RESONANT application are unchanged; `OpticalAssembly`
  is a new, separate file. `tools/check_layering.py` passes.
- Documentation: `docs/lumaforge/{README,GETTING_STARTED,GUIDED_WORKFLOW,CAPABILITIES,API,
  PROJECT_FORMAT}.md`, `docs/requirements/lumaforge.md` (RES-LUMA-010/011/012/017/018
  delivered notes), `docs/architecture/LUMAFORGE_ARCHITECTURE.md` (phase 2 as delivered),
  `IMPLEMENTATION_STATUS.md` (a phase 2 row).

## Traceability

REQ-CHAT-20261206-014 -> RES-LUMA-010, RES-LUMA-011, RES-LUMA-012, RES-LUMA-017, RES-LUMA-018 -> WORK-000286 -> evidence (pending)

## Transitions

- 2026-12-06T19:29:14.938604+00:00 created in active by agent-dev-20261206131719-ff86ad
- 2026-12-06T20:19:13.127465+00:00 active -> completed by agent-dev-20261206131719-ff86ad
