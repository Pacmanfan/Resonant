# WORK-000062: The recording engine: compositions, callouts and the views in each frame

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-vii-video-recording-engin-req-chat-20261128-040.md
**Requirements:** RES-DEMO-018
**Decision:** ADR-000246
**Evidence:** VER-000062
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T061332-2280869

## Scope

Prompt 29, Part VII, 7.1 (recording architecture): capture actual application
output - the 3D viewport, scientific plots, numerical panels, presentation
annotations, several coordinated views, camera movements and visualization
transitions - with a full-workspace recording and a clean presentation
composition. Frames, the narrated video and its assembly exist since
WORK-000037 and WORK-000044; this adds what was missing.

## Implementation

- **Compositions** (`DemoController::Composition`, `--demo-composition`):
  `workspace` records the whole window; `presentation` puts the window into
  the clean layout for the run, without the presenter bar, keeps the panels a
  step shows, and restores the user's layout when the run ends. A presenter
  already in presenter mode keeps it.
- **Callouts**: `annotations` on a step (`StepAnnotation`, validated);
  `src/app/AnnotationOverlay.{h,cpp}` (new) draws numbered markers with labels
  over the window, anchored to the window or the viewport, for the step; the
  mouse passes through; hidden while a `capture` step takes a screenshot.
- **The views in each frame**: `frames/frames.json` lists the visible views
  (the viewport and the panels by name), whether the narration was on screen
  and the number of callouts; the manifest's `frames` states the composition
  and that every frame is the application's own window.
- `src/app/MainWindow.{h,cpp}` owns the callout layer and can leave the
  presenter bar out of the clean layout.

## Tests

- `tests/core/test_demo_narration.cpp`:
  `DemoNarration.AStepMayPointAtThingsWithCallouts`.
- `tests/app/test_demo_walkthrough.cpp`:
  `DemoWalkthroughTest.ARecordingShowsTheWholeWorkspaceOrACleanPresentationWithCallouts`
  (the layout during and after a run in both compositions; the views indexed
  per frame, with the viewport and two panels together; the callout's marker
  found in the frame's pixels; callouts gone with their step).

## Regression impact and documentation

- The default composition is the whole window, as before; `frames.json`
  gains fields and loses none.
- Documentation: RES-DEMO-018; `docs/demos/DEMO_SEQUENCE_FORMAT.md`,
  `VIDEO_PRODUCTION_GUIDE.md`, `DEMO_STANDARD.md`; `IMPLEMENTATION_STATUS.md`.
- Limits, stated there: camera movements and visualization transitions are
  captured when the viewport draws them, and none is added here (the cinematic
  camera belongs to REQ-CHAT-20261128-182 and the rest of Prompt 29); no
  viewport-only composition; the capture rate is bounded by how fast the
  window can be grabbed.

## Traceability

REQ-CHAT-20261128-040 -> RES-DEMO-018 -> WORK-000062 -> evidence (pending)

## Transitions

- 2026-11-29T10:19:15.195775+00:00 created in active by agent-dev-20261128230635-217366
- 2026-11-29T11:27:15.591892+00:00 active -> completed by agent-dev-20261128230635-217366
