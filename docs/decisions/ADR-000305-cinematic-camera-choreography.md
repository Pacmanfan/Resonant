# ADR-000305: Cinematic camera choreography

**Status:** ACCEPTED
**Date:** 2026-12-04
**Request:** REQ-CHAT-20261128-036 (Prompt 29 step 4, "PART III - Cinematic
Camera System")
**Requirement:** RES-DEMO-024 (`docs/requirements/automation.md`)
**Builds on:** ADR-000215 (Demo Studio), ADR-000250 (the presentation follows
the video clock), ADR-000252 (deterministic recording), ADR-000296 (one owner
of the demonstration engine), ADR-000297 (the demonstration definition)

## Context

The audit of Prompt 29 (`docs/demos/DEMO_STUDIO_GAP_REPORT.md`, section 2)
found that the `camera` step jumps: it sets a preset, yaw, pitch, distance,
zoom or target at once. Eased moves existed only inside three presentation
controllers (the Living Wave Engine, the Electric Bell and the Resonant
Pendulum), each easing one segment between two poses with
`render/CameraPath`. The field of view could not be set, and there were no
bookmarks. Nothing stopped a camera from entering a structure, zooming to
nothing or losing its subject.

The request asks for the camera operations (orbit, pan, zoom, dolly,
tracking, fly-through, focus on an object, a region or a field feature, path
following, transitions), keyframes with position, orientation, focal target,
field of view, distance, time, transition and easing, paths (circular,
elliptical, linear, spline, user-defined, target-following and
geometry-relative), reusable bookmarks, and camera safety with configurable
clipping and framing.

## Decision

1. **The choreography is data and mathematics in the core.**
   `src/core/demo/CameraChoreography` holds the camera state (the viewport's
   orbit camera plus field of view and near plane), easing, transitions,
   keyframes, paths, bookmarks, the safety rules and the planner. It has no
   Qt, no OpenGL and no clock, sits in the demonstration infrastructure (the
   layering rule of ADR-000215) and is tested in the core suite.
   `render/CameraPath` stays as it is for the three presentation
   controllers. The choreography uses the same blend (yaw the short way,
   distance geometric) and the same smooth easing, so a shot and a
   controller's segment look alike.
2. **A shot is a function of time.** A shot is planned once, from the step's
   parameters, the camera as it is and a snapshot of the scene (the visible
   objects with their drawn surfaces, the selection and the field the
   viewport shows). It is a list of segments: blends between two cameras,
   or a path evaluated at its eased parameter. Playing it is evaluating it.
   `CameraDirector` (app) moves the viewport's camera by its own timer,
   measured from one running clock. On the frame clock it moves by exactly
   one frame's time per frame, driven by the frame scheduler like the other
   frame-locked presentations, and it follows the documented playback tempo
   (`RESONANT_WAVE_PLAYBACK_SCALE`). The same shot therefore gives the same
   camera at the same time of a recording.
3. **Additive to the `camera` step.** A step with only the classic pose
   parameters is applied at once, exactly as before, so every bundled
   demonstration and its tests are unchanged. Any other parameter makes the
   step a shot (`isCameraShot`). The sequence format stays version 1. A
   sequence may carry its own `bookmarks`. A profile's initial camera may be
   a shot, applied at its end camera. Shots are checked with the sequence
   before a run (`validateCameraShot`).
4. **Never abrupt unless asked.** Moves default to two seconds, smoothly
   eased. A shot starts where the camera is: a path or a key at time zero
   that starts elsewhere needs a lead-in or an explicit cut. A cut is
   exempt from the rate limits.
5. **Bookmarks frame subjects.** The bundled views (overview, front, side,
   top, isometric, close-up, field) are a direction and a fill fraction of a
   subject (the scene, the selection, the field above half its peak, or an
   object), so they are reusable in every project. User bookmarks are
   absolute cameras saved from Demo Studio into the user's data folder. The
   lookup order is bundled, then user, then the sequence's own; a later
   definition of an id wins. A bundled sequence that names an unknown
   bookmark fails to load.
6. **Safety is checked on samples before a shot plays and held while it
   plays.** The check samples a shot at least 60 times a second. In mode
   `correct` (the default), the distance and field of view are held at their
   limits, and the eye is pulled back along its line of sight until it is
   out of every solid. A solid is an object with geometry of its own;
   calculation regions and markers are not solids. The inside test is ray
   parity against the drawn surface, and the clearance includes the near
   plane's reach. What cannot be corrected without changing the composition
   or the timing refuses the shot, and the step fails with the reason: a
   lost subject, a turn faster than the limit, a zoom faster than the limit,
   or an implicit start cut. Mode `check` refuses on any break; `off` must
   be asked for. Limits never pull the camera away from where the shot
   starts.
7. **Configurable clipping.** `render::Camera` gains an optional near
   clipping distance (0, the default, keeps the automatic 1 % of the
   distance). Shots and bookmarks can set it.
8. **Recorded.** A shot step's result holds the plan, the segments, the end
   camera, the subject and the safety report. The reproduction record's
   camera after each step and each frame's camera now include the field of
   view. Back shows a shot's end camera without moving.

## Consequences

- Demonstrations can choreograph the camera with checked, reproducible
  moves. Demonstration D orbits its beam as the first showcase. The other
  bundled demonstrations keep their cuts until step 15 (REQ-CHAT-20261128-047)
  upgrades them.
- The safety tests are geometric. Ray parity assumes closed surfaces: an open
  sheet has no inside, but its clearance is still kept. Visibility of the
  subject is a frustum test of its centre and its apparent size. A subject
  hidden behind another object is not detected (no occlusion test).
- Correction can make a path jump, for example where it is pulled out of a
  solid. The rate check then refuses the shot, so the author sees the
  conflict instead of a jarring move.
- The three presentation controllers keep their own one-segment eases. Moving
  them onto the choreography is possible later and is not needed now.
