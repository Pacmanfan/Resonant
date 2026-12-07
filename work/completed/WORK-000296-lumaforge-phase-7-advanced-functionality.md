# WORK-000296: LumaForge phase 7: advanced functionality

**Test-Run:** 20261206T202952-3695532

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-lumaforge-phase-7-advanced-fun-req-chat-20261206-019.md
**Requirements:** RES-LUMA-012, RES-LUMA-013, RES-LUMA-010, RES-LUMA-020, RES-LUMA-022, RES-LUMA-016
**Decision:** ADR-000337
**Evidence:** VER-000302
**Test-Suites:** lumaforge, layering

## Scope

LumaForge phase 7 (the prompt's Phase 7): advanced functionality. Custom sources, reflective
designs (since phase 4), curved projection surfaces, multi-condition optimization, advanced
material definitions, the experiment workspace, robustness analysis and extension points for
future wave optics; examples 6 (One Object, Two Images) and 7 (Chromatic Light), which phase 6
left in preparation. Everything on the shared optical engine (`src/core/optics`): no tracer,
catalogue, source model or solver of LumaForge's own; no engine file changed.

## Implementation

- `src/lumaforge/model/LumaConditions.{h,cpp}` (new): further illumination conditions for one
  optic (`design.advanced.conditions`, at most 3, each a light-parameter override, a target of
  text, pattern or custom definition, and a weight), validated with their place; a condition's
  project (`conditionProject`), `conditionsJson`, `textCondition`.
- `LumaDesign`: the `multi-condition` design method on the engine's `runMultiConditionDesign`
  (one `DesignSpec` per condition, the project's own first); the outcome checked by a forward
  simulation of the one designed optic under each condition's light in LumaForge's own scene
  (`ConditionCheck`: similarity, structure, light, own fraction, NCC against every target);
  `addConditionAnalysis` (each light's picture and the pictures' separation, rated, with the
  verdict downgraded when one is poor); recorded per condition with its target and validated
  grids; `designImages(..., condition)`.
- `LumaScene`: further lights (`light.sources`) built into the same scene; the custom material
  (`CustomMaterial`, `customMaterial`, `projectMedium`, `projectMedia`: a constant engine medium
  declared in the scene's and the design's `media`); validation of the conditions, their weight
  and the custom material. `ChoiceCatalog` lists **Your own material**; `DesignFeasibility` and
  `LumaFabrication` use the project's medium; `SourcePresets` lets the sun tilt -60 to 60°.
- `src/lumaforge/model/LumaStudies.{h,cpp}` (new): sweeps (distance, sun angle, laser
  wavelength, material; at most 24 points), the robustness analysis (eleven cases: light turned
  three ways or a lamp moved, surface nearer and further, optic tilted and moved, relief
  shallower and deeper, a 2 µm ripple, index +0.01) and the colour analysis (the engine's
  `analyseChromatic` on a `DesignResult` rebuilt from the project's design problem and designed
  face); cancellable, with progress.
- `src/lumaforge/model/PropagationModels.{h,cpp}` (new): the propagation models (geometric
  available; scalar wave and partially coherent declared unavailable with the reason) and a
  diffraction-scale estimate (λL over the patch per detail; speckle noted for a laser).
- `LumaForgeService`: `conditions.get/set`, `study.parameters`, `study.sweep`,
  `study.robustness`, `study.colour`, `study.list`, `propagation.models`, `design.images`
  with `condition`; `recordStudy` keeps a study's numbers in the project's history.
- `ExampleBuilder` and `ExampleCatalog`: a recipe's `studies` (colour, robustness) run after the
  design and are summarized in the notes.
- `CapabilityMatrix`: custom materials, several sources, chromatic analysis, multi-condition
  design and robustness analysis; the diffraction row names the estimate.
- App: `ExperimentWorkspace` (new window and form, Design > Experiment Workspace, Ctrl+E):
  quality, Sweep, Robustness, Colour, Light models and Kept studies tabs, progress, Cancel and
  Keep; `LumaProjectController` runs studies as background jobs (`StudyJob`); step 4's
  **Your own material** (index and absorption) and its Advanced **second sun angle with a
  word**; the Comparison tab's **Picture under** choice; `LumaMainWindow` menu entry.
- Examples: `one-object-two-images` (SUN at +12° and MOON at -12°, PMMA plate 100 mm square,
  design quality: similarity 0.92 and 0.94, separation 0.63, good) and `chromatic-light`
  (polycarbonate ring 25 cm at 50 cm: 0.93, good; lateral colour 2.5 mm, Abbe 27.8), with
  their notes, thumbnails and versioned expectations. All eight finished examples are built
  from recipes.

Decisions (recorded in `docs/architecture/LUMAFORGE_ARCHITECTURE.md`, "Phase 7 as delivered"):
- Conditions live in `design.advanced` (part of the design's input, its hash and revisions),
  not in a separate document part; the project's own light and target are condition 0.
- Each condition is validated by LumaForge's own forward simulation, independent of the
  engine's multi-condition solver traces, as every design is (RES-LUMA-012).
- The custom material is a constant engine medium (one index, an absorption): the engine's
  catalogue has no resins with dispersion yet; characterized resins wait for it.
- Studies never change the project's design: each traces copies; only **Keep** writes the
  numbers (not the pictures) into the history.
- Wave optics is declared, not implemented: the models are listed with the reason and a
  scale estimate is labelled as such. A wave model belongs in the shared engine.
- Curved projection surfaces stay forward-only: the engine's transport solver designs for a
  plane, and the feasibility check refuses with that reason (since phase 4).
- No saved source library (custom sources stay in their project); variants are revisions and
  Duplicate, the optimization history is each design's rounds.
- Example 6's recipe chosen by measurement: a ring and a bar first (0.82, fair), SUN and MOON in
  bold (0.90 / 0.93, fair overall), black letters (0.92 / 0.94, good). Its relief (about 3 cm)
  is physical: each band turns its light by about 12° back to the picture.

## Tests

- `tests/lumaforge/test_lumaforge_advanced.cpp` (new): `LumaConditions` 2 (validation with
  places; a two-condition design at preview: each picture under its own light similar to its
  own target, separated from the other, recorded and reopened), `LumaMaterials` (custom
  material in the scene and the design problem; refused out of range), `LumaLights` (a second
  source adds its light in the trace), `LumaStudiesTest` 3 (a distance sweep peaks at the
  design distance; robustness cases with the nominal and every change; the colour analysis's
  blue picture larger than red, lateral colour and Abbe number), `LumaPropagation` (models and
  the estimate's regimes), `LumaAdvancedService` (the new operations and their refusals).
- `tests/lumaforge/test_lumaforge_advanced_gui.cpp` (new, `LumaForgeAdvancedGui` 3): the second
  sun angle set through step 4 and the Comparison tab's light choice; your own material through
  the widgets; the experiment workspace's sweep, robustness, colour and light models.
- `test_lumaforge_examples.cpp`: eight finished examples; the two-images example shows each
  picture under its own light; the chromatic example keeps its colour analysis; both rebuilt
  from their recipes (`LumaExampleRebuild`).
- `scripts/test_manifest.json`: the new cases in the model and GUI groups; the examples group
  in three shards.
- Updated for the new behaviour: `test_lumaforge_design.cpp` and `test_lumaforge_design_gui.cpp`
  (two design methods; step 5 shows the method the design uses, not a choice),
  `test_lumaforge_model.cpp` (your own material is the one choice outside the engine's
  catalogue), `test_lumaforge_examples_gui.cpp` (nine examples ready, the two new ones opened on
  their result).
- t2 run 20261206T202952-3695532 (after merging master): PASS with one FLAKY case outside this
  change (`StructureConvergence/TheTransmissionAnalysisReportsItsConvergenceAndAFailureToConverge`
  timed out with its shard under load and passed alone); lumaforge model 70, GUI 31, examples 8
  cases, layering, audits, app GUI and core all pass.

## Regression impact and documentation

- The design path for one condition is unchanged (the transport method); the scene gains media
  and further sources only when the project has them. Existing projects open unchanged.
- Documentation: `docs/lumaforge/ADVANCED.md` (new), README, CAPABILITIES, API, PROJECT_FORMAT,
  GUIDED_WORKFLOW, DESIGN and EXAMPLES; `examples/lumaforge/README.md`;
  `docs/requirements/lumaforge.md` (delivered notes in RES-LUMA-010, 012, 013, 020, 022);
  `docs/architecture/LUMAFORGE_ARCHITECTURE.md`; `IMPLEMENTATION_STATUS.md`; `docs/README.md`.
- Remaining (stated in the docs): a saved source library; characterized resins with
  dispersion (engine catalogue); designs for curved surfaces and two shaped faces (engine
  solvers); wave propagation (engine).

## Traceability

REQ-CHAT-20261206-019 -> RES-LUMA-012, RES-LUMA-013, RES-LUMA-010, RES-LUMA-020, RES-LUMA-022, RES-LUMA-016 -> WORK-000296 -> VER-000302

## Transitions

- 2026-12-07T00:36:28.758465+00:00 created in active by agent-dev-20261206131719-ff86ad
- 2026-12-07T01:46:52.832861+00:00 active -> completed by agent-dev-20261206131719-ff86ad
