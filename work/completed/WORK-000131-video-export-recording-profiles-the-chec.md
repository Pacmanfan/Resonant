# WORK-000131: Video export: recording profiles, the checked video, diagnostics and the presentation package

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-7-2-video-export-support-mp4-req-chat-20261128-042.md
**Requirements:** RES-DEMO-020
**Decision:** ADR-000280
**Evidence:** VER-000134
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261130T032324-1066731

## Scope

Prompt 29, Part VII, 7.2 (video export: MP4, H.264, quality settings,
configurable rate, resolution and sound; ffmpeg as an external dependency,
documented), 7.3 (recording profiles: preview, standard, high quality,
presentation, high resolution, with resolution, rate, bitrate or quality
factor, encoding quality, antialiasing and rendering quality; 1080p minimum,
4K investigated, nothing claimed without validation on the tested machine),
7.6 (recording diagnostics, cancellation without a corrupt output) and Part
XIII (the manifest of a recording and the presentation package, independent
of the live session).

## Implementation

- `src/core/demo/Recording`:
  - `EncoderSettings`: quality factor or target bitrate, preset, sound
    bitrate; validated and given to `planVideo`;
  - `readEncoderProgress`: ffmpeg's `-progress pipe:1` lines;
  - `RecordingProfile`: the five profiles, validated and described;
    `volumeSamplesFor`;
  - `presentationManifest`, `resultSummary`, `reproductionInstructions`.
- `DemoController`:
  - `setRecordingProfile` applies a profile; `setEncoding` and
    `setRenderQuality` change single settings;
  - the window is made the picture's size after the composition is applied,
    and given its size back first at the end;
  - `RecordingStatus` and `recordingProgress()`; the manifest's `recording`
    entry;
  - the video is written as `<id>.partial.mp4` and renamed when complete,
    then checked by `ffprobe` (`video.validated`);
  - `writePackage`, and the command line in the reproduction record.
- `render::setViewportSamples` (MSAA chosen before the window opens);
  `WaveAnimationController::setRaySamples`.
- `BellPresentationController::setFrameLocked` (additive): on the frame clock
  the bell's presentation is moved by the frame scheduler, one frame's playback
  time per frame, like the wave and field animations (a gap found when the
  bell demonstration was merged).
- `main.cpp`: `--recording-profile <id|list>`, `--demo-crf`,
  `--demo-bitrate`, `--demo-preset`, `--demo-antialiasing`,
  `--demo-render-quality`, `--demo-package`; progress lines every two
  seconds; the check and the package printed.
- Demo Studio (`forms/DemoStudioPanel.ui`): the recording profile, **With a
  presentation package**, and a one-line diagnostics status (its tooltip has
  everything). On the frame clock the line shows only clock values while
  frames are taken.

## Tests

- `tests/core/test_demo_narration.cpp`:
  - `DemoRecording.TheEncoderSettingsReachFfmpegAndAreChecked`;
  - `TheEncodersProgressIsReadFromItsOwnLines`;
  - `TheRecordingProfilesAreValidAndSayWhatTheyAreFor`;
  - `APresentationPackageSaysWhatTheRecordingIsWithoutTheApplication`.
- `tests/app/test_demo_walkthrough.cpp`:
  - `DemoWalkthroughTest.ARecordingProfileMakesTheVideoItIsCheckedAndThePackageStandsAlone`
    checks the profile's size, rate and encoder in the video, the `ffprobe`
    check, the progress, the `recording` entry, and a package that still
    plays after the run folder is deleted. A stop during encoding leaves no
    video under either name.
  - `DemoStudioRecordsWithAProfileAndSaysHowItWent`;
  - `OnTheFrameClockTheBellsPresentationMovesWithTheFrames`.
- The validation table in `docs/demos/VIDEO_PRODUCTION_GUIDE.md`: every
  profile recorded on this machine and checked by `ffprobe` (evidence).

## Regression impact and documentation

- Without a profile the encoder's defaults are those of every earlier
  recording, and nothing changes. The narration and voice interface is
  untouched.
- Documentation: RES-DEMO-020; `docs/demos/VIDEO_PRODUCTION_GUIDE.md`
  (profiles, the check, diagnostics, stopping, the package, the validation
  table), `DEMO_SYSTEM_ARCHITECTURE.md`, `help/src/ui/demo-studio.md`;
  `IMPLEMENTATION_STATUS.md`.
- Limits, stated there:
  - the main window with its panels is taller than 1080 pixels, so the
    profiles record the clean layout;
  - antialiasing is fixed when the window opens;
  - the validation covers one machine (an X virtual frame buffer with Mesa's
    software renderer);
  - the package is a folder, not an archive.

## Traceability

REQ-CHAT-20261128-042 -> RES-DEMO-020 -> ADR-000280 -> WORK-000131 -> VER-000134

## Transitions

- 2026-11-30T07:30:03.370113+00:00 created in active by agent-dev-20261128230635-217366
- 2026-11-30T08:32:02.867241+00:00 active -> completed by agent-dev-20261128230635-217366
