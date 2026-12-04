# ADR-000313: Reusable demonstration components

**Status:** ACCEPTED
**Date:** 2026-12-04
**Request:** REQ-CHAT-20261128-045 (Prompt 29 step 13, "9.2 Reusable
components")
**Requirement:** RES-DEMO-029 (`docs/requirements/automation.md`)
**Builds on:** ADR-000280 (recording profiles), ADR-000305 (camera
choreography), ADR-000306 (presentation sequences), ADR-000308 (visualization
choreography), ADR-000311 (the authoring workspace and validation)

## Context

The request asks for reusable camera sequences, visualization presets,
presentation sequences, annotation sets, recording profiles and scientific
data displays.

What existed:
- camera bookmarks, shared by every demonstration (ADR-000305): a view, not a
  sequence of moves;
- the visualization workspace's presets (layers for datasets) and saved
  states, within a session;
- five built-in recording profiles in code;
- tours, which chain whole demonstrations.

A camera move, a set of callouts or an opening sequence was copied from one
sequence file into another. A user could not add a recording profile.

The package format of REQ-CHAT-20261128-046 was being written at the same
time; the format here was agreed with that track. A package carries the files
a demonstration names, and a component is one of them.

## Decision

1. **A component is a file.** `resonant.demo-component`, version 1: id, kind,
   name, description, parameters (`${name}` in the body, with optional
   defaults) and a body of its kind (`steps`, `action` + `params`,
   `annotations` or `profile`). Bundled components are in
   `demos/components/`. The user's are in the user's data folder and replace
   bundled ones by id. A component is checked when it is read: its steps,
   annotations or recording profile as the files they come from would be,
   with its defaults or placeholders filled in.
2. **Named, not copied.** A sequence names a component with a `use` step, or
   with an annotation of kind `set` for an annotation set. The sequence file
   keeps the reference, so a change to the component reaches every
   demonstration that uses it.
3. **Expanded before anything reads it.** `expandComponents` replaces every
   use with ordinary steps and annotations before:
   - the check (a ninth part of the validation, **components**);
   - the timeline (`buildComponentTimeline`: a use lasts as long as what it
     becomes, and its items keep their lanes);
   - a run (`DemoController::start`).

   The engine, the recorder and the run states therefore see only the steps
   they already know. The expanded ids `<use>.<step>` make a run's manifest
   say which component every step came from. The reproduction record lists
   every use with the component's origin and SHA-256.
4. **Recording profiles join the built-in ones.** `addRecordingProfiles`
   registers the components' profiles after the five built-in ones, which they
   never replace. `findRecordingProfile` and `allRecordingProfiles` know them.
   Demo Studio, the workspace and a profile's export defaults offer them.
5. **One level.** A component's steps do not use other components. This
   keeps expansion a single pass and its errors attributable to one use.
6. **Authoring.** The workspace inserts a `use` step (with the parameters
   that have no default left to fill) and saves a step, or its annotations,
   as a component of the user's.

## Consequences

- A camera move, an opening, a scale legend, a recording profile or a
  computed-number callout is written once and used by name, with
  parameters.
- A demonstration that uses a component of the user's depends on that file.
  The check says so (a warning), and a demonstration package must carry it
  (REQ-CHAT-20261128-046, the `component` role).
- The command line's `--recording-profile` knows only the built-in profiles
  before the library has loaded.
