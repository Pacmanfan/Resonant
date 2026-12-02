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
for failure, never a reason for success), `onFailure` (`stop` or `continue`),
optional `notes` and `screenshot`, an optional `caption` and an optional
`narration`.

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
instead.)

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

## Actions

| Action | Parameters | Does |
|---|---|---|
| `open-project` | `path`, `copyToRunDirectory` | opens a project (a copy in the run folder when asked) and records its SHA-256 and solver settings |
| `workspace` | `panel`, `tab`, `docks` (only these shown), `windowSize`, `dockHeights`, `dockWidths` | arranges the window |
| `select` | `object` (id or name) | selects it |
| `camera` | `preset` (front, top, right, iso, reset, frame-all, frame-selection), `yaw`, `pitch` (degrees), `distance`, `zoom`, `target`, `grid`, `axes` | sets the view |
| `visualization` | `domain` (acoustics, mechanics, em), `quantity`, `animate` | sets what is drawn |
| `run` | `what`: `acoustics.field` (region), `acoustics.focus` (array, target), `full-wave` (region), `mechanics.modal / harmonic / transient / static` (structure), `em.analyse / em.pattern` (object, show3d), `em.array` (object), `optimization` (problem), `experiment` (experiment; never authorized) | runs through the panel and waits |
| `show` | `panel`, `tab`, `domain`, `result`, `item`, `pattern3d` | shows a panel, tab or result (a mode shape) |
| `project-action` | `id` (a workflow action), `params` | one undoable change of the project |
| `workflow` | `id`, `parameters` | runs a workflow template, applies its result |
| `experiment-data` | `op` (`import-touchstone` with `file`, `compare`), `experiment` | imports labelled data, compares with the simulation |
| `promote` | `candidate` (`best` or an id) | promotes an optimization candidate |
| `python` | `code` (`${runDirectory}` is replaced), `label`, `sendProject` | runs code in the console's worker |
| `help` | `topic` | opens a help topic |
| `capture` | `name`, `target`, `size`, `open`, `annotations`, `directory`, `page` | writes a screenshot (and an annotated copy) |
| `pause` | `text` | narration without an action: waits for Next (or holds for the narration's duration when the run follows the narration) |
| `presenter` | `on` | presenter mode on or off |
| `expect` | the checks | checks the state |
| `export` | `method` (a read-only method of the automation contract, `Service/Method`), `request` (its JSON), `file` (a plain name in the run folder) | writes the response as JSON into the run folder; the manifest lists the file with its SHA-256. A method that changes the project is refused |
| `animate` | `op` and its parameters, for the project's wave experiment (`docs/demos/LIVING_WAVE_ENGINE.md`): `prepare` (`backend`: project, cpu, cuda or fastest; `frequencyScale`; `wait`: false starts the calculations in the background and ends the step; `cache`: false refuses the session's cache) calculates every configuration without a current result, the one shown first ahead of the others, taking a result of exactly the same configuration from the session's cache; `await` (`configurations`: ids or roles, all by default) waits until those have current results and records where each came from; `move` (`seconds`, `camera`) eases the camera without needing a result; `present` (`mode`: cinematic, engineering, analytical; `quantity`: pressure, peak, exposure; `layout`: single, side-by-side; `configuration`; `materialOpacity`; `field`; `cutAway`; `crossSection`; `choreography`; `timeMs`, `timeFraction` or `timeEvent`; `camera` with `yaw`, `pitch`, `distance`, `target`) sets what is shown; `play` (`seconds` of playback; `fromMs`/`toMs`, `fromFraction`/`toFraction` or `fromEvent`/`toEvent`; `camera`; `backwards`: true to allow a span that runs back in time) plays a piece of simulated time while the camera eases to the pose, and waits for it; `export` (`file`) writes the experiment's report into the run folder; `expect` (`maxEnergyResidual`) checks that both runs are current, comparable and passive; `close` leaves the presentation | events are what the run recorded: `start`, `end`, `target-peak`, `arrival:<probe object id>`. While frames are captured, each frame advances the presentation by the time since the previous frame (the time the video holds it), so a recording plays at the rate the overlay states. An exported report is listed in the manifest with its SHA-256 |
| `layers` | `op` of the visualization workspace (`docs/visualization/DEMOS.md`): `import` (the application's results as datasets), `add` (`layer`: a layer of `resonant.vis-layers`), `update` (`layer`, `set`: fields of the layer), `technique` (`layer`, `technique`), `visible` (`layer`, `visible`), `move` (`layer`, `index`), `remove` (`layer`), `clear`, `preset` (`preset`, `datasets`), `time` (`seconds`), `probe` (`at`: [x, y, z] m), `save-state` and `restore-state` (`name`), `transition` (`name`, `seconds`), `screenshot` | the step's result holds the datasets imported, the layer added, the probe's readings (values, units, sources) or the screenshot's SHA-256 digest |

## Checks (`expect`)

`object`, `minModes`, `minCandidates`, `acousticResults`, `consoleContains`,
`patternContains`, `undoAvailable`, `revisions`.

Validation refuses unknown actions, duplicate step ids, missing required
parameters, non-positive time limits and screenshot names that are not plain
`.png` file names.

## Tours (resonant.demo-tour, version 1)

`demos/tours/<id>.json` names demonstrations to be walked one after the other:
`{"format": "resonant.demo-tour", "version": 1, "id", "name", "description",
"demos": [...]}`. A stop is a demonstration id, or `{"demo", "optional",
"narration"}`. The introduction is explanatory (no number). A demonstration
named twice, an empty tour, or a missing stop that is not optional is refused.
See `DEMO_STANDARD.md`.
