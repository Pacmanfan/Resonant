# WORK-000059: Audio placement, notes in parts and subtitles for narrated demonstrations

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-viii-audio-and-narration--req-chat-20261128-043.md
**Requirements:** RES-DEMO-017
**Decision:** ADR-000246
**Evidence:** VER-000060
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T045932-1685200

## Scope

Prompt 29, Part VIII (audio and narration), on top of the demonstration
standard (WORK-000044):
- 8.1 narration tracks: presenter, recorded, imported and locally generated
  narration exist since WORK-000044 (voice sources); stated here as tracks.
- 8.2 synchronization: a narration's place in its step (delay, pause after),
  volume, fade-in and fade-out; other audio tied to a step.
- 8.3 presenter notes kept, and in parts per step: talking points, scientific
  explanation, key results, warnings, suggested narration duration.
- 8.4 subtitles in SubRip.
- Narration is never required.

## Implementation

- **`src/core/demo/Demo.{h,cpp}`**: `delay`, `pauseAfter`, `volume`, `fadeIn`,
  `fadeOut` on a narration; `sounds` on a step (a labelled, supplied WAV with
  offset, volume and fades; must exist); `notes` as a text or in parts
  (`StepNotes`, `notesText`); ranges validated; the run manifest gains each
  step's sounds and the subtitle file.
- **`src/core/demo/Recording.{h,cpp}`**: a clip's fades and volume in the
  encoder's filter graph, before it is placed; `toSrt` (ordered, one cue at a
  time, wrapped lines).
- **`src/app/DemoController.{h,cpp}`**: the hold of a step is delay +
  narration + pause; a delayed live voice; sounds copied into the run folder
  and put into the video's sound track; the suggested duration recorded beside
  the real one; `<id>.srt` for a run paced by its narration and `<tour>.srt`
  for a recorded tour; notes in parts in the manifest's notes.
- **`src/app/DemoStudioPanel.cpp`, `src/app/MainWindow.cpp`**: the notes view
  and the presenter bar show the notes with their parts.

## Tests

- `tests/core/test_demo_narration.cpp`:
  `DemoNarration.ANarrationHasAPlaceAndALevelAndAStepMayCarryOtherSounds`,
  `DemoNarration.PresenterNotesKeepTheirTextAndMayComeInParts`,
  `DemoRecording.AClipsLevelAndFadesShapeItBeforeItIsPlaced`,
  `DemoRecording.TheNarrationIsExportedAsSubRipSubtitles`.
- `tests/app/test_demo_walkthrough.cpp`:
  `DemoWalkthroughTest.NarrationIsPlacedLevelledAndExportedAsSubtitles`
  (placement and hold, the supplied sound, notes in parts, the subtitle file
  against the manifest's times, the encoder's filters, and a silent sequence
  that runs without any of it).

## Regression impact and documentation

- All fields are optional and additive; sequences and manifests written
  before are unchanged. The bundled demonstrations do not use them yet.
- Documentation: RES-DEMO-017; `docs/demos/DEMO_SEQUENCE_FORMAT.md`,
  `DEMO_STANDARD.md`, `VIDEO_PRODUCTION_GUIDE.md`, `PRESENTER_MODE.md`;
  `IMPLEMENTATION_STATUS.md`.
- Limits, stated there: volume, fades and other sounds apply to recordings
  only; subtitles are a separate file, not embedded in the video.

## Traceability

REQ-CHAT-20261128-043 -> RES-DEMO-017 -> WORK-000059 -> evidence (pending)

## Transitions

- 2026-11-29T09:34:41.624104+00:00 created in active by agent-dev-20261128230635-217366
- 2026-11-29T10:14:54.147464+00:00 active -> completed by agent-dev-20261128230635-217366
