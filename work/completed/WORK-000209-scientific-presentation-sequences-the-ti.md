# WORK-000209: Scientific presentation sequences: the timeline and editor, paces, scene transitions and annotations

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-part-iv-scientific-presentatio-req-chat-20261128-037.md
**Requirements:** RES-DEMO-025
**Decision:** ADR-000306
**Evidence:** VER-000210

## Scope

Prompt 29 step 5 (PART IV, scientific presentation sequences): a presentation sequence editor, a
scientific presentation authoring environment (not a video editor), with the timeline, its controls,
transitions that keep the data, pacing that never advances before a needed calculation, and
annotations tied to scientific objects or coordinates.

Audit of the request's items against master (after REQ-CHAT-20261128-036):

- 4.1 timeline content. Existed as steps, not in time: demonstration steps (the sequence and Demo
  Studio's step list), camera movements (camera shots, RES-DEMO-024), simulation events (`run`,
  `workflow`, `python`, `wait`, preparation steps), visualization changes (`visualization`, `layers`,
  `show`), text annotations (numbered callouts, RES-DEMO-018), graph visibility (`show`, `workspace`),
  narration (RES-DEMO-013), recording markers (`marker`, RES-DEMO-023). Added: the timeline that lays
  them out in nine lanes with planned times and open waits, numerical callouts.
- 4.2 controls. Existed: play (Run), pause, stop, restart, step selection (the step list), Back.
  Added: scrubbing (an earlier step shown again, `seekStep`), timeline zoom, duration editing,
  event positioning (annotation times, narration delay), looping.
- 4.3 transitions. Existed: camera transitions (RES-DEMO-024), the visualization workspace's state
  transition (`layers transition`). Added: scene transitions (dissolve, fade) blending only the
  picture, which carry layer, colour-map, opacity, geometry-visibility, graph and scene changes
  without interpolating data; annotation fades.
- 4.4 pacing. Existed: automatic advancement and narration pacing for a whole run, user-triggered
  pauses (`pause`), run steps waiting for their calculations, `wait` until idle. Added per step:
  fixed duration, presenter-controlled advancement, wait for a condition, wait for every
  calculation.
- 4.5 annotations. Existed: numbered callouts with a label on the window or the viewport (screen
  space). Added: labels, arrows, leader lines, highlight regions, bounding boxes, coordinate
  markers, numerical callouts (numbers recorded by the run), physical quantity labels with units,
  equations, legends; world-space anchors (a coordinate or a scientific object) following the
  camera; times and fades.

## Implementation

- `src/core/demo/Demo.{h,cpp}`: `StepAnnotation` kinds, world anchors, `to`, sizes, `value`,
  `unit`, `digits`, `legend`, `color`, `at`, `seconds`, fades (`annotationFromJson`, `toJson`,
  checks); `StepPace` and `StepTransition` with their checks; an annotation's value must read an
  earlier step.
- `src/core/demo/PresentationTimeline.{h,cpp}` (new): `buildTimeline` (nine lanes, planned times,
  open waits, `stepAt`, `at`), and the editor's checked changes (`setStepDuration`, `setStepPace`,
  `positionAnnotation`, `positionNarration`, `moveStep`, `setStepTransition`).
- `src/core/demo/RunState.cpp`: a step with a pace, and a camera shot that takes time, wait.
- `src/app/DemoController.{h,cpp}`: the pace after a step's action (`advancePace`: condition or
  calculations, event-based and bounded by the step's limit; the least time shown; the presenter);
  scene transitions; annotations resolved (objects, computed numbers) and timed on the wall clock
  or frame by frame; `seekStep` (Back generalized), looping, `stepElapsedSeconds`.
- `src/app/TransitionOverlay.{h,cpp}` (new), `src/app/AnnotationOverlay.{h,cpp}` (every kind,
  world anchors projected at each frame the viewport draws, opacity by time).
- `src/app/PresentationEditor.{h,cpp}`, `src/app/TimelineView.{h,cpp}`,
  `src/app/forms/PresentationEditor.ui` (new): the timeline and its editor; Demo Studio's
  Timeline... button (`DemoStudioPanel`, `forms/DemoStudioPanel.ui`).
- `src/app/CameraDirector.cpp`: a shot ends exactly at its length when frames of 1/fps add up to it
  only to the last bit.

## Tests

- `tests/core/test_demo_timeline.cpp` (new): `DemoTimeline.*` (every lane laid out, open waits,
  narration clip or reading time, tempo; scrubbing; the editor's changes and refusals; the edited
  sequence kept through its file), `DemoAnnotations.*` (every kind, its needs, numbers only from
  earlier steps), `DemoPace.*` (paces and transitions checked; waits as operations).
- `tests/app/test_presentation_timeline.cpp` (new, `PresentationTimelineTest.*`, 5 cases): a fixed
  duration and timed annotations counted in frames with the computed callout; presenter, condition
  and calculation paces (the run goes on only after the field calculation finished; a condition
  that never holds fails at the limit); dissolve and fade frame by frame with the camera exactly
  the step's; world annotations following an orbit; the editor on demonstration D (lanes, zoom,
  click to select, edits and refusals, saved file), looping and scrubbing back.
- Existing: `DemoWalkthroughTest.*` (narration pacing, Back), `DemoCameraTest.*`, `DemoStudioTest.*`.

**Test-Run:** 20261203T234951-3247375

The t2 run after merging master (the Physical Computing Studio): PASS, every group (core/unit 1774
cases in four shards with `DemoTimeline.*`, `DemoAnnotations.*`, `DemoPace.*`; app/gui 239 with
`PresentationTimelineTest.*`; app/gui-demos 18; audits, layering). Before it, `DemoWalkthroughTest.*`,
`LivingWaveEngineUi.*` and `ResonantPendulumDemo.*` (29 cases) passed on this code.

## Regression impact and documentation

- Without `pace`, `transition` or the new annotation fields every sequence behaves as before; the
  narration's pacing now goes through the same pace order (`advancePace`) with the same effect.
- Documentation: `docs/requirements/automation.md` (RES-DEMO-025), ADR-000306,
  `docs/demos/PRESENTATION_SEQUENCES.md` (new), `docs/demos/DEMO_SEQUENCE_FORMAT.md`,
  `docs/demos/DEMO_SYSTEM_ARCHITECTURE.md`, `docs/demos/DEMO_STUDIO_GAP_REPORT.md`,
  `help/src/ui/demo-studio.md`, `IMPLEMENTATION_STATUS.md`, `docs/README.md`, `DECISIONS.md`,
  `docs/decisions/decisions.txt`, `docs/requirements/requirements.txt`.
- Limitations (documented): scrubbing reaches only steps already run; equations are typeset text;
  world annotations have no depth test; parametric layer transitions are step 6
  (REQ-CHAT-20261128-038); the editor edits timing, pace, order, transitions and annotation times,
  not step content.

## Traceability

REQ-CHAT-20261128-037 -> RES-DEMO-025 -> WORK-000209 -> evidence (pending)

## Transitions

- 2026-12-04T04:41:23.402392+00:00 created in active by agent-dev-20261203223232-e586e6
- 2026-12-04T05:05:09.063220+00:00 active -> completed by agent-dev-20261203223232-e586e6
