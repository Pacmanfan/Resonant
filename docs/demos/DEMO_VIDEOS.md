# Demonstration videos

Every bundled demonstration is recorded as a narrated video by the
application's own recorder (REQ-CHAT-20261205-002; `VIDEO_PRODUCTION_GUIDE.md`, RES-DEMO-020).
23 of 23 are recorded: 73 min 15 s of video, 499 MB.

## Where they are

The videos are not in the repository: they are written to `dist/demo-videos/` of
the checkout that recorded them (ignored by git), one run folder per
demonstration, `runs/<demonstration>-<UTC time>/`:

| File | Content |
|---|---|
| `<demonstration>.mp4` | the video: H.264 1920 x 1080 at 30 frames a second, AAC sound |
| `narration.srt` | the narration as subtitles on the video's clock |
| `package/` | the presentation package: video, subtitles, thumbnail, `results.md`, presenter notes, `REPRODUCE.md`, the run manifest |
| `run-manifest.json` | the run, its steps and numbers, the video and its check (`video.validated`) and SHA-256 |

`dist/demo-videos/INDEX.md` and `index.json` list them (`tools/demo/record_videos.py
--reindex` writes them again from the run folders).

## How they were recorded

```bash
python3 tools/demo/record_videos.py --resonant build/debug/src/main/resonant \
        --output dist/demo-videos --jobs 3
```

- **Profile** `standard`: 1920 x 1080, 30 frames a second, H.264 at quality
  factor 20 (`medium`), 4 x antialiasing, the frame clock (every frame
  rendered, however long it takes), the whole window (the workspace
  composition: the panels a step shows are in the picture).
