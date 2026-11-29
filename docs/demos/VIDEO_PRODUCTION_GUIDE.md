# Video production guide

Resonant prepares the application for recording, and records frames of its own
window at a fixed rate. It is not a video editor: the video is assembled outside
it, and anything added afterwards is post-production, not application output.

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
- **Pacing**: `--run-demo` runs unattended (narration pauses pass). For a
  narrated take, run from Demo Studio with **Wait for Next at narration
  pauses**: each pause holds until **Next** (Space / Page Down), so narration
  sets the pace, not a timer.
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

Assemble outside Resonant, for example with FFmpeg:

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

`demos/presenter_notes/<demo>.md` holds what to say per step and each
demonstration's seven-part story (problem, configuration, calculation,
meaning, inspection, value, assumptions). Say what is synthetic (demonstration
G) and what is approximate (each profile's limitations).

## After a take

Keep the run folder with the recording. Its manifest states exactly what was
shown and with which versions, and that everything in the folder is
application output:
- the screenshots;
- the exports;
- the frames;
- the captions with their provenance.

Titles, music, graphics and voice-over added in editing are post-production.
They are not in the folder, and must not be presented as computed. Re-capture the help's screenshots
(`--capture-screenshots`) when the interface changed, so help and video match.

## Animated presentations (REQ-CHAT-20261128-182)

A demonstration with `animate` steps (the Living Wave Engine) follows the
frames while they are captured: each captured frame advances its playback
clock by exactly `1 / fps`, so the simulated time and the camera in the frames
are those of a playback at the recording rate, whatever the machine's speed.
Assemble the frames at that rate. See `docs/demos/LIVING_WAVE_ENGINE.md`.
