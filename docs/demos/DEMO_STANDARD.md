# The demonstration standard

Every demonstration of Resonant is given the same way (RES-DEMO-013..016,
ADR-000246):

1. it is **narrated**: its steps say what is happening, in one text per step;
2. it can be **walked live** in the application, step by step, with the
   narration on screen, Next, Back and Pause, and a voice when there is one;
3. it can be **recorded with one command** into a video in which the narration
   is both on screen and spoken;
4. it can be a stop of a **tour** of several demonstrations, live or recorded;
5. it stays **honest**: everything shown is calculated by the application
   while it runs, and the narration says where each statement comes from.

A demonstration that is not narrated is not finished.

## Narration

A step of a sequence (`DEMO_SEQUENCE_FORMAT.md`) may say something:

```python
{"id": "focused", "action": "run", "params": {"what": "acoustics.field", "region": "ex-b-region"},
 "narration": "With the new phases, the field is calculated again.",
 "caption": {"text": "Field calculated in this run: free field, ideal point-source elements",
             "provenance": "idealized"}}
```

- The **text** is the single source of what is shown and of what is spoken.
  Write one or two plain sentences, as you would say them.
- The **provenance** of the statement is the step's caption's: `computed`,
  `idealized`, `synthetic`, `measured` or `explanatory`. A narrated step
  without a caption is explanatory.
- **Explanatory narration holds no number.** A number belongs to a step whose
  caption says where it comes from, and it is the number that step shows. The
  loader refuses a digit in explanatory narration.
- A step that **calculates** (`run`, `python`, `promote`, `experiment-data`)
  and is narrated carries a caption that is not explanatory.
- **Synthetic data is called synthetic** in the narration and in the caption.
- The first step introduces the demonstration; every simulation is narrated.

`DemoNarration.EveryBundledDemonstrationIsNarratedHonestly` checks these rules
for every demonstration in `demos/`.

## Live walk-through

Demo Studio (Tools > Demo Studio) runs a demonstration with the narration in an
overlay along the bottom of the central view (the 3D view between the panels;
no panel covers it and it covers none, RES-DEMO-013):

- the provenance tag and the step's caption;
- the demonstration and the step ("step 4 of 11");
- which voice speaks ("voice: recorded", "voice: synthesized (engine)" or
  "text only");
- the text;
- **Back**, **Pause** and **Next** (Page Up and Page Down).

**Narration** chooses what sets the pace:

| Pace | What happens |
|---|---|
| Step by step | each narrated step runs, then waits for Next |
| Follow the narration | each narrated step holds for its narration's duration, then goes on by itself |
| Presenter pauses only | only `pause` steps wait (as before the standard) |

- **Next** also cuts a narration short and goes on from a pause.
- **Back** shows the previous narrated step again. Its view actions
  (workspace, selection, camera, visualization, shown panel, help) run again.
  A calculation is not repeated and nothing is un-computed: results calculated
  later stay calculated. The run manifest records each Back.
- **Speak the narration** plays each step's clip (see Voice).
- **Presenter mode** keeps working: the presenter bar shows the step's
  instruction and notes; the overlay shows the audience's narration.

## Recorded walk-through

```bash
resonant --run-demo demo-b-acoustic-focusing --demo-video --demo-output <folder>
resonant --run-tour standard-tour --demo-video --demo-output <folder>
```

One command runs the demonstration and writes `<run folder>/<demo id>.mp4`:

- **Picture.** Frames of the application's own window, with the overlay and
  the status bar's caption in them. Nothing is drawn afterwards.
- **Sound.** Each step's clip, at the time its step began.
- **Pacing.** A narrated step holds for the duration of its narration, so the
  voice never runs ahead of the picture. A calculation that takes longer than
  its narration is shown for as long as it takes.
- **Composition.** `--demo-composition presentation` records the clean
  layout: the viewport, the narration, callouts and only the panels a step
  shows. The default records the whole window.
- **Callouts.** A step's `annotations` point at things on screen with numbered
  markers and labels; they are part of the picture.
- **Assembly.** The application runs `ffmpeg` (H.264 and AAC in an MP4). The
  run is reported finished when the video is.
