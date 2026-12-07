# WORK-000313: LumaForge records its nine demonstrations as narrated videos, and they are posted with the others

**Status:** active
**Type:** FEATURE
**Request:** requests/processing/2026-12-07-record-the-nine-lumaforge-demo-req-chat-20261207-003.md
**Requirements:** RES-LUMA-040, RES-DEMO-020
**Decision:** ADR-000339
**Evidence:** pending
**Test-Suites:** lumaforge, scripts

## Scope

The owner asked on 2026-12-07: "complete the 'COMPUTATIONAL OPTICAL DESIGN, DIFFRACTIVE ENGINEERING &
MICROFABRICATION' videos and post them". That prompt is LumaForge Prompt 2. Its nine Demo Studio
demonstrations (A Rainbow Signature to I Structural Color) had been built and verified
(REQ-CHAT-20261206-022..029) but never recorded: the 32 published videos are Resonant's.

LumaForge had no way to record a demonstration. Resonant's recorder belongs to the Resonant
application (`src/app`), which LumaForge may not use (ADR-000337). So this work gives LumaForge a
recorder of its own, a narration for each demonstration, and a place for the nine in the tools
that index and publish the videos; then records and publishes them.

**Decisions taken without the owner (the owner is not to be asked; each can be changed with a word):**
- **The video is the Demo Studio window itself** (ADR-000339), not a slide show of exported pictures:
  what a viewer sees is what the application shows, and the calculation in the video is the one whose
  results the video then shows.
- **No typed number in a narration.** Every number spoken is filled from the run. The voice must
  exist before the recording, so the lines are filled from a calculation made beforehand and the
  recorded run is compared with them; a line that would read differently fails the recording.
- **The voice** is the owner's synthesized voice, as for the 32 published videos.
- **One set of videos.** The nine go into the same release and the same gallery as Resonant's, under
  the ids `lumaforge-a-rainbow-signature` to `lumaforge-i-structural-color`.
- **Two commits.** The gallery names the commit the recording checkout was at. So the recorder is
  committed and on `master` first (after the t2 run, the request still in processing), the nine are
  recorded from that commit, and the records of the recording follow in the closing commit.

## Implementation

- **The presentation of a demonstration** (`src/lumaforge/model/DemoPresentation.h/.cpp`, new; Qt-free).
  `presentation.json` beside `demo.json`: steps (`title`, `explanation`, `settings`, `run`, `view`,
  `criteria`, `measurements`, `details`), each with one narration line. `presentationFromJson` refuses,
  naming the step: an unknown kind, a repeated id, a title that is not first, no run or two, a view
  before the run, a view step without a view, a digit outside a placeholder, a result named before the
  run, a presentation that ends with the run, two still pictures. `narrate` fills
  `{value:..}`, `{measurement:..}`, `{criterion:..}`, `{parameter:..}`, `{criteria}`, `{met}` with the
  formats `integer`, `fixed1..3`, `percent`, `percent1`. `demoVideoId` / `demoVideoName` name the video.
- **The nine presentations** (`examples/lumaforge-demos/<id>/presentation.json`, new): 9 to 12 steps
  each. The views of each were chosen, and their lines written, from recordings of every view.
