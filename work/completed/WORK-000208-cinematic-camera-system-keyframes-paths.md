# WORK-000208: Cinematic camera system: keyframes, paths, operations, bookmarks and camera safety

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-part-iii-cinematic-camera-syst-req-chat-20261128-036.md
**Requirements:** RES-DEMO-024
**Decision:** ADR-000305
**Evidence:** VER-000209

## Scope

Prompt 29 step 4 (PART III, the cinematic camera system): camera operations, keyframes, paths,
bookmarks and camera safety for Demo Studio's demonstrations, built on the existing `camera` step,
the frame clock and the viewport's orbit camera.

Audit of the request's items against master before the change:

- Existed: orbit, pan and zoom as interactive mouse navigation (`render/Camera` orbit, pan, zoom),
  Frame All, Frame Selection and the front, top and right views (`ViewportWidget`); the `camera`
  step setting preset, yaw, pitch, distance, zoom (a distance factor) and target at once
  (`DemoController::doCamera`); eased one-segment camera moves between two poses inside three
  presentation controllers only (`render/CameraPath`: smootherstep, yaw the short way, distance
  geometric; Living Wave Engine `animate move/play`, the bell, the pendulum); the camera after each
  step and per frame in the reproduction record (RES-DEMO-019).
- Missing, added here: field of view and near plane as camera state; keyframes with time,
  transition (cut, blend, fly) and five easings; dolly, tracking, fly-through, focus on an object,
  a region or a field feature (the peak, or where the field is above a level of its peak), camera
  path following and transitions as `camera` step shots; circular, elliptical, linear, spline,
  waypoint (user-defined) and follow (target-following) paths, any of them geometry-relative, with
  a kept focal target or looking ahead; bookmarks (overview, front, side, top, isometric, close-up,
  field, custom) reusable across demonstrations, the sequence's own and the user's saved views;
  camera safety (solids, clipping, lost subject, extreme zoom, disorienting turns and zooms, no
  implicit start cut) with configurable clipping and framing controls.

## Implementation

- `src/core/demo/CameraChoreography.{h,cpp}` (new): camera state, easing, transitions,
  keyframes, the path models (centripetal Catmull-Rom splines and polylines at an even speed by arc
  length), the bookmark format and library, the safety rules (`holdSafe`: zoom and lens held,
  the eye pulled back to the solid's clearance boundary found by bisection; `checkShot`: 60 samples
  a second for solids by ray parity and clearance, limits, the subject in view, turn and zoom rates,
  an implicit start cut), the planner (`planCameraShot`) and the parameter check
  (`validateCameraShot`, `isCameraShot`, `plannedSeconds`). Pure mathematics, no Qt.
- `src/core/demo/Demo.{h,cpp}`: a camera step that is a shot is validated by the choreography;
  sequences carry their own `bookmarks`; the library loads `demos/cameras/bookmarks.json` and
  reports a bundled sequence that names an unknown bookmark.
- `src/app/CameraDirector.{h,cpp}` (new): plays a shot in the viewport on its own timer (every tick
  measured from one running clock) or frame by frame when frame-locked; follows the documented
  playback tempo.
- `src/app/DemoController.{h,cpp}`: `beginCamera` plans, checks and plays a shot (an unsafe one
  fails its step with the reasons and never moves the camera); the camera scene (visible objects
  with their drawn surfaces or their geometry, the selection, the field the viewport shows); the
  frame scheduler advances the director; Stop, the time limit and the safe state stop it; Back
  shows a shot's end; the frame estimate counts shots; a profile's initial camera may be a shot;
  the bookmarks (bundled, user, sequence), saving the user's view and going to a bookmark; the
  recorded camera includes its field of view.
- `src/app/DemoStudioPanel.{h,cpp}`, `forms/DemoStudioPanel.ui`: the Camera row (bookmarks, Go,
  Save View...).
- `src/app/ViewportWidget.{h,cpp}`: keeps the field it shows (`shownField`).
- `src/render/Camera.{h,cpp}`: an optional near clipping distance (0 keeps the automatic one).
- `demos/cameras/bookmarks.json` (new): the seven standard bookmarks.
- `demos/sequences/demo-d-mechanical-resonance.json`: demonstration D orbits its beam while its
  first mode is shown (`demos/manifest.json`: 14 steps).

## Tests

- `tests/core/test_demo_camera.cpp` (new, `DemoCamera.*`, 9 cases): easing and interpolation;
  keyframes with every field, transition and easing; every operation from the current camera
  (orbit, pan, zoom, dolly, focus on object, region, field peak and high region, track) with
  expectations computed from the geometry; the six paths and geometry-relative paths; bookmarks
  in two scenes, saved views, precedence and refusals; safety (held at a solid's clearance,
  refused in check mode, the near plane, limits, a pull-through refused by the rates); a lost
  subject, fast turns and zooms against the smootherstep's peak rate, implicit start cuts; the
  parameter checks; determinism.
- `tests/app/test_demo_camera.cpp` (new, `DemoCameraTest.*`, 4 cases): an orbit and a dolly on the
  frame clock, every frame's camera checked against the eased orbit; a focus on the peak of the
  field the viewport shows, found independently from its grid; an unsafe shot fails its step and
  leaves the camera; Demo Studio's bookmarks, Go, Save View and a new session reading the saved
  view.
- `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults` runs demonstration D with
  its orbit.

**Test-Run:** 20261203T231301-2812457

The t2 run: PASS, every group (core/unit 1760 cases in four shards with `DemoCamera.*`, app/gui 232
with `DemoCameraTest.*`, app/gui-demos 18 with demonstration D's orbit, audits, layering).

## Regression impact and documentation

- A camera step with only the classic pose is applied at once exactly as before; every bundled
  demonstration other than D is unchanged. The run's camera keyframes and each frame's camera gain
  a `fov` field (comparisons read fields, so earlier runs still compare).
- Documentation: `docs/requirements/automation.md` (RES-DEMO-024), ADR-000305,
  `docs/demos/CAMERA_CHOREOGRAPHY.md` (new), `docs/demos/DEMO_SEQUENCE_FORMAT.md`,
  `docs/demos/DEMO_SYSTEM_ARCHITECTURE.md`, `docs/demos/DEMO_STUDIO_GAP_REPORT.md`,
  `help/src/ui/demo-studio.md`, `demos/README.md`, `IMPLEMENTATION_STATUS.md`, `docs/README.md`,
  `DECISIONS.md`, `docs/decisions/decisions.txt`, `docs/requirements/requirements.txt`.
- Limitations (stated in the documentation and IMPLEMENTATION_STATUS.md): no roll; the subject's
  visibility is a frustum test without occlusion; the inside test assumes closed surfaces; field
  features come from the field the viewport shows, not from the visualization workspace's layers;
  the other bundled demonstrations keep their cuts until step 15 (REQ-CHAT-20261128-047); the three
  presentation controllers keep their own one-segment eases.

## Traceability

REQ-CHAT-20261128-036 -> RES-DEMO-024 -> WORK-000208 -> evidence (pending)

## Transitions

- 2026-12-04T04:12:07.795483+00:00 created in active by agent-dev-20261203223232-e586e6
- 2026-12-04T04:30:41.055276+00:00 active -> completed by agent-dev-20261203223232-e586e6