- **Manifest.** `run-manifest.json` records each step's narration (text,
  provenance, source, engine, duration, start time), the run's voice statement
  and the video (file, duration, size, SHA-256, the encoder's arguments).

`--demo-voice off` records the narration on screen only. `--demo-frames <fps>`
sets the frame rate (30 by default with `--demo-video`). The command fails
when the demonstration fails or the video could not be written; the manifest
says why, and the frames and clips stay in the run folder.

Details and settings: `VIDEO_PRODUCTION_GUIDE.md`.

## Voice

The voice of a step comes from the first source that applies:

| Order | Source | How |
|---|---|---|
| 1 | a recording of the step | `"narration": {"text": "...", "audio": "demos/audio/<demo>/<step>.wav"}` |
| 2 | the configured voice command | `RESONANT_NARRATION_COMMAND`, named by `RESONANT_NARRATION_ENGINE` |
| 3 | `espeak-ng` | when it is installed |
| 4 | none | the narration is shown on screen only |

The manifest states the source of every step, the engine by name, and the
reason when there is no voice or a source fell through. Nothing is skipped
silently, and no voice is required: a demonstration runs without one.

**A recording** is a WAV file of a person reading exactly the step's text. It
is supplied material: the manifest names it as recorded, not as application
output. A recording that is named but missing is an error when the
demonstrations are loaded.

**The voice command** connects any speech engine installed on the machine:

```bash
export RESONANT_NARRATION_ENGINE=<a name for the manifest>
export RESONANT_NARRATION_COMMAND='<program> <arguments with {text} and {out}>'
# or, for an engine that is slow to start, all new lines in one start:
export RESONANT_NARRATION_COMMAND='<program> <arguments with {batch}>'
```

- `{text}` is one narration and `{out}` the WAV file to write; `{batch}` is a
  file with `<out file><TAB><text>` per line, written in the run's folder (runs at
  the same time each have their own).
- The command line is split into words (quotes group words) and run without a
  shell: the narration text is passed as it is and never interpreted.
- Each line an engine has spoken is kept in the user's cache folder (or
  `RESONANT_NARRATION_CACHE`) by engine and text. Running a demonstration
  again speaks only the lines that changed.
- The engine, its model and its output are yours and stay outside the
  repository. Do not commit a voice model, a reference recording or generated
  speech.

`tools/narration/xtts_voice.py` is a voice command for a **local Coqui XTTS
voice**:

```bash
export RESONANT_NARRATION_ENGINE=coqui-xtts
export RESONANT_NARRATION_COMMAND='python3 tools/narration/xtts_voice.py --model-dir <model folder> --speaker <voice> --batch {batch}'
```

It needs Python 3 with the Coqui `TTS` package, NumPy and an installed model;
Resonant installs none of them. It speaks one line at a time (an 8 GB GPU is
enough) and trims the silence XTTS puts before a sentence. It can also:
- apply a text filter (`--text-filter`);
- run a further command on every clip (`--post-command "<program> {in} {out}"`);
- run one command on all of a run's clips (`--post-batch-command "<program>
  {indir} {outdir}"`).

The last two are where a voice-conversion stage is chained. The batch form starts the
conversion model once, after the speech model has released the GPU.
`--post-batch-pad <seconds>` adds silence before and after each clip for the
conversion and cuts it off again. Without it, a conversion model can blur a clip's
first or last word.

Parallel recordings can share one GPU by taking turns: start the command under
`flock <lock file>`.

The demonstration videos are narrated by the owner's fine-tuned XTTS v2 voice
through an RVC voice-conversion model (`DEMO_VIDEOS.md`). XTTS v2 models are under the Coqui Public Model License,
which allows non-commercial use only: that licence is a condition of using
this engine, and what it speaks may be published only within it.

**What a synthetic voice is.** Speech generated from the narration text for
the run. It is not a measurement and not a live human recording, whichever
engine made it and whoever's voice the model was trained on; the manifest says
so. `espeak-ng` is robotic and is the fallback, not the intended voice.

**Live voice** needs an audio player (`aplay`, `paplay`, `pw-play` or
`ffplay`, or `RESONANT_AUDIO_PLAYER`). Without one the overlay says the
narration is not spoken.

## Sound, subtitles and notes

- **Tracks.** A narration is given by the presenter (no voice), by a recorded
  or imported file, or by a local generating engine; see Voice. No cloud
  service is used.
