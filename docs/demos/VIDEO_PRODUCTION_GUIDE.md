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
| `<demo id>.srt` | the narration as SubRip subtitles on the video's clock |

**What is in a frame.** The window as the application drew it: the 3D
viewport, the plots, tables and numerical panels that are on screen, the
narration and a step's callouts. Views shown beside one another are captured
together. `frames/frames.json` lists the views visible in each frame
(`viewport` and the panels by name), whether the narration was on screen and
how many callouts. Camera moves and visualization changes are captured as the
viewport draws them, at the capture rate.

**Timing.** A frame is placed at the time it was captured and a clip at the
time its step began, so voice and picture agree even when a busy step delayed
a capture. Check a recording on the machine that made it: a loaded machine
captures fewer distinct frames.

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
  step's outcome, result and time, screenshots and notes.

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