- **Voice**: synthesized by `espeak-ng`; the narration is also on screen.
- **Build**: the Debug build of the commit checked out in the recording
  checkout when each recording started (the table's last column), under Xvfb.
- **Checked**: each video by the application with `ffprobe` (codec, size,
  rate, length, the sound track's length against the picture's, the frame
  count against the plan's); a recording without that check is not listed as
  recorded.

## The set

| Demonstration | Length | Size | SHA-256 (start) | Recorded (UTC) | Commit |
|---|---|---|---|---|---|
| A. Resonant overview | 1 min 23 s | 6.3 MB | `bf8ca97bae535899` | 2026-12-06 06:33 | `a5c18d95` |
| B. Acoustic focusing | 1 min 19 s | 5.4 MB | `0f0d7d093246a7c9` | 2026-12-06 06:31 | `a5c18d95` |
| C. Passive acoustic focusing | 50 s | 5.7 MB | `14cd9cf1dda7790a` | 2026-12-06 06:28 | `a5c18d95` |
| D. Mechanical resonance | 51 s | 5.9 MB | `1d6c6134bafd27c4` | 2026-12-06 06:27 | `a5c18d95` |
| E. RF antenna engineering | 1 min 01 s | 8.1 MB | `0abe37533f79578e` | 2026-12-06 12:51 | `1042751a` |
| F. Inverse design | 58 s | 4.5 MB | `e80e492ed170105a` | 2026-12-06 12:50 | `1042751a` |
| G. Experimental correlation | 2 min 35 s | 8.4 MB | `27456e8db22b37d3` | 2026-12-06 06:49 | `a5c18d95` |
| H. Python automation | 39 s | 2.3 MB | `73d9d11b871feceb` | 2026-12-06 06:38 | `a5c18d95` |
| I. The Electric Bell | 4 min 13 s | 23.5 MB | `721049a1e0e0d75a` | 2026-12-06 07:19 | `a5c18d95` |
| J. The Energy-Focusing Metamaterial | 6 min 25 s | 34.3 MB | `076dde4aacc2aafc` | 2026-12-06 08:03 | `a5c18d95` |
| K. Architected Matter | 8 min 49 s | 25.5 MB | `f2922e97ecf10ee4` | 2026-12-06 07:46 | `a5c18d95` |
| L. From Experiment to Model | 3 min 11 s | 10.5 MB | `77fe265d9c771e84` | 2026-12-06 07:13 | `1fb877dd` |
| M. The Energy Ledger | 2 min 49 s | 8.1 MB | `c9bad954c320f268` | 2026-12-06 07:28 | `1fb877dd` |
| N. The Resonant Pendulum | 3 min 18 s | 105.7 MB | `1cccfe3dad69d040` | 2026-12-06 07:54 | `1fb877dd` |
| O. The Resonant Energy Harvester | 3 min 19 s | 10.3 MB | `3e83c1033ba3c074` | 2026-12-06 13:55 | `fc174ff6` |
| P. The Adaptive Resonator | 2 min 54 s | 10.4 MB | `8cf101785864c088` | 2026-12-06 08:08 | `1fb877dd` |
| Q. Matter That Reconfigures | 3 min 42 s | 14.4 MB | `75e5cd774ceb129b` | 2026-12-06 08:13 | `1fb877dd` |
| R. Computing With Waves | 4 min 55 s | 15.3 MB | `e8c02ab4e3b958ab` | 2026-12-06 13:12 | `1042751a` |
| S. A Material That Changes Its Mind | 4 min 01 s | 13.1 MB | `6a822d57369009f0` | 2026-12-06 09:54 | `8ce29316` |
| T. The Programmable Physical Computer | 6 min 47 s | 25.9 MB | `39da8fff0228b3ac` | 2026-12-06 13:23 | `1042751a` |
| U. A Cooperative Physical Network | 3 min 03 s | 10.9 MB | `4674c97596f28077` | 2026-12-06 13:19 | `1042751a` |
| V. The Living Wave Engine | 2 min 49 s | 50.1 MB | `645a603fa4e053f2` | 2026-12-06 09:23 | `1fb877dd` |
| W. The Vibrational Matter Fabricator | 3 min 25 s | 94.5 MB | `e9137bfb1cdf6366` | 2026-12-06 09:56 | `8ce29316` |

## What recording them found

- **Time budgets.** Demonstrations L and W failed in their first recordings:
  drawing the frames took longer than their time budgets (600 s and 900 s).
  On the frame clock drawing a frame now takes no time from the budget
  (RES-DEMO-022), and every demonstration with a budget was recorded again.
- **The narration under the panels.** In every demonstration that shows a
  panel beside the 3D view, the panel covered the end of each line of the
  narration: the box was laid out across the window. The first recordings
  were stopped; the narration now lies over the 3D view, between the
  panels, and its lines wrap there (RES-DEMO-013), and every demonstration
  was recorded again.
- **Demonstration I.** At 1920 x 1080 the model's line ran under the
  instruments' table, the chain's last stage was hidden behind it and the
  strike's label was cut off at the left. The header now keeps left of the
  table (or the table goes under it in a narrow view) and labels stay in the
  view (RES-BELLDEMO-007).
- **Demonstration O.** Its view framed the whole scene from above: the
  incident wave's plane widened it and the wall hid the device, so no frame
  showed the resonator or the cantilever. It now opens on the device from
  below the wall (RES-REH-045).
- **Limits.** The voice is synthetic. The workspace composition shows the
  application as it is used, panels included; a demonstration whose steps do
  not frame its subject shows it small (C's field plane is seen at an
  angle). Demonstration G is partial (no antenna model).
- **Watching the recordings.** Each video was watched against its narration;
  where the picture did not show what was said, the demonstration was fixed
  and recorded again:
  - **S** showed only the grey plate: its datasets lay in their own frames,
    away from the patches (REQ-AUTO-20261206-001, RES-FPCM-031, RES-FPCM-040).
  - **O** showed only grey solids: the harvester's scene was never drawn in
    the viewport (REQ-AUTO-20261206-004, RES-REH-038, RES-REH-045). Then
    each scene's line was spoken before its view was set, and the standing
    wave was on screen for under a second; the views now come first
    (REQ-AUTO-20261206-010).
  - **R** showed its views edge-on or white and the design's text instead of
    its plots, and its narration contradicted the views
    (REQ-AUTO-20261206-005); then it said the study's answer over an empty
    plot, now over the configurations' comparison, with tolerances, bounds
    and references drawn dashed as their views describe them
    (REQ-AUTO-20261206-009).
  - **T** showed the design's text and PAPN-1's pistons without their field,
    and its recorded field played several times too fast; the field now
    plays with the recorded frames (REQ-AUTO-20261206-007, RES-PHC-049).
  - **U** showed the network map but not the field, the target or the
    membranes (REQ-AUTO-20261206-006, RES-DPS-036, RES-DPS-041).
  - **F** normalized its final field to the pressure next to the elements:
    the focus it designed was dark. It is now shown on the colour scale of
    the focus (REQ-AUTO-20261206-002).
  - **E** framed the dipole's wire, and its 3D pattern filled the view; the
    camera now frames the whole doughnut (REQ-AUTO-20261206-003).
- **A test gap.** Two of those fixes were committed with narration the
  narration check refuses: the test orchestrator reused a cached run of the
  core suite, whose inputs did not include the demonstrations. The core and
  GUI suites now rerun on the repository content they read
  (REQ-AUTO-20261206-008, ADR-000335).
