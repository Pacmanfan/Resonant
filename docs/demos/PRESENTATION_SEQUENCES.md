# Scientific presentation sequences

**Requirement:** RES-DEMO-025. **Decision:** ADR-000306. **Request:**
REQ-CHAT-20261128-037 (Prompt 29 step 5).
**Sources:** `src/core/demo/PresentationTimeline` (the timeline and the
editor's changes), `src/core/demo/Demo` (paces, scene transitions,
annotations), `src/app/PresentationEditor` with `forms/PresentationEditor.ui`
and `TimelineView` (the editor), `src/app/TransitionOverlay`,
`src/app/AnnotationOverlay`, `DemoController` (pacing, seeking, looping).
**Tests:** `tests/core/test_demo_timeline.cpp`,
`tests/app/test_presentation_timeline.cpp`.

A demonstration is a scientific presentation: its steps calculate with the
application's own models, and the presentation decides how they are shown
over time. This is not a video editor. Nothing is pre-recorded, and no
number is typed in.

## The timeline

**Demo Studio > Author...** opens the selected demonstration in the authoring
workspace (RES-DEMO-028, `DEMONSTRATION_AUTHORING.md`), around a timeline in
nine lanes:

| Lane | What is on it |
|---|---|
| steps | every step, for as long as it is shown |
| camera | camera steps and shots (RES-DEMO-024), and the camera moves of playback segments |
| simulation | calculations (`run`, `workflow`, `python`, `wait`, a wave experiment's or a bell's or pendulum's preparation) and played segments of simulated time (also `playback`, RES-DEMO-027) |
| visualization | changes of what is drawn (`visualization`, `layers`, results shown) |
| annotations | labels, arrows, leader lines, highlights, boxes, markers, equations, legends, title cards |
| graphs | panels with plots and tables shown or arranged; a `playback` step's graph |
| callouts | numerical callouts and physical quantities |
| narration | what each step says, with its delay and its clip or reading time |
| markers | recording markers |

Each item starts and lasts as planned: a camera shot's seconds, a segment's
playback, the narration (its clip, or a reading time when no clip is known),
a fixed pace, a transition, an annotation's time. A wait whose length only
the run decides (a calculation, the presenter, a condition) is **open**: it
is drawn with a ragged end at its least length.

**Controls:** Play (the sequence as edited, the presenter at the controls),
Pause, Stop, Restart, Loop (start again each time the presentation
completes), + and - or Ctrl+wheel (zoom). Click or drag on the timeline to
scrub. The step at that time is selected; during a run, an earlier step is
shown again, as Back does. Nothing is calculated again, and steps not yet run
cannot be reached ahead of the run. During a run the red playhead follows
it.

**Editing the selected step:** its duration (a fixed pace; 0 gives it back its
own pace), its pace, its place in the sequence, its scene transition and when
each annotation shows. Every change is checked like a sequence file and
refused with the reason. A step never moves before a result it shows, and
the project opens first. **Save Sequence As...** writes the edited sequence
as a sequence file.

## Pacing (`pace`)

| Mode | The presentation goes on |
|---|---|
| `auto` (default) | when the step's action is done (and its narration, when the narration sets the pace) |
| `fixed`, `seconds` | after the step has been shown for at least that long |
| `presenter` | when the presenter presses Next (an unattended run goes on) |
| `condition`, `until` | when the condition holds; `until` uses the checks of `expect` (`object`, `minModes`, `minCandidates`, `acousticResults`, `consoleContains`, `patternContains`, `undoAvailable`, `revisions`), re-checked whenever a calculation, the scene or the document changes |
| `calculation` | when every running calculation has finished, whoever started it |

`"pace": "presenter"` is short for `{"mode": "presenter"}`. After the
action, the engine waits in this order:

1. the condition or the calculations;
2. the least time the step is shown: its fixed pace, its transition, its
   timed annotations, and its narration when the narration sets the pace;
3. the presenter.

The step's time limit (`timeoutSeconds`) bounds every wait. A condition
that never holds fails the step and names what it waited for. Run steps
wait for their own calculations as before (RES-DEMO-004), and `pause`
remains a user-triggered pause. A demonstration therefore never goes on
before a calculation it needs has finished.

## Scene transitions (`transition`)

`{"kind": "dissolve" | "fade", "seconds": 0..30, "easing": "smooth",
"color": "#000000"}` on a step. A dissolve fades the picture as it was into
the step's picture. A fade covers the picture with the colour over the first
half and uncovers the step's picture over the second. Only the picture is
blended: no dataset, layer, colour map, visibility or camera is
interpolated, and the step's own state is exactly what is shown at the end.
Use a transition for a layer, colour-map, geometry, graph or scene change.
Use a camera shot (RES-DEMO-024) for camera moves. A step is shown for at
least its transition's length. On the frame clock the transition moves one
frame's time per frame.

This `transition` is the step's. A camera step's own `params.transition`
(cut, blend, fly) is how its shot moves.

## Annotations (`annotations`)

| `kind` | Needs | Draws |
|---|---|---|
| `callout` (default) | `text` | a numbered marker with its label |
| `label` | `text` | a text box |
| `arrow` | `to` | an arrow from the anchor to `to` ([x, y] in fractions of the anchor, [x, y, z] in metres, or an object's name), with its text at the tail |
| `leader` | `text`, `to` | a label with a line to what it names |
| `highlight` | `width` (and `height` on the screen) | a rectangle centred on the anchor, or in the world a sphere of radius `width` m |
| `box` | `object` | the object's bounding box, its twelve edges |
| `marker` | a world anchor | a crosshair, with its coordinates in metres |
| `value` | `value` {`step`, `pointer`}, `unit` | "text = number unit": the number an earlier step of this run recorded at that JSON pointer, with `digits` significant digits (3) |
| `quantity` | `text`, `unit` | a physical quantity's name and unit, with its computed `value` when it has one |
| `equation` | `text` | the equation as typeset text |
| `legend` | `legend` [[colour, label], ...] | swatches and labels, `text` as the title |
| `title` | `text`; `subtitle` (optional) | a title card over the picture: the title large, its subtitle beneath, on a translucent band across the anchor at `y` (window or viewport only). Text only: the picture under it is the step's own (REQ-CHAT-20261206-009) |

**Anchors:** `window` or `viewport` (`x`, `y` as fractions), or `world`
(`point` [x, y, z] in metres, or `object`, a scientific object of the scene by
name or id). A world annotation is drawn where the camera shows it, frame
after frame, also during camera moves. **Time:** `at` (seconds into its
step), `seconds` (0: until the step ends), `fadeIn` and `fadeOut`. On the
frame clock these are counted in frames. **Colour:** `color` (#rrggbb).

A number is never typed in: a value reads a result the run recorded before
the step. A missing number, or an object the scene does not show, fails the
step with the reason.

## Limitations

- Scrubbing reaches only steps already run (steps ahead would have to
  calculate); the timeline shows the rest as planned.
- Equations are typeset text. There is no LaTeX renderer.
- An annotation is drawn over the window. In the world it follows the
  camera's projection, but it is not hidden behind geometry (no depth test).
- Parametric transitions (a layer's opacity, threshold or density changing
  over time) are the visualization choreography's `animate` and `spotlight`
  (RES-DEMO-026, `VISUALIZATION_CHOREOGRAPHY.md`).
- The timeline's own edits are timing, pacing, order, transitions and
  annotation times. Steps, their content, annotations, camera keys, notes and
  the profile are edited in the authoring workspace around it (RES-DEMO-028,
  `DEMONSTRATION_AUTHORING.md`).