- **Placement.** `delay`, `pauseAfter`, `volume`, `fadeIn` and `fadeOut` in
  the narration object place and level it (`DEMO_SEQUENCE_FORMAT.md`). The
  step holds for the delay, the narration and the pause.
- **Other sounds.** `sounds` on a step are either supplied WAV files (the
  recording of a bell, say), each labelled with what it is, or a **computed
  sound**: a WAV file the demonstration's own calculation wrote into the run
  folder in this run (the struck bell's ringing at a listener,
  REQ-CHAT-20261128-048), labelled with what computed it. Both are heard in
  recordings; a computed sound is also played in a live walk-through. The
  manifest names each as `supplied` or `computed`: a supplied sound is never
  presented as something the application computed, and a computed sound is
  never a supplied file. A computed sound that the run did not write fails its
  step.
- **Subtitles.** A recording, and any run that follows its narration, writes
  `narration.srt` (SubRip) beside the video: each narration from when it
  began to when it ended. A recorded tour writes one for the whole tour. The
  file is never named after the video. A player such as VLC loads
  `<id>.srt` or `<id>.subtitles.srt` beside `<id>.mp4` by itself, and would
  draw the narration a second time, large, over the picture that already
  shows it.
- **Notes.** Presenter notes may come in parts (talking points, explanation,
  key results, warnings, suggested narration duration). They are shown to the
  presenter in Demo Studio and behind **Notes** in the presenter bar, and are
  never in the overlay, the voice or the subtitles.

## Tours

A tour is a list of demonstrations (`demos/tours/<id>.json`):

```python
{"format": "resonant.demo-tour", "version": 1, "id": "standard-tour", "name": "The Resonant tour",
 "demos": [{"demo": "demo-a-overview", "narration": "Welcome to the Resonant tour. ..."},
           "demo-b-acoustic-focusing",
           {"demo": "demo-i-electric-bell", "optional": true, "narration": "Finally: the electric bell."}]}
```

- Each stop is an ordinary run in the tour's folder, with its own manifest
  and, when recording, its own video. The tour adds one first step that
  introduces the stop (its `narration`, or the demonstration's name).
- An **optional** stop whose demonstration is not installed, or is planned,
  is passed and `tour-manifest.json` says why. A missing stop that is not
  optional is an error.
- A stop that fails or is stopped ends the tour.
- Recorded, the stops' videos are joined into `<tour id>.mp4`; nothing is
  added between them.
- Live: choose the tour in Demo Studio and press **Run Tour**.

`standard-tour` walks every bundled demonstration; demonstrations that are
still being written are optional stops.

## Checklist for a new demonstration

1. Profile and sequence as in `DEMO_PROFILE_FORMAT.md` and
   `DEMO_SEQUENCE_FORMAT.md`.
2. `narration` on the first step, on every simulation and wherever the
   audience needs words; captions with provenance on every step that states a
   result.
3. No number in explanatory narration; synthetic data called synthetic;
   idealizations named in the caption.
4. Walk it live, step by step, and with Back.
5. Record it: `--run-demo <id> --demo-video`. Watch the video.
6. Add it to a tour.
7. Do not write a second overlay, voice or recorder: extend this one.

## Limits

- Frame timing follows the wall clock: a frame is placed in the video at the
  time it was captured. A slow machine gives fewer distinct frames, not a
  faster or slower video. A controlled frame scheduler is planned
  (REQ-CHAT-20261128-041).
- Back does not undo. It is a way to look and listen again.
- The loader checks that explanatory narration holds no number. Whether a
  stated number is the one the step computed is a matter of review.
- Volume and fades shape a recording; a live voice and a step's other sounds
  are not levelled live. Supplied sounds are not played live; computed sounds
  are, through their own player beside the voice.
- Subtitles are a separate `.srt` file; they are not embedded in the video.
- Recording profiles, the checked video, diagnostics and the presentation
  package: `VIDEO_PRODUCTION_GUIDE.md` (RES-DEMO-020). The profiles are
  validated on one machine only (its table).
- The video is as large as the window. Set the window size for the format you
  need (`--window-size`), and check the result: a size is not claimed as
  supported until a recording at that size was watched.
