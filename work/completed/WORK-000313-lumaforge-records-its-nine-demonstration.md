# WORK-000313: LumaForge records its nine demonstrations as narrated videos, and they are posted with the others

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-12-07-record-the-nine-lumaforge-demo-req-chat-20261207-003.md
**Requirements:** RES-LUMA-040, RES-DEMO-020
**Decision:** ADR-000339
**Evidence:** VER-000319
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
  two lines; a view without a scale captioned without one. The recording tests are skipped where
  `ffmpeg` or `ffprobe` is missing.
- `tests/lumaforge/test_lumaforge_launch.cpp`: the command line (exit codes, the failure line, a
  preview recording without a voice).
- `python/tests/test_record_videos.py`: the catalog with LumaForge's nine, their command, a run with a
  stand-in LumaForge (recorded, failed, indexed, re-indexed, only the needed application required).
- `scripts/tests/test_video_gallery.py`: a LumaForge card from its definition, locally and published.

- Test runs. The first complete t2 run on the final code (20261207T133144-3166612) was a FAIL and is
  not the evidence: `audits/repository` and `scripts/unit` each failed the same case,
  `test_no_machine_specific_paths`, on a path in WORK-000310 that REQ-AUTO-20261207-001 had corrected
  on `master` an hour before (EXPECTED / PRE-EXISTING for a tree without that commit); every other
  group passed (core/unit, app/gui, app/gui-demos, the five LumaForge groups, the layering rules).
  After `master` was merged in, run 20261207T134757-3259888 was a PASS (the audits and the script
  tests ran; the unchanged groups were taken from the run before), and the recorder was committed
  (58c5cae3). Two earlier runs (20261207T121021-2995157, 20261207T121821-3027839) were stopped by
  me when the narration changed (INTERRUPTED; not evidence).
- The closing run, 20261207T140010-3317514, on the final tree with every group executed
  (`--no-cache`): PASS. `core/unit` 2304 cases, `app/gui` 335, `app/gui-demos` 55, `lumaforge/model`
  82, `lumaforge/diffractive` 33, `lumaforge/demos` 21, `lumaforge/gui` 51, `lumaforge/examples` 8,
  the script tests, the six audits and the layering rules.

**Test-Run:** 20261207T134757-3259888
**Test-Run:** 20261207T140010-3317514

## The recordings and their publication

- **The voice, checked before the recording.** The neural voice speaks a line differently each time
  and misreads some (the first voiced trial of A said "0.7" for "0.07"; the repository's note that
  the engine is deterministic was wrong and is corrected in `docs/demos/DEMO_VIDEOS.md`). A voiced
  trial of all nine at `preview` kept the 99 clips; each was transcribed by Whisper `medium.en` and
  `large-v3` on the GPU and compared with its line (numbers, first and last words, the name, the
  word match); the lines that did not pass were spoken again in four rounds (47, 12, 1 and 15 lines;
  358 takes), the clearest take replacing the kept clip. Result: 96 clips clean for both models, 3
  with a trivial difference ("designed"/"design"; "mmHg" and "We're on" from one model), none with
  a number or the wording wrong. No narration line had to be reworded for it.
- **Recorded** on 2026-12-07 from 18:52 to 18:55 UTC, from commit 58c5cae3 (`master`), profile
  `standard` (1920 x 1080, 30 frames a second), by `record_videos.py --lumaforge ... --only <the nine>`:
  9 of 9 recorded, each checked by `ffprobe`, 22 min 06 s and 105 MB together. Every recorded run
  passed (38 of 38 acceptance criteria) and matched what had been spoken; every one of the 99 steps
  is marked in its manifest as spoken by `steve-xtts-v2-rvc30` from a kept clip, and each run's clip
  is byte for byte the checked one. The step pictures of all nine were looked at against their lines.
- **Published.** The nine MP4 files and the checksum list of all 41 are assets of the release
  `demo-videos-2026-12-06` (uploaded 18:56 UTC; its notes now describe 41 videos, 118 min 04 s,
  727 MB). The gallery <https://pacmanfan.github.io/Resonant/> was written again and pushed
  (`gh-pages` c07911f): 41 cards, the LumaForge ones with thumbnails, subtitles, the definition's
  link and commit 58c5cae3. Checked after publishing: the release serves the files, the checksum
  list names 41, and the live page has the nine cards with their thumbnails and subtitles.
- **Recorded in** `docs/demos/DEMO_VIDEOS.md` ("LumaForge": how, the nine rows, the voice check with
  its figures, what recording them found).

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
- RES-DEMO-020 (`docs/requirements/automation.md`) is amended for the tools' part (the catalog and
  the gallery include LumaForge's nine); it could be only after REQ-AUTO-20261207-001 released the file.
- Outside this request, and part of the release request REQ-CHAT-20261207-002 (in processing):
  the changelog's own entry for LumaForge as an application, and `README.md` naming it. This
  request's changelog entry covers the videos.
- The tools used to check and retake the voice (transcribe the kept clips, judge, retake) were
  scratch scripts of this session and are not in the repository; the procedure and its figures are
  in `docs/demos/DEMO_VIDEOS.md`.

## Traceability

REQ-CHAT-20261207-003 -> RES-LUMA-040, RES-DEMO-020 -> WORK-000313 -> evidence (pending)

## Transitions

- 2026-12-07T16:30:01.007621+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-07T19:17:53.293131+00:00 active -> completed by agent-dev-20261204224355-fd84e4
