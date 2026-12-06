# WORK-000288: LumaForge phase 3: the target and the guided design workflow

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-lumaforge-phase-3-the-target-a-req-chat-20261206-015.md
**Requirements:** RES-LUMA-009, RES-LUMA-005, RES-LUMA-010, RES-LUMA-004
**Decision:** ADR-000337
**Evidence:** VER-000293
**Test-Suites:** lumaforge, core, layering
**Test-Run:** 20261206T165707-2554868

## Scope

Phase 3 of LumaForge (the prompt's Phase 3, Stages 1 to 4 and section 7; plan in
`docs/architecture/LUMAFORGE_ARCHITECTURE.md` §9): target import (PNG, JPEG, SVG), text,
pattern and geometric targets through the optical engine's target distributions, the recorded
processing pipeline (crop, resize, rotate, invert, brightness, contrast, gamma, threshold,
grayscale conversion, aspect ratio, dimensions), binary and grayscale targets, the
achievable-target assessment, and the stage 1 to 4 controls a first-time user needs.

The engine's target distributions, image and SVG readers (REQ-CHAT-20261206-003) reached master
during this phase (2b84b21f, merged into the track as 4cd02cf7); the target is made through them.
An interim commit (80c66678) held the Qt-free processing and assessment while they were pending.

## Decisions

- One rasterization (`TargetPipeline::processTarget`) serves the preview, the assessment, the
  service and the design to come: the engine draws text, patterns and custom definitions over the
  target's rectangle, or decodes the imported PNG/JPEG/BMP (linear light) or draws the SVG over its
  view box; LumaForge's recorded steps apply; the picture is fitted to the target's rectangle
  (contain, or stretch) and the engine makes its `TargetDistribution` from the grid (`values`).
- The target's width is the projected image's width: the service keeps `target.width` and
  `projection.size` equal, keeping the proportions; an import takes the picture's proportions
  and clears the earlier picture's steps; a file the engine cannot decode is refused at import.
- The window has one control per step in a fixed order (`PictureAdjustments`); a pipeline
  recorded elsewhere in another order is shown as such and replaced only when a control changes.
- The assessment is two geometric-optics bounds (energy, the blur of the light's angular size)
  with adjustments as workflow updates; it says it is not a design.
- Patterns of shades select a grey target; a grey target records no threshold.
- The light's strength, colour, direction, distance and beam size or spread are in step 2 itself
  (`PresetParameter::simple`); the rest stays under Advanced.
- Generic and characterized resins and custom materials need materials the engine's catalogue
  does not have; they stay with phase 7 (RES-LUMA-010), materials keep showing their published
  source.

## Implementation

- `src/lumaforge/model/TargetProcessing.{h,cpp}` (new): the recorded steps; `PictureAdjustments`
  and `adjustmentsOf` (the window's canonical form, with the resize height from the shape before it).
- `src/lumaforge/model/TargetAssessment.{h,cpp}` (new): the achievable-target assessment.
- `src/lumaforge/model/TargetPipeline.{h,cpp}` (new): `processTarget`, `patternSpec`,
  `pictureSize`, `targetRectangle`, `targetGrid`, `ProcessedTarget::summary`.
- `LumaProject`: `TargetSettings` gains `weight`, `fit`, `definition` and the kind `custom`;
  processing and definitions are checked when read.
- `ChoiceCatalog`: three more patterns (two bright regions, soft glow, gradient; the last two grey)
  and the custom kind. `SourcePresets`: the simple parameters. `DesignWorkflow`: the step 1
  summary names a custom definition and the number of adjustments.
- `LumaForgeService`: `target.operations`, `target.preview`, `target.distribution`,
  `target.assess`; the import decoded and proportioned; definitions checked by the engine; the
  target's width kept equal to the image size.
- App: `LumaProjectController::processedTarget` (cached by the target, its file and the image
  size); `TargetPreview` shows the processed target; `TargetStagePage` (+ form): invert, the
  assessment with its adjustment buttons, "Adjust the picture", the Advanced fit, weight and
  custom definition, the stack sized to the page shown; `LightStagePage` (+ form): the simple
  settings in the step.

## Tests

- `tests/lumaforge/test_lumaforge_target.cpp` (`LumaTarget`, model group, 14 tests): each step
  against its definition and the refusals; text, every pattern, a custom definition, a PNG and an
  SVG through the engine; contain and stretch fitting; a dark target and the invert adjustment;
  the window's adjustments round trip; the service's target operations, the refusals with the
  engine's reason, the width kept equal to the image size.
- `tests/lumaforge/test_lumaforge_target_gui.cpp` (new, `LumaForgeTargetGui`, gui group, 4
  tests, registered in `scripts/test_manifest.json`): steps 1 to 4 completed with every Advanced
  section and "Adjust the picture" closed; an imported picture adjusted through the controls;
  the assessment's adjustment applied; a grey pattern and a custom definition.
- Updated: `test_lumaforge_model.cpp` (an import must decode; the proportions),
  `test_lumaforge_gui.cpp` (the preview renders the processed target).

## Regression impact and documentation

- The target preview no longer draws the input with Qt; the earlier preview test now checks
  the processed target. A file that is not a picture can no longer be imported.
- Documentation: `docs/lumaforge/TARGETS.md` (new), `README.md`, `GUIDED_WORKFLOW.md`,
  `GETTING_STARTED.md`, `CAPABILITIES.md`, `PROJECT_FORMAT.md`, `API.md`;
  `docs/requirements/lumaforge.md` (RES-LUMA-009 and RES-LUMA-005 delivered);
  `docs/architecture/LUMAFORGE_ARCHITECTURE.md` (phase 3 as delivered); `IMPLEMENTATION_STATUS.md`;
  `docs/README.md`.

## Traceability

REQ-CHAT-20261206-015 -> RES-LUMA-009, RES-LUMA-005, RES-LUMA-010, RES-LUMA-004 -> WORK-000288 -> evidence (pending)

## Transitions

- 2026-12-06T21:23:16.869800+00:00 created in active by agent-dev-20261206131719-ff86ad
- 2026-12-06T22:19:44.566265+00:00 active -> completed by agent-dev-20261206131719-ff86ad
