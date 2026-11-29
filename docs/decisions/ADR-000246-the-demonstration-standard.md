# ADR-000246: The demonstration standard: narrated live walk-through, voiced video, tours

**Status:** ACCEPTED
**Date:** 2026-11-28
**Request:** REQ-CHAT-20261128-183
**Requirements:** `docs/requirements/automation.md` RES-DEMO-013, RES-DEMO-014, RES-DEMO-015, RES-DEMO-016.

**Builds on:**
- ADR-000215 (Demo Studio: profiles, sequences, presenter mode, run manifests);
- ADR-000240 (captions with provenance, exports and fixed-rate frames).

## Context

The owner asked for a live walk-through in the program and for pre-recorded,
voiced walk-throughs with the narration on screen, as the standard every
demonstration follows, across several demonstrations in a row.

Demo Studio already ran sequences, paused for a presenter, showed a caption in
the status bar and captured frames. What was missing:
- narration as data of a step, shown where an audience can read it;
- a way back as well as forward;
- any voice;
- a video (frames were assembled by hand, outside the application);
- several demonstrations in one sitting.

## Decision

**One system, extended.** The demonstration data (`src/core/demo`), the
controller (`DemoController`) and Demo Studio are extended. There is no second
player, recorder or script format.

**Narration is one text per step.** `narration` (a string, or `{text, audio}`)
is the single source of the overlay and of the voice. A `pause` step's text
counts as its narration, so older sequences are narrated without a change.

**Provenance is the caption's.** The narration carries the provenance of the
step's caption; without a caption it is explanatory. One rule is checked by
the loader: explanatory narration holds no number. Whether a number that is
stated is the one the step computed stays a matter of review, and the
provenance tag stays on screen so a viewer can tell what kind of statement it
is.

**The overlay is a widget of the main window.** It is drawn by the
application over its own window, so a screenshot, a frame and a video show it
as the audience saw it. It is hidden while a `capture` step takes a
screenshot for the help.

**Pacing is a mode of the run, not of the sequence.**
- none: as before (tests and automation stay fast);
- wait for Next: every narrated step waits for the presenter;
- follow the narration: every narrated step holds for its narration's
  duration (the clip's length, or a reading time when there is no clip).

A step's action runs first; the hold begins when the step begins and ends no
earlier than its narration.

**Back does not undo.** It moves the walk-through to an earlier narrated step:
view actions (workspace, select, camera, visualization, show, help, presenter)
run again, anything that calculates or changes the project does not, and
nothing is un-computed. The manifest records every Back.

**Voice is a source chosen per step:** a recorded WAV named by the step, else
the configured voice command, else `espeak-ng` when it is on the PATH, else
none. The choice, the engine's name, the file, the duration and the reason are
recorded per step, and the run states what was used. Recorded files are WAV so
their duration is read without another tool.

**The voice command is the user's, not the application's.** The owner asked
for the narration in a particular locally installed voice (a Coqui XTTS
model). A model of a voice is private data, large, and under its own licence,
so the application knows nothing about it: it runs a command line the user
configures (`RESONANT_NARRATION_COMMAND`, with `{text}` and `{out}`, or
`{batch}` for a list so a slow engine starts once) and names the engine in the
manifest by `RESONANT_NARRATION_ENGINE`. The command is split into words and
run without a shell, so narration text is never interpreted.
`tools/narration/xtts_voice.py` is one such command, for a local Coqui XTTS
model; it can run a further command on each clip, which is where a
voice-conversion stage is added. No model, reference clip or generated speech
is in the repository, and no path of them is written into a manifest.

**Spoken lines are cached** by engine and text in the user's cache folder: a
neural engine takes seconds per line and gigabytes of memory, and a recording
is re-run many times. The same text from the same engine is the same clip, and
the manifest says when a clip came from the cache.

**A voice that fails falls through, and says so.** When the configured engine
does not speak a line, the step records why and `espeak-ng` (or no voice) is
used for it. `espeak-ng` is robotic; it is the fallback, not the standard.

**The video is assembled by `ffmpeg`, run by the application.** Frames are
placed at the times they were captured, and each clip at the time its step
began, so picture and voice agree without assuming the capture kept its rate.
`src/core/demo/Recording` builds the frame list and the command from the frame
index and the clips; the controller runs it after the run and before the run
is reported finished. A missing encoder is a stated result and a failed
command, not a silent omission.

**A tour is a list of demonstrations.** Each stop is an ordinary run with its
own folder, manifest and video, introduced by a narrated step the tour adds. A
recorded tour joins the stops' videos into one. Optional stops let a tour name
a demonstration that is still being written.

**Nothing is installed or bundled.** `ffmpeg`, `espeak-ng` and a voice engine
are used when present: found on the PATH or named by `RESONANT_FFMPEG`,
`RESONANT_ESPEAK_NG`, `RESONANT_AUDIO_PLAYER` and `RESONANT_NARRATION_COMMAND`.

## Consequences

- A demonstration is not complete under the standard until its steps are
  narrated; the bundled ones are, and a test keeps it so.
- The run folder now also holds narration clips and a video. Synthesized
  clips are application output; a recorded voice-over is supplied material and
  is named as such in the manifest.
- Live voice needs an audio player (`aplay`, `paplay`, `pw-play` or `ffplay`);
  without one the narration is shown and the overlay says there is no voice.
- Frame timing still follows the wall clock; a controlled frame scheduler is
  the subject of REQ-CHAT-20261128-041.
- Volume, fades, subtitles (SRT) and recording profiles are the subjects of
  REQ-CHAT-20261128-043 and REQ-CHAT-20261128-042.

## Alternatives considered

- **A text-to-speech library linked into the application.** Rejected: a new
  dependency, and the voice that is wanted is a model on the user's machine
  that an external command reaches without one.
- **Knowing the Coqui engine in the application.** Rejected: it would tie the
  application to one engine, its Python environment and its licence; a
  command template serves that engine and any later one (or a chain of them).
- **Narration in the presenter notes.** Rejected: notes are for the presenter,
  not the audience, and Markdown files cannot be tied to a step's timing.
- **Video encoding inside the application.** Rejected: an encoder library is a
  large dependency; `ffmpeg` is the tool people already have.
- **Undoing steps on Back.** Rejected: a simulation's result cannot be
  honestly "un-run", and replaying a calculation on every Back would make a
  live walk-through slow.
