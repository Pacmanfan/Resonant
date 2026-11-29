# WORK-000044: The demonstration standard: live narrated walk-through, voiced recorded video, tours

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-we-need-a-live-walk-through-in-req-chat-20261128-183.md
**Requirements:** RES-DEMO-013, RES-DEMO-014, RES-DEMO-015, RES-DEMO-016
**Decision:** ADR-000246
**Evidence:** VER-000056
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T041623-1328252

## Scope

The owner's requirement: "We need a live walk-through in-program, as well as
pre-recorded voiced walkthrough demonstrations of multiple features, voiced and
narrated on screen. This should be the standard for demos. We should be able to
walk through multiple demos such as the electric bell."

Delivered as the standard every demonstration follows
(`docs/demos/DEMO_STANDARD.md`):
- narration as one text per step, shown in an overlay and spoken;
- a live walk-through with Next, Back and Pause;
- one command that writes a voiced, narrated video;
- tours of several demonstrations, live and recorded;
- narration for the eight bundled demonstrations.

**Owner's instruction during the work** (relayed by the lead): the narration
voice is to be the owner's own locally installed Coqui XTTS voice, not
`espeak-ng`; the model is private and stays outside the repository; a
voice-conversion stage is to be addable later.
**Resolution:** the voice order is a recording of the step, then a configured
voice command, then `espeak-ng`, then none. The application runs the command
and knows nothing of the engine; `tools/narration/xtts_voice.py` is the command
for a local Coqui XTTS voice and takes a further command per clip for a later
voice-conversion stage. Spoken lines are cached by engine and text in the
user's cache folder. The manifest names the engine and never a path.

## Implementation

- **`src/core/demo/Demo.{h,cpp}`** (extended).
  - `narration` on a step (`"text"` or `{text, audio}`); a `pause` step's text
    counts as narration.
  - Provenance from the caption; explanatory narration with a digit is refused.
  - A named recording must be a `.wav` inside the resources and must exist.
  - The run manifest gains per-step narration, the voice statement, the video,
    Back navigation and the tour stop. `sha256OfText`.
- **`src/core/demo/Narration.{h,cpp}`** (new): voice sources and their order,
  tools found on the PATH or named by the environment, the voice command
  (template split without a shell, `{text}`, `{out}`, `{batch}`), cache names,
  WAV duration, reading time, the run's voice statement.
- **`src/core/demo/Recording.{h,cpp}`** (new): the frame list and the encoder's
  arguments from captured frames and clips at their recorded times; joining
  the videos of a tour.
- **`src/core/demo/Tour.cpp`** (new): the tour format, optional stops, the
  introduction step; tours loaded with the library.
- **`src/app/NarrationOverlay.{h,cpp}`, `forms/NarrationOverlay.ui`** (new):
  the narration over the main window with provenance tag, caption, step, voice
  and Back / Pause / Next.
- **`src/app/NarrationVoice.{h,cpp}`** (new): runs the voice command (per line
  or batch), `espeak-ng` and the audio player.
- **`src/app/DemoController.{h,cpp}`** (extended).
  - Pacing: none, wait for Next, follow the narration; `finishStep` split so a
    step's action completes before its narration holds it.
  - `back()`: view actions run again, calculations do not.
  - Clips prepared before the run's clock starts; cache for a voice engine;
    fall-through with the reason.
  - The video assembled by `ffmpeg` before the run is reported finished;
    cancellation removes a partial file.
  - Tours: each stop an ordinary run in the tour's folder; the tour manifest;
    the joined video.
  - The caption is shown again when a step's action is done, and the overlay
    is hidden while a `capture` step takes a screenshot.
- **`src/app/DemoStudioPanel.{h,cpp}`, `forms/DemoStudioPanel.ui`**: the pace,
  voice and recording options, Back, the tour list and Run Tour.
- **`src/app/MainWindow.{h,cpp}`**: owns the overlay and wires it.
- **`src/main/main.cpp`**: `--demo-video`, `--demo-voice`, `--run-tour`.
- **`tools/narration/xtts_voice.py`** (new): a voice command for a local Coqui
  XTTS model (nothing of a model is in the repository).
- **`demos/sequences/demo-[a-h]-*.json`**: narration and captions with
  provenance (57 narrated steps); sequence version 2.
- **`demos/tours/standard-tour.json`** (new): the eight demonstrations, with
  the living wave engine and the electric bell as optional stops.

## Tests

- `tests/core/test_demo_narration.cpp` (new): `DemoNarration.*` (8),
  `DemoRecording.*` (5), `DemoTours.*` (5).
- `tests/app/test_demo_walkthrough.cpp` (new): `DemoWalkthroughTest.*` (10):
  the overlay and Next; Back; following the narration, with Next, Pause and
  Stop; a recorded voice-over; a configured voice command with its cache,
  batch and fall-through (a stand-in command); no synthesizer; a video with
  the narration in the frames and the sound track; a missing and a failing
  encoder; a tour, unattended and recorded, then live; a bundled demonstration
  walked from Demo Studio.
- The existing `DemoStudioTest.*` and `Demo.*` pass unchanged: all eight
  demonstrations still run from a clean state.
- Run by hand: `--run-demo demo-b-acoustic-focusing --demo-video` (espeak-ng)
  and `--run-demo demo-c-passive-focusing --demo-video` with the owner's local
  Coqui voice through the voice command (six steps spoken, a 70 s video with
  an H.264 picture and an AAC sound track; output kept outside the
  repository).

## Regression impact and documentation

- A run without pacing behaves as before; narration is additive in the
  sequence format and in the manifest.
- `DemoLibrary` gained `tours`; the Demo Studio panel has new controls (the
  help's screenshot of the panel predates them).
- Other tracks write demonstrations to these fields (announced on the roster);
  `DemoController` is shared with REQ-CHAT-20261128-182, registered concurrent.
- Documentation: `docs/demos/DEMO_STANDARD.md` (new), `DEMO_SEQUENCE_FORMAT.md`,
  `VIDEO_PRODUCTION_GUIDE.md`, `PRESENTER_MODE.md`,
  `DEMO_SYSTEM_ARCHITECTURE.md`, `DEMO_CATALOG.md`, `demos/README.md`,
  `help/src/ui/demo-studio.md`, `IMPLEMENTATION_STATUS.md`, `DECISIONS.md`,
  `docs/README.md`, ADR-000246, RES-DEMO-013..016.
- Limits left open, stated in `DEMO_STANDARD.md` and `IMPLEMENTATION_STATUS.md`:
  frame timing follows the wall clock (REQ-CHAT-20261128-041); volume, fades
  and subtitles (REQ-CHAT-20261128-043); recording profiles and diagnostics
  (REQ-CHAT-20261128-042); a voice-conversion stage after the Coqui voice
  waits for its environment, which needs the owner's approval to install.

## Traceability

REQ-CHAT-20261128-183 -> RES-DEMO-013, RES-DEMO-014, RES-DEMO-015, RES-DEMO-016 -> WORK-000044 -> evidence (pending)

## Transitions

- 2026-11-29T04:12:37.919446+00:00 created in active by agent-dev-20261128230635-217366
- 2026-11-29T09:27:15.984445+00:00 active -> completed by agent-dev-20261128230635-217366
