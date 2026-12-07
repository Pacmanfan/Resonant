# WORK-000290: LumaForge phase 4: inverse optical design, validation and analysis

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-lumaforge-phase-4-inverse-opti-req-chat-20261206-016.md
**Requirements:** RES-LUMA-012, RES-LUMA-013, RES-LUMA-014, RES-LUMA-011, RES-LUMA-006
**Decision:** ADR-000337
**Evidence:** VER-000297
**Test-Suites:** lumaforge, core, layering
**Test-Run:** 20261206T181056-2892248

## Scope

LumaForge phase 4 (the prompt's Phase 4, Stage 5, sections 5.2, 8, 15 and 16): the inverse
optical design of the single shaped surface (a refractive plate's exit face in parallel light,
or a mirror), with the feasibility check before it, the objectives, progress with preliminary
results, an independent forward validation, the quantitative analysis with tolerance traces,
suggestions and refinement, in the model, the service and the window. Multi-condition and
broadband design, curved surfaces and two-surface optics are phase 7 (REQ-CHAT-20261206-019).

## Implementation

- `src/core/optics/IrradianceQuality.{h,cpp}` (new, shared engine, no existing engine file
  changed): edge sharpness and width, coverage, uniformity, centroid displacement, spread and
  regional errors of an irradiance against its target; the measures `ImageMetrics` lacks.
- `src/lumaforge/model/DesignFeasibility.{h,cpp}` (new): blockers and warnings with reasons and
  fixes (target, architecture, surface, material, light, bends against 90° − asin(1/n) or 45°,
  slope, target limits); the bends and the steepest slope.
- `src/lumaforge/model/LumaDesign.{h,cpp}` (new): `DesignTask` stated from the project; the
  `DesignMethod` interface and `TransportDesignMethod` on the engine's round API
  (`prepareDesign`, `designRound`, `correctDistribution`, `designScore`, merged from master with
  REQ-004), reporting each round (`DesignRoundPreview`); goals and advanced objectives;
  `calculateDesign` (solve, independent validation in the project's own scene with other rays
  at 1.5 × the image's cells, analysis, tolerance traces), `recordDesign` (refused when the
  design input hash changed; the assembly, the validation as a simulation, the entry and its
  grids), `designImages`, `designCurrent`, `describeDesign`.
- `src/lumaforge/model/LumaAnalysis.{h,cpp}` (new): the measures with ratings and meanings, the
  verdict (similarity, structure, light), the tolerance traces, suggestions and limitations.
- `LumaForgeService`: `design.feasibility`, `design.methods`, `design.run`, `design.list`,
  `design.get`, `design.images`, `design.report`; `LumaScene` validates the objectives;
  `SimulationRecord` records the run's resolution; `DesignWorkflow` completes step 5 with a
  current validated design; `CapabilityMatrix` reports design calculation; `ChoiceCatalog`
  states each quality's design rounds; `OpticsEngine.h` includes `CausticDesign.h`.
- App: `LumaProjectController` (the design job, progress, stage, time to go, cancel, the
  rounds queued to the window thread); `CalculateStagePage` and its form (Before calculating
  with fix buttons, Calculate, Refine, Cancel, the result card, Advanced method and objectives);
  `ComparisonView` (new: target, simulated, difference, relief; preliminary rounds);
  `DesignWorkspace` (the Comparison tab).

Decisions (recorded in `docs/architecture/LUMAFORGE_ARCHITECTURE.md`, "Phase 4 as delivered"):
- The solver loop runs on the engine's round API instead of `runDesign` so each round's surface
  and trace are shown while it runs; LumaForge adds no physics.
- The designed face is the plate's back (exit) face in the engine's frame; a test simulates the
  recorded project afresh and finds the image.
- Refractive designs need parallel light (the engine's assumption); feasibility refuses the
  rest before anything runs.
- The verdict needs the similarity, the structure (SSIM for binary targets, the regional errors
  for grey ones) and the light to agree.
- Tolerance: three preview traces (light turned 0.5° or a lamp moved 2 mm; surface 5 % nearer,
  further); broader robustness is phase 7.

## Tests

- `tests/core/test_irradiance_quality.cpp` (new, `IrradianceQuality`: 6 cases).
- `tests/lumaforge/test_lumaforge_design.cpp` (new: `LumaFeasibility` 2, `LumaDesign` 6,
  `LumaAnalysis` 2): feasibility against Snell's law (`refractDirection`) and the bend limits;
  the problem's geometry, goals and advanced validation; a refractive text design (validated by
  a separate trace, NCC > 0.8 and 0.3 above the blank, efficiency > 0.8, ledger closed, rounds
  reported, recorded, step 5 complete, fabricable, a fresh simulation forms the image, stale
  after a change); refusal after a configuration change and cancellation; a mirror ring and a
  grey target's regional errors; the simplest goal; the image region; tolerance advice; the
  service with save and reopen.
- `tests/lumaforge/test_lumaforge_design_gui.cpp` (new, `LumaForgeDesignGui` 4): calculation
  through the widgets with the preliminary rounds and the comparison, an impossible setup fixed
  by its button, cancel, the objectives.
- Updated: `test_lumaforge_model.cpp` (step 5 completes only with a current validated design;
  capabilities), `test_lumaforge_gui.cpp` (step 5 can now calculate).
- t2 run 20261206T181056-2892248: PASS (20 jobs; core 2147, app/gui 321, app/gui-demos 46,
  lumaforge/model 53, lumaforge/gui 26 cases; audits and layering).
- Registered in `scripts/test_manifest.json`: `LumaDesign/*`, `LumaFeasibility/*`,
  `LumaAnalysis/*` (model), `LumaForgeDesignGui/*` (gui).

## Regression impact and documentation

- Affects LumaForge's step 5, the workflow's completion of step 5, the simulation record (the
  resolution) and the capability matrix; the existing LumaForge model and GUI suites pass with
  the updated expectations. The engine is used through its public API only.
- Documentation: `docs/lumaforge/DESIGN.md` (new), `README.md`, `CAPABILITIES.md`,
  `GUIDED_WORKFLOW.md`, `GETTING_STARTED.md`, `PROJECT_FORMAT.md`, `API.md`, `TARGETS.md`;
  `docs/requirements/lumaforge.md` (RES-LUMA-006, 011, 012, 013, 014, 017, 018 delivered notes);
  `docs/architecture/LUMAFORGE_ARCHITECTURE.md`; `IMPLEMENTATION_STATUS.md`; `docs/README.md`.

## Traceability

REQ-CHAT-20261206-016 -> RES-LUMA-012, RES-LUMA-013, RES-LUMA-014, RES-LUMA-011, RES-LUMA-006 -> WORK-000290 -> evidence (pending)

## Transitions

- 2026-12-06T22:23:16.045878+00:00 created in active by agent-dev-20261206131719-ff86ad
- 2026-12-06T23:26:29.950812+00:00 active -> completed by agent-dev-20261206131719-ff86ad