- **The recorder** (`src/lumaforge/app/DemoRecorder.h/.cpp`, new). A stage of the profile's size holds
  the real `DemoStudioWindow` above a narration bar; a title card and a frame around the described
  part are overlays. It calculates the demonstration once, fills the lines, speaks them (the configured
  voice command, in a batch or a line at a time, else `espeak-ng`, else none), then drives the window:
  holds the title, scrolls to each part, presses Run and captures the run in real time, compares the
  recorded run's lines with the spoken ones, shows the views, the criteria and the details. Frames are
  captured only when the picture changes and stamped on the video's clock; the core plans the frame
  list, the encoder's arguments and the subtitles (`demo/Recording.h`, `demo/Narration.h`). `ffmpeg`
  encodes, `ffprobe` checks (codec, size, rate, length, sound, sound against picture). It writes the
  run folder and `run-manifest.json` whether it succeeded or failed. The dark theme is used for the
  recording and the session's theme restored. A line the voice command has spoken is kept per engine
  and line (`RESONANT_NARRATION_CACHE`, as Resonant's recorder does) and used again, so a recording
  made again after one line was reworded synthesizes that line only.
- **Bar labels** (`src/lumaforge/app/DemoViewWidget.h/.cpp`). The first recordings showed the labels
  of "Where the light went" running into each other: at a video's size a bar has less room than its
  label. `barLabelLines` now puts labels that do not fit on two alternating lines.
- **View captions** (`DemoViewWidget::caption`, used by the Demo Studio, the Playground and the two
  design workspaces). The voiced trial's pictures showed "Scale: ." under every chart: a view whose
  axes carry the units states no scale, and the caption printed the empty clause. The caption and
  the view's tooltip now name a scale only when the view has one.
- **The command** (`src/lumaforge/main/main.cpp`): `--record-demo <id|letter>`,
  `--recording-profile`, `--demo-voice auto|off`, with `--demo-output`. The scale is set from the
  profile before the application starts (a 1920 x 1080 video is the 1280 x 720 window at 1.5), so the
  text is readable at the video's size. Exit 0, 1 (`LUMAFORGE RECORDING FAILED: ...`) or 2.
- **The tools.** `tools/demo/record_videos.py`: the catalog is Resonant's demonstrations followed by
  LumaForge's (`lumaforge_catalog`), each recorded by its application (`--lumaforge`, `command_for`);
  only the applications a run needs have to be built; LumaForge's failure line is read as a reason.
  `tools/demo/video_gallery.py`: a demonstration without a profile gets its card from its
  `demo.json` (`definition`): badge `LA`..`LI`, the domain "Diffractive optics", its limitations, a
  link to its definition, placed after Optics A to H; a card without an audience has no "For" line;
  a run without package files links its run record.

## Tests

- `tests/lumaforge/test_lumaforge_presentation.cpp` (new, suite `LumaDemoStudio`): the rules of a
  presentation, with the step named in each refusal; placeholders and formats; a line with a typed
  digit or a foretold result refused; every bundled demonstration has a presentation that reads, with
  one title, explanation, settings, run, criteria and details, at least two views, lines of 40 to 420
  characters, the title first and "simulation" in the last line.
- `tests/lumaforge/test_lumaforge_demos.cpp`: `expectPresented` on the run each demonstration's test
  already computes: every placeholder filled, every view it shows computed, no exponent in a line.
  With the settings the videos are recorded with (also `TheRecordedRunsAreToldWithoutANumberAVoiceMisreads`):
  no number with a zero right after the decimal point. The trial recording of A found why: the voice
  said "0.7" for "0.07" (three Whisper models heard it so), and such values are now percentages.
- `tests/lumaforge/test_lumaforge_recording_gui.cpp` (new, suite `LumaForgeDemoStudioGui`): a recording
  of A with a voice of the test's own (a tone through the voice command): the checked video, the
  manifest, the steps as spoken with the run's own count in the line, the subtitles, the still picture,
  the pictures of the window (the title card has no rainbow, the colour view has); a setting changed
  between the narration and the recorded run fails the recording at the step that names it; the
  refusals; a clip kept from before is used and the engine not asked for it again; the bar labels'
  two lines. The recording tests are skipped where `ffmpeg` or `ffprobe` is missing.
- `tests/lumaforge/test_lumaforge_launch.cpp`: the command line (exit codes, the failure line, a
  preview recording without a voice).
- `python/tests/test_record_videos.py`: the catalog with LumaForge's nine, their command, a run with a
  stand-in LumaForge (recorded, failed, indexed, re-indexed, only the needed application required).
- `scripts/tests/test_video_gallery.py`: a LumaForge card from its definition, locally and published.

## Regression impact and documentation

- Resonant's recorder and its demonstrations are untouched. `record_videos.py` keeps its commands for
  them; its index gains nine rows (`not recorded` until they are). The gallery's page for Resonant's
  rows is the same but for the "For" line, which is now left out when a profile names no audience.
- LumaForge's layering holds: the model library stays Qt-free, nothing of `src/app` is used, the
  recorder uses the core's planning only (`tools/check_layering.py`).
- CMake picks the new sources up by its globs; qmake by its project files' wildcards (a build tree
  made before them needs its LumaForge sub-Makefiles made again).
- Documentation: `docs/requirements/lumaforge.md` (RES-LUMA-040), ADR-000339 with its rows in
  `docs/decisions/decisions.txt` and `DECISIONS.md`, `docs/lumaforge/DEMO_STUDIO.md` ("The videos"),
  `docs/demos/DEMO_VIDEOS.md` ("LumaForge"), `IMPLEMENTATION_STATUS.md`, `docs/release/CHANGELOG.md`.
- Not done here: RES-DEMO-020 (`docs/requirements/automation.md`) is not amended, because that file is
  held by REQ-AUTO-20261207-001 until its package run ends; RES-LUMA-040 states the tools' part.
  The changelog does not yet introduce LumaForge itself; the release request (REQ-CHAT-20261207-002)
  brings it up to date.

## Traceability

REQ-CHAT-20261207-003 -> RES-LUMA-040, RES-DEMO-020 -> WORK-000313 -> evidence (pending)

## Transitions

- 2026-12-07T16:30:01.007621+00:00 created in active by agent-dev-20261204224355-fd84e4
