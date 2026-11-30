# WORK-000115: The subtitles of a recording named narration.srt, so players do not draw the narration twice

**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-11-29-the-living-wave-engine-demo-sh-req-chat-20261129-003.md
**Requirements:** RES-DEMO-017
**Decision:** ADR-000246
**Evidence:** VER-000120
**Test-Suites:** gui, audits
**Test-Run:** 20261130T022031-369584

## Scope

The owner saw the Living Wave Engine video show its narration twice: once in
the narration overlay's box near the bottom, and again much larger over the
picture. The large copy was not drawn by Resonant. The player (VLC) found the
recording's subtitle file `<demo id>.srt` beside `<demo id>.mp4` and loaded it
by itself, so the same text was drawn a second time over the picture that
already shows it. The fix: the subtitles are written as `narration.srt` (also
for a recorded tour), a name players do not load automatically. Nothing in the
picture changes and no re-recording is needed.

## Evidence (the cause)

VLC 3.0.20 (the owner's player; checked by the lead, 2026-11-29), with its default subtitle
autodetection (fuzzy level 3), loads
`<id>.srt` and `<id>.subtitles.srt` beside `<id>.mp4`. It does not load
`narration.srt` or `subtitles-<id>.srt`. The narration is already part of the
frames (the overlay), so an auto-loaded file doubles it.

## Implementation

- `src/app/DemoController.cpp`: `kSubtitleFile` (`narration.srt`) for a
  run's subtitles (`writeCaptions`) and for a recorded tour's. The manifest's
  `captions` entry says why the file has that name.

## Tests

- `tests/app/test_demo_walkthrough.cpp`:
  `DemoWalkthroughTest.NarrationIsPlacedLevelledAndExportedAsSubtitles`:
  - the subtitles are `narration.srt`;
  - no `walk.srt` or `walk.subtitles.srt` lies beside `walk.mp4`.

## Regression impact and documentation

- Only the subtitle file's name changes: its content, timing and the manifest
  entry's other fields are as before. Recordings made earlier keep their old
  file.
- Documentation: RES-DEMO-017 ("Subtitles") in
  `docs/requirements/automation.md`; `docs/demos/DEMO_STANDARD.md`;
  `docs/demos/VIDEO_PRODUCTION_GUIDE.md`.

## Traceability

REQ-CHAT-20261129-003 -> RES-DEMO-017 -> ADR-000246 -> WORK-000115 -> VER-000120

## Transitions

- 2026-11-30T06:13:12.368730+00:00 created in active by agent-dev-20261128230635-217366
- 2026-11-30T07:28:28.567230+00:00 active -> completed by agent-dev-20261128230635-217366
