# Demonstration sequence format (resonant.demo-sequence, version 1)

```python
{"format": "resonant.demo-sequence", "version": 1, "id": "demo-b-acoustic-focusing", "sequenceVersion": "1",
 "name": "B. Acoustic focusing",
 "steps": [{"id": "focused", "action": "run", "description": "Field of the focused array",
            "params": {"what": "acoustics.field", "region": "ex-b-region"},
            "expect": {"acousticResults": 1}, "timeoutSeconds": 120, "onFailure": "stop",
            "notes": "what the presenter says", "screenshot": "acoustic-focal-field.png"}]}
```

Every step: a stable `id`, a `description` (shown to the presenter), an
`action`, `params`, optional `expect`, `timeoutSeconds` (default 60; a bound
for failure, never a reason for success), `onFailure` (`stop` or `continue`;
`continue` is refused on a scientific step and on a step with checks, see
"Execution" below), optional `notes` and `screenshot`, an optional `caption`
and an optional `narration`.

**Narration** (REQ-CHAT-20261128-183, `DEMO_STANDARD.md`) is what the step
says: `"narration": "One or two sentences."`, or with a recorded voice-over
`"narration": {"text": "...", "audio": "demos/audio/<demo>/<step>.wav"}`.
- The text is shown in the narration overlay and spoken.
- Its provenance is the caption's; without a caption it is `explanatory`, and
  explanatory narration holds no number.
- The recording is a `.wav` file inside the resources that must exist.
- A `pause` step without `narration` is narrated by its `text`.
- Narration is optional: a sequence without it runs as before.

**Placement and level** (REQ-CHAT-20261128-043), all optional, in the
narration object:

| Field | Meaning | Default |
|---|---|---|
| `delay` | seconds after the step begins before the narration starts | 0 |
| `pauseAfter` | seconds of silence after it before the run goes on | 0 |
| `volume` | a factor, 0 to 4 | 1 |
| `fadeIn`, `fadeOut` | seconds, at its ends | 0 |

Volume and fades are applied in a recording's sound track; a live voice is
played as it is. A `pause` step may carry `"narration": {"pauseAfter": 2}`
and keeps its own text.

**Other sounds**: `"sounds": [{"file": "demos/audio/<demo>/<name>.wav",
"label": "what it is", "offset": 0, "volume": 1, "fadeIn": 0, "fadeOut": 0}]`.
A sound is supplied material (a recording, music): the label is required and
the manifest names it as supplied. It is placed `offset` seconds after its
step begins and is heard in recordings.

