# Demonstration videos

The bundled demonstrations, being recorded, as narrated videos by the application's
own recorder (REQ-CHAT-20261205-002; `VIDEO_PRODUCTION_GUIDE.md`, RES-DEMO-020).
8 of 23 are recorded: 30 min 19 s of video, 107 MB.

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
- **Build**: the debug build of `master`: the first videos at `a7fa1f0a`; those recorded after the fixes below at the commit that made them (the run manifests name the application's version), under Xvfb.
- **Checked**: each video by the application with `ffprobe` (codec, size,
  rate, length, the sound track's length against the picture's, the frame
  count against the plan's); a recording without that check is not listed as
  recorded.

## The set

| Demonstration | Length | Size | SHA-256 (start) | Recorded (UTC) |
|---|---|---|---|---|
| A. Resonant overview | not recorded | | | |
| B. Acoustic focusing | not recorded | | | |
| C. Passive acoustic focusing | 50 s | 5.9 MB | `570a58266ecf6aa4` | 2026-12-06 03:26 |
| D. Mechanical resonance | not recorded | | | |
| E. RF antenna engineering | not recorded | | | |
| F. Inverse design | not recorded | | | |
| G. Experimental correlation | not recorded | | | |
| H. Python automation | not recorded | | | |
| I. The Electric Bell | not recorded | | | |
| J. The Energy-Focusing Metamaterial | not recorded | | | |
| K. Architected Matter | 8 min 49 s | 25.4 MB | `d7e253048eb52a81` | 2026-12-06 04:37 |
| L. From Experiment to Model | failed: the run exceeded its time budget of 600 s | | | |
| M. The Energy Ledger | not recorded | | | |
| N. The Resonant Pendulum | not recorded | | | |
| O. The Resonant Energy Harvester | 3 min 19 s | 12.2 MB | `25d40bdf4fe74325` | 2026-12-06 04:06 |
| P. The Adaptive Resonator | 2 min 54 s | 10.3 MB | `0e325ca994baf986` | 2026-12-06 04:22 |
| Q. Matter That Reconfigures | 3 min 42 s | 14.0 MB | `a8e5b73545fc1aa8` | 2026-12-06 04:17 |
| R. Computing With Waves | 4 min 02 s | 14.3 MB | `353f5dd41806f1ac` | 2026-12-06 05:35 |
| S. A Material That Changes Its Mind | 4 min 01 s | 13.0 MB | `2688ce972ce3f99d` | 2026-12-06 04:24 |
| T. The Programmable Physical Computer | not recorded | | | |
| U. A Cooperative Physical Network | 2 min 43 s | 12.1 MB | `28f8769a8f576213` | 2026-12-06 04:33 |
| V. The Living Wave Engine | not recorded | | | |
| W. The Vibrational Matter Fabricator | failed: the run exceeded its time budget of 900 s | | | |

## What recording them found

- **Time budgets.** Demonstrations L and W failed in their first recordings:
  drawing the frames took longer than their time budgets (600 s and 900 s).
  On the frame clock drawing a frame now takes no time from the budget
  (RES-DEMO-022), and the demonstrations with a budget are being recorded again.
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
