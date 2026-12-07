# WORK-000282: The demonstration videos in the owner's voice, published on GitHub

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-i-want-to-rerender-all-the-dem-req-chat-20261206-011.md
**Requirements:** RES-DEMO-014, RES-DEMO-015
**Evidence:** VER-000301
**Test-Run:** 20261206T200347-3553214

## Scope

Re-record all 23 bundled demonstrations with the owner's voice: the sample
`3_coqui_v2_rvc.wav` is the fine-tuned Coqui XTTS v2 voice "Steve" passed through the
RVC model `steve_rvc_30e.pth`. Then publish the videos on GitHub where they can be
watched: a release with the MP4 files and a gallery on GitHub Pages, linked from the
README. The models stay outside the repository (RES-DEMO-014).

## Implementation

- `tools/narration/xtts_voice.py`: a batch conversion stage, `--post-batch-command`
  with `{indir}`/`{outdir}` (one start of the RVC model for all of a run's clips,
  after the speech model is released) and `--post-batch-pad` (silence added around
  each clip and cut off again: RVC blurred the first and last word without it). A
  clip the stage does not convert is deleted and reported, never kept in the other voice.
- `src/app/DemoController.cpp`: the `{batch}` list is written in the run's own
  folder. It was in the engine's cache folder, which runs at the same time share:
  in the first full recording (3 at once) one run's list was overwritten and
  removed by another's, and two demonstrations fell back to espeak. Found by
  checking each run's clips; that recording was stopped and discarded.
- `docs/requirements/automation.md` RES-DEMO-014: the list is the run's own.
- `tools/demo/record_videos.py`: a display is chosen when each recording starts,
  and a recording whose X server did not start is recorded again on another
  display. The display numbers were chosen once for the whole run; test runs
  started their own X servers meanwhile, and demonstrations F and L failed
  with "Xvfb failed to start" when one took a number the recorder used.
- `tools/demo/video_gallery.py` (new): the gallery page from `dist/demo-videos/index.json`.
  It writes the local page, which plays the run folders' files. With `--site`, it writes the
  published page, which plays the release's assets, with the thumbnails and the SubRip and
  WebVTT subtitles copied beside it. A demonstration that was not recorded no longer stops
  it: an entry without a run is shown as missing.
- Publication (2026-12-07, with the owner's authorization "yes, use the git credential"):
  - the release `demo-videos-2026-12-06`: the 23 MP4 files (510.6 MB) and `SHA256SUMS.txt`,
    uploaded with `gh release create`;
  - the branch `gh-pages`: only the published page, pushed from its own folder; GitHub Pages
    set to build it (`/`). It was set to a GitHub Actions workflow that had never deployed;
  - verified:
    - <https://pacmanfan.github.io/Resonant/> answers 200 and links all 23 videos;
    - its subtitles and thumbnails answer 200;
    - a downloaded asset's SHA-256 matches the index;
    - a headless Chrome page loads a release video's metadata (39.70 s, 1920 x 1080).
- Documentation: `docs/demos/DEMO_STANDARD.md` (the batch stage, the padding, the
  GPU lock, the list's place), `docs/demos/DEMO_VIDEOS.md` and
  `docs/demos/VIDEO_PRODUCTION_GUIDE.md` (the voice, the published copies),
  `README.md` (the gallery and the release).
- The voice set-up used (outside the repository): XTTS v2 Steve, the owner's text
  filter `steve_text.py`, RVC `steve_rvc_30e.pth` with index rate 0.0, protect 0.33,
  F0 crepe, 0.5 s padding, serialized on the GPU with `flock`.

## Tests

- `scripts/tests/test_xtts_voice.py` (new, scripts suite; `tools/narration/**` added
  to its inputs): each converted clip replaces its own and the padding is cut off
  again, at the converted clip's own rate; a clip not converted is not kept; a
  failing stage keeps none.
- `scripts/tests/test_video_gallery.py` (new): the local page plays the run's own files;
  the published page plays the release URL and carries its thumbnails and subtitles
  (WebVTT times with full stops); a demonstration not recorded is shown as missing.
  `tools/demo/**` was added to the scripts suite's inputs.
- `scripts/tests/test_record_videos.py` (new): free displays skip taken ones; a
  recording whose X server did not start is recorded again on another display.
- `DemoWalkthroughTest.AConfiguredVoiceCommandSpeaksEachLineOnceAndIsNamedInTheManifest`:
  the `{batch}` list is in the run's folder, not the shared cache, and is removed.
- The recordings themselves: every run manifest names the engine
  `steve-xtts-v2-rvc30` for every step; spot checks transcribed with Whisper.

## Regression impact and documentation

- Regression impact:
  - The voice engine is configured outside the repository: without a
    `--post-batch-command`, `xtts_voice.py` behaves as before.
  - The `{batch}` list moving to the run's folder changes only where a temporary file is
    written. The walkthrough test covers it.
  - The recorder's display choice affects only recordings started under Xvfb.
- Documentation:
  - `docs/demos/DEMO_VIDEOS.md`: the set, the voice, the published copies and how they
    are made again, the Whisper intelligibility check, the limits;
  - `docs/demos/DEMO_STANDARD.md`;
  - `docs/demos/VIDEO_PRODUCTION_GUIDE.md`;
  - `docs/requirements/automation.md` (RES-DEMO-014);
  - `README.md` (the gallery and the release).

## Traceability

REQ-CHAT-20261206-011 -> RES-DEMO-014, RES-DEMO-015 -> WORK-000282 -> evidence (pending)

Also amended: RES-DEMO-020 (the gallery and the published copies, 2026-12-07).

## Transitions

- 2026-12-06T18:12:00.576479+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-07T01:20:26.333065+00:00 active -> completed by agent-dev-20261204224355-fd84e4