A **computed sound** (REQ-CHAT-20261128-048) names `output` instead of `file`:
`{"output": "<name>.wav", "label": "what computed it", "offset": 0.3}` is a WAV
file that the demonstration's own calculation wrote into the run folder in an
earlier step of the same run (the struck bell's ringing at a listener, written
by the `bell` action's `sound` operation). The label is required; `output` is a
relative `.wav` path in the run folder; a sound is either supplied or computed,
not both. The manifest names it `computed`. It is mixed into recordings like a
supplied sound and is played in a live walk-through. A computed sound that no
earlier step wrote fails its step: it is never left out silently.

**Annotations** (REQ-CHAT-20261128-040) are callouts the step shows over the
window while it lasts: `"annotations": [{"x": 0.5, "y": 0.3, "text": "the
focus", "anchor": "viewport"}]`. `x` and `y` are fractions of the anchor
(`window`, the default, or `viewport`); each callout is a numbered marker with
its label. They go when the next step begins. (A `capture` step's
`params.annotations` are drawn into the annotated copy of its screenshot
instead.) Presentation annotations (RES-DEMO-025, `PRESENTATION_SEQUENCES.md`)
add a `kind` (label, arrow, leader, highlight, box, marker, value, quantity,
equation, legend), the `world` anchor (`point` or `object`), `to`, `width`,
`height`, `value` {`step`, `pointer`} with `unit` and `digits`, `legend`,
`color`, and the time within the step: `at`, `seconds`, `fadeIn`, `fadeOut`.
An annotation of kind `set` (`{"kind": "set", "set": "<id>", "with": {...}}`)
is an annotation set of the reusable components, replaced by its annotations
(RES-DEMO-029, `REUSABLE_COMPONENTS.md`).

**Pace and scene transition** (RES-DEMO-025, `PRESENTATION_SEQUENCES.md`):
`"pace"` is `auto` (the default), `{"mode": "fixed", "seconds": 5}`,
`presenter`, `{"mode": "condition", "until": {...checks of expect...}}` or
`calculation`; `"transition": {"kind": "dissolve" | "fade", "seconds": 1.5,
"easing": "smooth", "color": "#000000"}` blends the picture (never the data)
into the step's.

**Notes** are for the presenter. They are a text, or parts:
`"notes": {"text": "...", "talkingPoints": [...], "explanation": "...",
"keyResults": [...], "warnings": [...], "narrationSeconds": 8}`.
`narrationSeconds` is the suggested duration of the step's narration; the run
manifest records it beside the real duration and flags a narration more than
a quarter longer.

**Captions** (REQ-CHAT-20261128-011) tell the viewer what the step shows and
where its numbers come from: `"caption": {"text": "...", "provenance": "..."}`.

| Provenance | Meaning |
|---|---|
| `computed` | calculated by this run |
| `idealized` | computed with stated idealizations (2D, lumped, small angle, ...) |
| `synthetic` | generated data, never a measurement |
| `measured` | a measured file or a live acquisition |
| `explanatory` | words only, no number |

A caption without a provenance is refused. The caption shows in the status
bar during the step, so it appears in screenshots and frames. It is recorded
with the step in the run manifest.

## Camera bookmarks

A sequence may define its own camera bookmarks in `bookmarks`: a list with the
fields of `demos/cameras/bookmarks.json` (RES-DEMO-024,
`CAMERA_CHOREOGRAPHY.md`). A `camera` step names one with `bookmark`. A
sequence's own bookmark replaces a bundled or user bookmark of the same id.

## Actions

| Action | Parameters | Does |
|---|---|---|
| `open-project` | `path`, `copyToRunDirectory` | opens a project (a copy in the run folder when asked) and records its SHA-256 and solver settings |
| `workspace` | `panel`, `tab`, `docks` (only these shown), `windowSize`, `dockHeights`, `dockWidths` | arranges the window |
| `select` | `object` (id or name) | selects it |
| `camera` | `preset` (front, top, right, iso, reset, frame-all, frame-selection), `yaw`, `pitch` (degrees), `distance`, `zoom`, `target`, `grid`, `axes`; or a shot (RES-DEMO-024): `op` (move, orbit, pan, zoom, dolly, focus, bookmark, keyframes, path, fly, track), `seconds`, `transition`, `easing`, `bookmark`, `object`/`region`/`feature`, `fov`, `position`, `near`, `keys`, `path`, `through`, `targets`, `lead`, `safety` (`CAMERA_CHOREOGRAPHY.md`) | sets the view at once; a shot is checked for safety, plays (frame by frame on the frame clock) and ends the step when it has played; an unsafe shot fails the step |
| `visualization` | `domain` (acoustics, mechanics, em), `quantity`, `animate` | sets what is drawn |
| `run` | `what`: `acoustics.field` (region), `acoustics.focus` (array, target), `full-wave` (region), `mechanics.modal / harmonic / transient / static` (structure), `em.analyse / em.pattern` (object, show3d), `em.array` (object), `optimization` (problem), `experiment` (experiment; never authorized) | runs through the panel and waits |
| `show` | `panel`, `tab`, `domain`, `result`, `item`, `pattern3d`; with `panel: acoustics`, `scaleToPoint` (a probe or target id) | shows a panel, tab or result (a mode shape); `scaleToPoint` puts the displayed acoustic field on an absolute colour scale whose top is its pressure at that point (an array's focus; REQ-AUTO-20261206-002) |
| `project-action` | `id` (a workflow action), `params` | one undoable change of the project |
| `workflow` | `id`, `parameters` | runs a workflow template, applies its result |
| `experiment-data` | `op` (`import-touchstone` with `file`, `compare`), `experiment` | imports labelled data, compares with the simulation |
| `promote` | `candidate` (`best` or an id) | promotes an optimization candidate |
| `pendulum` | `op`: `prepare` (waits for the project's Resonant Pendulum calculation; its result holds every quantity), `show` (`scene`, `run`, `time`, `trail`, `camera`), `play` (`scene`, `run`, `from`, `to` in simulated s, or `sweep` with `from`, `to` in Hz; `seconds` of playback, `trail`, `camera`; waits), `export` (`file`: the report in the run folder), `close` | Demonstration N's presentation in the viewport (`RESONANT_PENDULUM_DEMO.md`, REQ-CHAT-20261128-053) |
| `fabricator` | `op`: `prepare` (`experiments`: ids, every experiment of the project by default; starts their runs in the background on a copy of the project and ends the step at once; its result lists those calculating and those ready), `await` (`experiment`, or all; waits for the runs), `show` (`experiment`; `time`: simulated s, `start`, `end` or a phase of the field program, its start; `style`: studio, engineering, cinematic, analytical; `field`: the colour map's dataset; `quantities`: the run's quantity names, or `{name, label, percent}`, for the panel; `title`, `subtitle`; `notCalculated`: false to leave out what the model does not calculate; `panel`: false for the heading alone; `hide`: the run's layer names not to draw; `camera`; waits for the run if needed), `play` (`from`, `to`: simulated s, `start`, `end` or a phase - from its start, to its end; `seconds` of playback; `camera`; `hide`; `title`, `subtitle`; waits), `close` | Demo W's presentation of the Matter Fabricator Studio's runs (`VIBRATIONAL_MATTER_FABRICATOR_DEMO.md`, REQ-CHAT-20261130-019, RES-VMF-057). A `camera` has `yaw` and `pitch` in degrees, `distance` and `target` in metres, `zoom` (the run's framing distance divided by it, never compounded) and `at` ([x, y], where the target appears as fractions of the viewport from its top left). The panel's numbers are the run's summary; a step's result holds them for `verification` (`/quantities/<name>`). While frames are captured, a play advances by each frame's time |
| `python` | `code` (`${runDirectory}` is replaced), `label`, `sendProject` | runs code in the console's worker |
| `help` | `topic` | opens a help topic |
| `capture` | `name`, `target`, `size`, `open`, `annotations`, `directory`, `page` | writes a screenshot (and an annotated copy) |
| `pause` | `text` | narration without an action: waits for Next (or holds for the narration's duration when the run follows the narration) |
| `presenter` | `on` | presenter mode on or off |
| `expect` | the checks | checks the state |
| `marker` | `name`, `description` | records a recording marker: the step, the run's time and, when frames are taken, the frame (manifest `markers`) |
| `wait` | `until`: `idle` | waits until every calculation running has finished (event-based; bounded by the step's time limit); the result says how many it waited for |
| `verify` | a numerical verification criterion: `step` (an earlier step) or `file` (a JSON file an `export` step wrote), `pointer`, `min` and/or `max`, `unit`, `description` (`DEMO_PROFILE_FORMAT.md`) | checks one number the run computed; outside its range the step fails, with the value and the range |
| `use` | `component` (a reusable component's id: a camera sequence, visualization preset, presentation sequence or data display), `with` (its parameters) | replaced by the component's steps (ids `<use>.<step>`) before the sequence is checked, laid out or run (RES-DEMO-029, `REUSABLE_COMPONENTS.md`) |
| `export` | `method` (a read-only method of the automation contract, `Service/Method`), `request` (its JSON), `file` (a plain name in the run folder) | writes the response as JSON into the run folder; the manifest lists the file with its SHA-256. A method that changes the project is refused |
| `animate` | `op` and its parameters, for the project's wave experiment (`docs/demos/LIVING_WAVE_ENGINE.md`): `prepare` (`backend`: project, cpu, cuda or fastest; `frequencyScale`; `wait`: false starts the calculations in the background and ends the step; `cache`: false refuses the session's cache) calculates every configuration without a current result, the one shown first ahead of the others, taking a result of exactly the same configuration from the session's cache; `await` (`configurations`: ids or roles, all by default) waits until those have current results and records where each came from; `move` (`seconds`, `camera`) eases the camera without needing a result; `present` (`mode`: cinematic, engineering, analytical; `quantity`: pressure, peak, exposure; `layout`: single, side-by-side; `configuration`; `materialOpacity`; `field`; `cutAway`; `crossSection`; `choreography`; `timeMs`, `timeFraction` or `timeEvent`; `camera` with `yaw`, `pitch`, `distance`, `target`) sets what is shown; `play` (`seconds` of playback; `fromMs`/`toMs`, `fromFraction`/`toFraction` or `fromEvent`/`toEvent`; `camera`; `backwards`: true to allow a span that runs back in time) plays a piece of simulated time while the camera eases to the pose, and waits for it; `export` (`file`) writes the experiment's report into the run folder; `expect` (`maxEnergyResidual`) checks that both runs are current, comparable and passive; `close` leaves the presentation | events are what the run recorded: `start`, `end`, `target-peak`, `arrival:<probe object id>`. While frames are captured, each frame advances the presentation by the time since the previous frame (the time the video holds it), so a recording plays at the rate the overlay states. An exported report is listed in the manifest with its SHA-256 |
| `layers` | `op` of the visualization workspace (`docs/visualization/DEMOS.md`): `import` (the application's results as datasets), `add` (`layer`: a layer of `resonant.vis-layers`), `update` (`layer`, `set`: fields of the layer), `technique` (`layer`, `technique`), `visible` (`layer`, `visible`), `move` (`layer`, `index`), `remove` (`layer`), `clear`, `preset` (`preset`, `datasets`), `time` (`seconds`), `probe` (`at`: [x, y, z] m), `save-state` and `restore-state` (`name`), `transition` (`name`, `seconds`), `screenshot`; and the visualization choreography (RES-DEMO-026, `VISUALIZATION_CHOREOGRAPHY.md`): `animate` (`layer`, `set`, `seconds`, `easing`), `ensemble` (`layers`, `replace`), `sync` (`time`, `source`, `allShared`, `readouts`), `spotlight` (`layers`, `dim`, `seconds`, or `off`), `compare` (`from`, `to`, `mode`, `seconds`, `labels`) | the step's result holds the datasets imported, the layer added, the probe's readings (values, units, sources) or the screenshot's SHA-256 digest |
| `playback` | scientific animation on one simulation clock (RES-DEMO-027, `SCIENTIFIC_ANIMATION.md`): `kind` `transient` (`from`, `to`, and `rate` or `seconds`; `result`), `harmonic` (`frequency`, `phase`, `phaseReference` as degrees or `{point, dataset}`, `cyclesPerSecond`, `cycles`, `amplitudeScale`, `result`, `dataset`) or `modal` (`mode` or `modes`, `result` or `dataset`, and the same phase parameters); `graph` (`dataset`, `point`, `component`); `overlay`; or `op: close` | the plan, every layer's nature and drive, the participants, what was stopped, and every frame's clock reading with each view's reading; a view that leaves the clock fails the step |

## Checks (`expect`)

`object`, `minModes`, `minCandidates`, `acousticResults`, `consoleContains`,
`patternContains`, `undoAvailable`, `revisions`.

Validation refuses unknown actions, duplicate step ids, missing required
parameters, non-positive time limits, screenshot names that are not plain
`.png` file names, camera and visualization parameters the engine does not
read, a marker without a name, a wait for anything but `idle`, and a `verify`
step that reads a later step or is not a complete criterion.

## Execution (RES-DEMO-023)

**Modes.** A run is `interactive` (the presenter at the controls),
`presenter` (the same in presenter mode), `unattended`, `recording` (frames or
a video on the wall clock) or `replay` (a recording on the frame clock: the
same configuration gives the same frames). The manifest's `mode` says which.

**States.** A run is not started, initializing (run folder, narration clips,
window and clock being prepared), ready (no step run yet), running, paused,
waiting for presenter, recording (running while frames are taken, and while
the video is assembled), completed, failed or cancelled. Only these
transitions happen:

| From | To |
|---|---|
| not started, completed, failed, cancelled | initializing (a new run) |
| initializing | ready, failed, cancelled |
| ready | running, recording, paused, completed, failed, cancelled |
| running, recording | paused, waiting for presenter, completed, failed, cancelled |
| paused | running, recording, waiting for presenter, completed, failed, cancelled |
| waiting for presenter | running, recording, paused, failed, cancelled |

The manifest's `states` lists every change with the previous state, the
seconds since the run began and the time. A change outside the table is an
engine error: it is logged and marked `"allowed": false`.

**Step operations.** Each step's `operations` in the manifest says what it
did: its primary kind first, then the others it has.

| Kind | Steps |
|---|---|
| scientific | `run`, `workflow`, `python`, `project-action`, `promote`, `experiment-data`; `animate` and `bell` `prepare`, `await`; `bell` `sound`; `pendulum` `prepare`; `fabricator` `prepare` and `await`; any action not listed here |
| visualization | `visualization`, `show`, `workspace`, `presenter`, `help`, `layers`, `playback`; the other `animate`, `bell`, `pendulum` and `fabricator` operations |
| camera | `camera` |
| data | `open-project`, `select`, `export`; `animate`, `bell` and `pendulum` `export` |
| verification | `expect`, `verify`; `animate` and `bell` `expect`; any step with `expect` checks |
| screenshot | `capture`; any step with a `screenshot` |
| marker | `marker` |
| wait | `pause`, `wait`; every step that waits for an event |
| annotation, text | a step with annotations; a step with narration or a caption |

**When a step fails:**

- the run stops: the step's jobs are cancelled and the steps after it are
  recorded as skipped;
- `failure.json` in the run folder keeps the step, its index, action,
  parameters, operations and time limit, the message, the state, the
  verification results, the project's SHA-256 and the run's log entries;
- the animations, presentations and presenter mode the run switched on are
  switched off. The project and its results stay;
- **Restart** runs the sequence again.

`onFailure: continue` lets a view, camera, screenshot, data or marker step
fail without stopping the run. The run's message then names those steps. A
sequence that sets `continue` on a calculation or a check is refused.

**Checked before a run** (RES-DEMO-028, `DEMONSTRATION_AUTHORING.md`): beyond
the file's own checks, a demonstration is checked against the installation:
the engines of its calculations (the `run` kinds are `acoustics.field`,
`acoustics.focus`, `full-wave`, `mechanics.modal|harmonic|transient|static`,
`em.analyse|pattern|array`, `optimization`, `experiment`, `computing.request`,
`adaptive.study`, `programmable.study`,
`harvester.scene|analysis|study|compare|check`,
`laboratory.import|calibrate|validate|apply|compare|report|preserve`,
`accounting.run|scene|flow`, `structure.analyze|sweep`,
`metamaterial.focus|compare`), its data files, projects and scene objects,
visualization references, the order of what its steps read, its camera
bookmarks and objects, the recording and the output folder. A demonstration
of the library with an error is not started; every run's manifest records the
report (`validation`).

## Tours (resonant.demo-tour, version 1)

`demos/tours/<id>.json` names demonstrations to be walked one after the other:
`{"format": "resonant.demo-tour", "version": 1, "id", "name", "description",
"demos": [...]}`. A stop is a demonstration id, or `{"demo", "optional",
"narration"}`. The introduction is explanatory (no number). A demonstration
named twice, an empty tour, or a missing stop that is not optional is refused.
See `DEMO_STANDARD.md`.
