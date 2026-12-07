# ADR-000339: LumaForge records its demonstrations with a recorder of its own, on the core's recording and narration planning

**Status:** ACCEPTED
**Date:** 2026-12-07
**Requirements:**
- `docs/requirements/lumaforge.md` RES-LUMA-040;
- `docs/requirements/automation.md` RES-DEMO-020 (the recorded set, the gallery, the published copies).

**Request:** REQ-CHAT-20261207-003 (the owner: "complete the COMPUTATIONAL OPTICAL DESIGN, DIFFRACTIVE ENGINEERING & MICROFABRICATION videos and post them").
**Builds on:**
- ADR-000246 (narration and video: planning in the core, the application runs the tools);
- ADR-000337 (LumaForge, a standalone application: decision 2, dependencies in one direction;
  decision 5, reusable additions go to shared libraries);
- ADR-000338 (decision 9, the Demo Studio).

## Context

Resonant records each of its demonstrations as a narrated video
(`resonant --run-demo <id> --demo-video`). The nine LumaForge demonstrations of the second
prompt had no video: LumaForge had no recorder, and its demonstrations had no narration.

Three facts shaped the decision:
- **Resonant's recorder cannot be used.** Its driver (`DemoController`) is built on Resonant's
  main window, its jobs, panels and 3D view, and it lives in `src/app`. LumaForge may not use
  `src/app` (ADR-000337, decision 2).
- **Half of the recorder is already shared.** The planning is in the core, without Qt: the frame
  list and the encoder's arguments (`demo/Recording.h`), the subtitles, the recording profiles,
  and the voice (`demo/Narration.h`: which engine speaks, the voice command, the length of a
  clip). LumaForge links the core.
- **A LumaForge demonstration is not a sequence of steps.** It is one calculation with a
  definition (`demo.json`) and a window that shows the result. There is nothing to play back; a
  video has to be told.

## Decision

1. **LumaForge has a recorder of its own**, `DemoRecorder` in `src/lumaforge/app`, started by
   `lumaforge --record-demo`. It uses the core's planning for everything the core plans, and
   runs the tools itself (the voice command or espeak-ng, ffmpeg, ffprobe), as Resonant's
   application does. Nothing of `src/app` is used, and no file of LumaForge takes the name of a
   header there.
2. **The video is the Demo Studio window.** The recorder puts the real window on a stage of the
   recording profile's size, with a narration bar under it, and drives it as a user would: it
   chooses the demonstration, presses *Run the demonstration*, and scrolls to each part. A title
   card and a frame around the part being described are the only things it adds, and they hold
   no result.
3. **A presentation tells the video.** `presentation.json`, beside `demo.json`, lists the steps
   (title, explanation, settings, run, a view, criteria, measurements, details) with one narration
   line each. It is read and checked by the model library (`DemoPresentation`, no Qt).
4. **No number in a narration is typed.** A line names what it states (`{value:...}`,
   `{measurement:...}`, `{criterion:...}`, `{parameter:...}`), and the recorder fills it from the
   run. A typed digit, and a result named before the run, are refused when the file is read.
5. **Spoken before, checked after.** The voice needs the finished lines before the recording
   starts, so the demonstration is calculated once beforehand and the lines are filled from
   that calculation. The run that is recorded is then compared: every line is filled again from
   it, and a line that differs from what was spoken fails the recording.
6. **The run is shown in real time, the rest on the frame clock.** While the calculation runs,
   frames are stamped with the time they were taken, so the video shows how long it took.
   Everything else is counted in frames: a hold lasts as long as its narration, and a scroll is
   drawn frame by frame. A still picture is captured once and held (the core's frame list
   repeats it), so a recording takes little longer than the calculation and the voice.
7. **One set of videos.** The run folder and its manifest have the shape Resonant's have
   (`status`, `video` with its check, `narration`, `steps`), so the same script records and
   indexes them and the same gallery plays them. A LumaForge video is told apart by its id
   (`lumaforge-<letter>-<demonstration>`) and its section in the gallery.

## Alternatives considered

- **Port the demonstrations to Resonant's Demo Studio.** Rejected: they belong to LumaForge's
  window and its engine operations, and Resonant has no panel that shows them.
- **Move Resonant's recorder into a shared widget library.** ADR-000337 foresees a shared widget
  library "when both applications need the same widget". Rejected for now: the driver is
  bound to Resonant's window through thousands of lines, and what the two recorders share (the
  planning) is shared already. The two small duplications are stated under *Consequences*.
- **Draw a presentation for the video** (enlarged views on a canvas of its own). Rejected: a
  video of the application has to show the application.
- **Type the numbers into the narration and check them afterwards**, as Resonant's sequences do.
  Rejected: a placeholder cannot go stale when a model changes.

## Consequences

- LumaForge gains `--record-demo`, and each demonstration a `presentation.json`.
- The check of the video with ffprobe, and the running of the voice command, exist twice: in
  Resonant's `DemoController` and in LumaForge's `DemoRecorder`. Both are short. Moving the
  interpretation of ffprobe's answer into the core is a possible later step.
- A recording computes the demonstration twice (the slowest takes about twenty seconds).
- The run step is not reproducible frame for frame: it follows the wall clock.
- The voice set-up stays outside the repository, as for Resonant's videos (`DEMO_STANDARD.md`,
  "Voice").
