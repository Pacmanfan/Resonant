# Video production guide

Resonant records its own demonstrations: one command runs a demonstration and
writes a video with the narration on screen and spoken (`DEMO_STANDARD.md`).
Everything in the video is application output. Anything added afterwards is
post-production, and is not.

## One command

```bash
resonant --run-demo demo-b-acoustic-focusing --demo-video --window-size 1920x1080 \
         --demo-output ~/recordings
resonant --run-tour standard-tour --demo-video --demo-output ~/recordings
```

| Option | Meaning |
|---|---|
| `--demo-video` | write `<run folder>/<demo id>.mp4`; narrated steps hold for their narration |
| `--demo-voice auto` / `off` | the voice (recording, else the voice command, else `espeak-ng`, else none) or on-screen narration only |
| `--demo-frames <fps>` | the frame rate (30 with `--demo-video` when not given) |
| `--run-tour <id>` | every stop of a tour, and with `--demo-video` one joined video |
| `--demo-composition workspace` / `presentation` | the whole window, or the clean layout (viewport, narration, callouts and only the panels a step shows) |
| `--demo-clock wall` / `frames` | frames taken by a timer at the time they were taken (the default), or by the frame scheduler at k / fps: the same frames on every run ("Deterministic recording") |
| `--demo-output <folder>` | where run folders are written |

**External programs**, used when installed and never bundled:

| Program | For | Without it |
|---|---|---|
| `ffmpeg` (with libx264 and AAC) | assembling the video | the frames and clips are kept, the manifest says why, the command fails |
| a voice command (`RESONANT_NARRATION_COMMAND`) | the narration's voice | `espeak-ng` is used |
| `espeak-ng` | a fallback voice | the narration is shown on screen only |
| `aplay`, `paplay`, `pw-play` or `ffplay` | live voice in a walk-through | the overlay says it is not spoken |

`RESONANT_FFMPEG`, `RESONANT_ESPEAK_NG` and `RESONANT_AUDIO_PLAYER` name a
program explicitly; the value `none` switches it off.

**What is written** into the run folder:

| File | Content |
|---|---|
| `<demo id>.mp4` | the video: H.264 picture, AAC sound, the size of the window |
| `run-manifest.json` | the run, each step's narration and voice, the video and its SHA-256 |
| `frames/` and `frames/frames.json` | every captured frame with its time, step and caption |
| `frames/video-frames.txt` | which frame the video shows when |
| `narration/NNN-<step>.wav` | each narrated step's clip |
| `sounds/NNN-<n>.wav` | a step's other sounds (supplied material, copied) |
| `narration.srt` | the narration as SubRip subtitles on the video's clock, under a name players do not load by themselves (the narration is already in the picture) |

**What is in a frame.** The window as the application drew it: the 3D
viewport, the plots, tables and numerical panels that are on screen, the
narration and a step's callouts. Views shown beside one another are captured
together. `frames/frames.json` lists the views visible in each frame
(`viewport` and the panels by name), whether the narration was on screen and
how many callouts. Camera moves and visualization changes are captured as the
viewport draws them, at the capture rate.

**Timing.** A frame is placed at the time it was captured and a clip at the
time its step began, so voice and picture agree even when a busy step delayed
a capture. On the wall clock, check a recording on the machine that made it: a
loaded machine captures fewer distinct frames. On the frame clock every frame
is rendered, however long it takes.

## Set up

```bash
resonant --run-demo demo-b-acoustic-focusing --presenter --window-size 1920x1080 \
         --demo-output ~/recordings/demo-b
```

- **Size**: `--window-size 1920x1080` (or 3840x2160 for 4K, with a matching
  display scale) gives the same frame every time. Record the window, not the
  desktop.
- **Layout**: automated runs start from the default layout and never save
  one; presenter mode leaves only the viewport and the presenter bar.
- **Pacing**: `--run-demo` alone runs unattended and at once (narration is
  shown but nothing waits). With `--demo-video`, each narrated step holds for
  its narration. For a take paced by a presenter, run from Demo Studio step
  by step with **Record a narrated video of the run** ticked.
- **Camera**: camera steps set fixed yaw, pitch and framing; no free camera
  moves happen during a run.
