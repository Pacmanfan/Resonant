# ADR-000311: The demonstration authoring workspace and validation before a run

**Status:** ACCEPTED
**Date:** 2026-12-04
**Request:** REQ-CHAT-20261128-044 (Prompt 29 step 12, "PART IX - Demonstration
Authoring Interface", sections 9.1 and 9.3)
**Requirement:** RES-DEMO-028 (`docs/requirements/automation.md`)
**Builds on:** ADR-000215 (Demo Studio), ADR-000296 (one owner of the engine),
ADR-000297 (the definition and the run states), ADR-000305 (camera
choreography), ADR-000306 (presentation sequences), ADR-000308 (visualization
choreography)

## Context

The request asks for an authoring workspace in Demo Studio. It is a visual
editor of the metadata, initial configuration, sequence steps, camera
keyframes, visualization states, timeline events, presenter notes and
recording configuration. It also asks for a check before execution of the
physics engines, datasets, geometry references, visualization references,
step dependencies, camera paths, recording configuration and output
locations, with missing capabilities reported clearly.

What existed:
- the presentation editor (ADR-000306). It showed the timeline and edited a
  step's duration, pace, place, transition and annotation times. It saved the
  sequence and played it. Step content, notes, the camera and the profile
  were written by hand in the files.
- the checks of a file: `DemoSequence::validate` (stops at the first problem),
  `DemoProfile::validate`, `checkDefinition`, and the camera and
  visualization parameter checks.
- nothing that checked a demonstration against the machine. A missing project,
  data file, object, bookmark, Python interpreter or video encoder showed up
  only when the step that needed it failed, sometimes minutes into a
  recording.

## Decision

1. **One editor, extended.** The authoring workspace is the presentation
   editor, not a second editor. Its form gains a step bar (add from an
   action's template, duplicate, remove, new demonstration) and tabs: Timing
   (the existing edits, plus when the narration begins), Content, Camera,
   Visualization, Notes, Demonstration, Recording and Validation. Demo
   Studio's button becomes **Author...**.
2. **Edits are checked file edits.** `src/core/demo/DemoAuthoring` makes
   each change on a copy of the sequence or profile and returns it checked, or
   the reason:
   - steps: insert, remove, duplicate, replace; a rename takes along what
     reads the step;
   - notes, parameters, camera keys;
   - a visualization state;
   - a profile merge, checked by the profile's own validation.

   The profile and the sequence stay the only representation. A step's
   content is edited as the JSON a sequence file holds, so every field the
   format has (and gains) is editable without a form field of its own.
3. **Camera keys come from the viewport.** A key records the viewport's
   camera as the choreography sees it (target, yaw, pitch, distance, field of
   view) at a time. Its first default time is 2 s, so a track moves from
   wherever the camera is to the first key: never an abrupt start. A key is
   shown again by moving the viewport to it.
4. **Validation is data against an environment.**
   `src/core/demo/DemoValidation` checks a sequence and its profile against a
   `ValidationEnvironment`. The application fills the environment:
   - the engines it has, Python, the workflows;
   - a function that lists a project file's scene objects;
   - the open project's objects and the bookmarks;
   - the recording asked for, the encoder and voice tools;
   - the output folder and its free space.

   The check walks the steps in order. It follows the scene (a project
   opened; a step that may change it), the visualization workspace's layers
   (known after a `clear`), the saved states, what earlier steps prepared or
   wrote, and the steps done. Every problem is collected, with its part, its
   step and an error or warning severity. An error means the run would fail
   or could not record or write. A warning means it may not show what was
   meant: an object an earlier step may create, a layer the workspace must
   already hold, a voice without a synthesizer.
5. **Where it refuses.** `startProfile` (Demo Studio's Run, `--run-demo`)
   and each stop of a tour refuse a demonstration with errors and name them in
   the log and the status line. The workspace's Play refuses and lists them.
   `start()` of a sequence of its own (automation, tests) records the report
   and leaves refusing to the caller. A deliberate failure, used to test
   failure recovery, therefore still runs. Every run's manifest records the
   report (`validation`).

## Consequences

- An author edits the whole demonstration in one place, and a broken edit is
  refused with the reason, as in the sequence file.
- A demonstration that cannot run on this machine says so before it starts:
  the missing engine, file, object, bookmark, encoder or folder is named.
- Every bundled demonstration passes the check with no error
  (`DemoValidation.EveryBundledDemonstrationIsReadyToRun`).
- Limits, stated: the camera's safety (solids, rates, framing) is checked
  when a shot is planned at run time, against the scene as it is then, not
  before. Datasets produced by the run (layers' datasets) are not checked
  before it. Objects created by workflows or Python are warnings, not errors.
  The physics engines are all compiled in, so in practice the engine check
  finds unknown calculations, Python and workflows. Step content is edited as
  JSON, not field by field per action. Reusable components (cameras,
  presets, annotation sets) are REQ-CHAT-20261128-045.
