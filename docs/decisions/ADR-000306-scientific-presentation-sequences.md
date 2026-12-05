# ADR-000306: Scientific presentation sequences

**Status:** ACCEPTED
**Date:** 2026-12-04
**Request:** REQ-CHAT-20261128-037 (Prompt 29 step 5, "PART IV - Scientific
Presentation Sequences")
**Requirement:** RES-DEMO-025 (`docs/requirements/automation.md`)
**Builds on:** ADR-000246 (the demonstration standard), ADR-000252
(deterministic recording), ADR-000296 (one owner of the engine), ADR-000297
(run states and step operations), ADR-000305 (camera choreography)

## Context

The request asks for a presentation sequence editor: "a scientific
presentation authoring environment", not a video editor. It covers:

- a timeline of steps, camera movements, simulation events, visualization
  changes, annotations, graphs, numerical callouts, narration and recording
  markers;
- its controls;
- transitions that preserve the scientific data;
- pacing that never advances before a required calculation;
- annotations tied to scientific objects or coordinates, on the screen or in
  the world.

What existed: the sequence of steps and its list in Demo Studio; Run, Next,
Pause, Stop, Restart and Back; narration pacing for the whole run (none,
step by step, follow the narration); the `pause`, `marker` and `wait` actions;
run steps that wait for their calculations; numbered callouts on the screen;
camera shots (ADR-000305); the visualization workspace's state transitions.

## Decision

1. **The timeline is derived, not stored.** `src/core/demo/PresentationTimeline`
   lays a sequence out in time, in nine lanes, from what its steps already
   say:
   - planned durations: camera shots, playback segments, the narration's
     clip or reading time, fixed paces, transitions, timed annotations;
   - waits that only the run can end (calculations, the presenter,
     conditions), marked open with a least length.

   There is no second, competing representation of a demonstration: the
   sequence file is the single source, and the editor's changes are sequence
   edits, checked by the sequence's own validation.
2. **Pacing is a property of a step.** `pace` adds fixed, presenter,
   condition and calculation to the run-wide narration pacing. The engine
   works through one order after a step's action:
   - the condition or the calculations (event-based: re-checked on job,
     scene and document changes, with a 200 ms check for what has no event);
   - the least time shown;
   - the presenter.

   The step's time limit bounds every wait. Without `pace` the engine
   behaves exactly as before.
3. **A scene transition blends pictures, never data.** `dissolve` paints the
   window's picture taken before the step over the new state, with a falling
   opacity. `fade` goes through a colour. Nothing the scientific display
   shows is interpolated, so colour-map, layer, geometry, graph and scene
   changes are all transitioned honestly and end exactly in the step's state.
   The overlay runs on the wall clock or frame by frame on the frame clock,
   like the camera director. Parametric changes (a layer's opacity or
   threshold over time) are visualization choreography (step 6,
   REQ-CHAT-20261128-038).
4. **Annotations extend the existing callouts.** They gain kinds, a world
   anchor (a coordinate or a scene object), times and fades. Numbers come only
   from results recorded earlier in the run, read by JSON pointer, as the
   verification criteria do (ADR-000297); a missing number fails the step.
   World anchors are projected through the viewport's camera at every frame
   it draws. The overlay stays a painted layer of the main window, so frames
   and videos show what the audience saw.
5. **The editor is a dialog of Demo Studio.** It is
   `forms/PresentationEditor.ui` with a painted `TimelineView`. It edits a
   copy of the sequence, saves it as a sequence file and plays it through the
   engine. Scrubbing back is Back generalized (`seekStep`): view actions run
   again; calculations are never repeated or undone. Looping restarts a
   completed run until it is switched off.

## Consequences

- A presentation's timing is visible before it runs, and the open waits are
  honest about what the run will decide.
- Editing works on durations, paces, order, transitions and annotation times.
  New steps and annotation content are written in the sequence file (or later
  in the authoring editor, Prompt 29 step 12, REQ-CHAT-20261128-044).
- Scrubbing forward past the steps already run is not possible: those steps
  would have to calculate. The timeline shows them, and the run reaches them.
- Annotation equations are typeset text (no LaTeX renderer).