- **Repeatability**: the same demonstration from a clean start calculates the
  same values; the run manifest records the profile and sequence versions,
  the application version, the project's SHA-256, the solver settings, every
  step's outcome, result and time, screenshots and notes. With
  `--demo-clock frames` the frames are the same too ("Deterministic
  recording").

## Frames at a fixed rate

```bash
resonant --run-demo demo-b-acoustic-focusing --window-size 1920x1080 --demo-frames 30 \
         --demo-output ~/recordings/demo-b
```

`--demo-frames <fps>` captures the window into `<run folder>/frames/frame-NNNNNN.png`
at the nominal rate:
- **Frame size.** Every frame has the window's size at the start of the run; a
  window that changes size is scaled into it, centred.
- **Index.** `frames/frames.json` gives each frame its actual time, its step and
  the step's caption, and the manifest's `frames` entry records the rate and
  count.
- **Timing.** A busy step can delay a capture: the index gives the real times.
  Assemble at the nominal rate for a steady video, or from the times for an exact
  one.

`--demo-video` assembles them. To assemble by hand at the nominal rate
instead:

```bash
ffmpeg -framerate 30 -i frames/frame-%06d.png -c:v libx264 -pix_fmt yuv420p demo-b.mp4
```

A 60-90 second flagship needs 1 800-2 700 frames at 30 per second. The scenarios
and what each still needs are in `DEMO_SCENARIOS.md`.

## Deterministic recording (RES-DEMO-019)

```bash
resonant --run-demo demo-b-acoustic-focusing --demo-video --demo-clock frames \
         --demo-composition presentation --window-size 1920x1080 --demo-output ~/recordings
resonant --compare-demo-runs ~/recordings/<first run folder> ~/recordings/<second run folder>
```

**The frame clock.** With `--demo-clock frames` the frame scheduler takes the
frames. Frame k is at k / fps, and the next frame is taken only when the
previous one is saved:
- a calculation takes no time on the clock: the picture waits for its result;
- a narration holds its step for a whole number of frames, and a delay or a
  pause is counted in frames too;
- the Living Wave Engine's playback and the phase animation of a field move by
  one frame's playback time per frame, from phase zero at the start;
- every step is in at least one frame;
- the narration is not played aloud during the run: the clips are placed in
  the video's sound track at their times on the clock;
- rendering takes no time from a step's limit.

A machine slower than real time therefore renders the same frames, later.
Nothing is dropped: the video plays at the rate, whatever the machine's speed.
`frames: N on the frame clock (S s of picture), rendered in W s` is printed at
the end.

**The reproduction record.** `run-manifest.json` has a `reproduction` entry
with what the run depends on:

| Entry | Content |
|---|---|
| `clock` | `frames`, `wall` or `none`, the rate, what it means |
| `configuration` | the sequence (id, version, SHA-256 of its content), the profile's SHA-256, the project file and its SHA-256, composition, pacing, voice, frame size |
| `application` | name, version, Qt version, compiler, the build (a bundle's commit, else "development build") |
| `solvers` | every solver that calculated a result in the run: domain, solver id, version, number of results, backend (full-wave) |
| `datasets` | the files the run read (project, experiment data, supplied narration and sounds) with their SHA-256, and the datasets the profile names |
| `seeds` | every seed in the project, by its path |
| `camera`, `visualization` | the camera after each step that moved it; the visualization settings each step made |
| `timing` | frames, the picture's duration, the wall time it took (not compared) |
| `nondeterminism` | where another run can still differ |

On the frame clock `frames/frames.json` also gives each frame its camera, the
SHA-256 of its pixels and, while the wave experiment is shown, the simulated
time.

**Comparing two runs.** `--compare-demo-runs <first> <second>` reads both run
folders and prints what differs. It compares:
- the frames: their number, and each frame's time, step, caption, views,
  camera, simulated time and picture;
- the reproduction record, except its timing;
- each step's outcome, result and narration.

Dates, durations on the machine and speed measurements (`elapsedSeconds`,
`solverSeconds`, `cellUpdatesPerSecond`, ..., and a panel's summary line such
as `Solver time=0.031 s`) are not compared. The command
exits with 0 when the second run reproduces the first, 1 when it does not and
2 when a folder has no manifest. Recordings on the wall clock are compared
too, but their frames carry no picture fingerprint, so they are never shown to
be the same.

**What can still differ**, and is said in the record when it applies:

| Source | Why |
|---|---|
| the wall clock | frames are taken when the machine is ready |
| dates, durations, speed | they are the machine's, recorded for information |
| a panel that shows how long a calculation took, or the progress of one running in the background | its numbers change the panel's pixels |
| a `python` step | it runs the user's code |
| an experiment run | a live measurement is never the same twice |
| a full-wave calculation on the GPU | it rounds differently from the processor; the backend is recorded with each result |
| a configured voice engine | it may speak a line differently each time it synthesizes it; a cached line is the same clip |
| the starting state | the first frame shows the window as the run found it: start from a fresh application, as `--run-demo` does |

Object ids that a step creates are random, and never part of a result.

## Exported numbers

`export` steps write the numbers a video shows, as JSON in the run folder: the
response of a read-only automation call (results, ledgers, comparisons). The
manifest lists each file with its SHA-256, so a figure in a video can be traced
to the run that produced it.

## Narration

Each step's `narration` in the sequence is what is shown and spoken
(`DEMO_STANDARD.md`). `demos/presenter_notes/<demo>.md` holds the presenter's
own notes and each demonstration's seven-part story. Say what is synthetic
(demonstration G) and what is approximate (each profile's limitations).

## After a take

Keep the run folder with the recording. Its manifest states exactly what was
shown and with which versions, and that everything in the folder is
application output:
- the screenshots;
- the exports;
- the frames;
- the captions with their provenance;
- the narration clips a voice engine synthesized, and the video.

A recorded voice-over is supplied material: it is copied into the folder and
the manifest names it as recorded.

Titles, music, graphics and a voice-over added in editing are post-production.
They are not in the folder, and must not be presented as computed. Re-capture the help's screenshots
(`--capture-screenshots`) when the interface changed, so help and video match.

## Animated presentations (REQ-CHAT-20261128-182, REQ-CHAT-20261129-001)

A demonstration with `animate` steps (the Living Wave Engine) runs on the
video's clock while frames are captured: each captured frame advances its
playback clock by the time since the previous frame, which is how long the
video holds that frame. One second of the video is then one second of
playback, segments last as long as the sequence says, and the rate the overlay
states is the video's. A machine that captures slowly gives fewer distinct
frames, not a slower wave. See `docs/demos/LIVING_WAVE_ENGINE.md`.
With `--demo-clock frames` (RES-DEMO-019) every frame is rendered instead:
frame k is at k / fps and the playback moves by exactly `1 / fps` per frame,
so no state is skipped, however slowly the machine draws.
