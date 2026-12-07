# Demonstration videos

Every bundled demonstration is recorded as a narrated video by the
application's own recorder (REQ-CHAT-20261205-002; `VIDEO_PRODUCTION_GUIDE.md`, RES-DEMO-020).
32 of 32 are recorded: 95 min 58 s of video, 622 MB. That is A to W, and the nine Sculpting Light
videos (the flagship presentation and Optics A to H, below).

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

**Published copies** (REQ-CHAT-20261206-011), for watching without a checkout:
- the gallery, <https://pacmanfan.github.io/Resonant/>: GitHub Pages from the
  branch `gh-pages`, which holds only the page, the thumbnails and the subtitles
  (SubRip and WebVTT); the page plays each video in the browser, with subtitles;
- the videos, as the assets of the release
  [`demo-videos-2026-12-06`](https://github.com/Pacmanfan/Resonant/releases/tag/demo-videos-2026-12-06),
  `<demonstration>.mp4`, with `SHA256SUMS.txt`. They are not in the
  repository's history: they would make every clone 0.5 GB larger.

`tools/demo/video_gallery.py` writes the gallery from `dist/demo-videos/index.json`. Run
without `--site`, it writes the local page, `dist/demo-videos/index.html`, which plays the
run folders' own files. With `--site <folder> --video-base <the release's download URL>
--repo-url <the repository>`, it writes the published page into `<folder>`, with the
thumbnails and subtitles beside it. That folder is the content of the `gh-pages` branch:
it was committed as the branch's only content and pushed. The release was made with
`gh release create demo-videos-2026-12-06 <the 23 MP4 files> SHA256SUMS.txt`. Pages
publishes the branch `gh-pages` (`/`), on 2026-12-07 at 00:35 UTC. Before that, the
repository's Pages was set to a GitHub Actions workflow that had never deployed anything.

The nine Sculpting Light videos were added to the same release on 2026-12-07
(`gh release upload`), so that one address serves every video, and the gallery was written
again with them.

## How they were recorded

```bash
python3 tools/demo/record_videos.py --resonant build/debug/src/main/resonant \
        --output dist/demo-videos --jobs 3
```

- **Profile** `standard`: 1920 x 1080, 30 frames a second, H.264 at quality
  factor 20 (`medium`), 4 x antialiasing, the frame clock (every frame
  rendered, however long it takes), the whole window (the workspace
  composition: the panels a step shows are in the picture).
- **Voice**: the owner's voice, synthesized: a Coqui XTTS v2 model
  fine-tuned on the owner's narration ("Steve"), passed through an RVC
  voice-conversion model (`steve_rvc_30e.pth`; index rate 0, protect 0.33,
  pitch by crepe, 0.5 s of padding). It is generated speech, not a live
  recording; the narration is also on screen. Each run's manifest names the
  engine (`steve-xtts-v2-rvc30`) of every step, and every step was checked to
  be spoken by it. The engine, its models and its set-up stay outside the
  repository (`DEMO_STANDARD.md`, "Voice"). XTTS v2 and models derived from it
  are under the Coqui Public Model License: non-commercial use only. The
  first recordings (before 2026-12-06 18:00 UTC) used `espeak-ng`.
- **Build**: Debug builds of the `track/p30-demo` worktree on 2026-12-06,
  between commits `07245cc2` (when the recordings began, 18:10 UTC) and
  `fd4456de` (the build of 21:31 UTC that recorded E, F, J, K and L), with
  this request's recorder changes; under Xvfb.
- **Checked**: each video by the application with `ffprobe` (codec, size,
  rate, length, the sound track's length against the picture's, the frame
  count against the plan's); a recording without that check is not listed as
  recorded.

## The set

| Demonstration | Length | Size | SHA-256 (start) | Recorded (UTC) |
|---|---|---|---|---|
| A. Resonant overview | 1 min 26 s | 6.6 MB | `98eefabf45e9c845` | 2026-12-06 18:23 |
| B. Acoustic focusing | 1 min 20 s | 5.3 MB | `b894e8d91903c4e2` | 2026-12-06 18:25 |
| C. Passive acoustic focusing | 55 s | 6.5 MB | `d39fa57c96b386f3` | 2026-12-06 18:20 |
| D. Mechanical resonance | 55 s | 6.4 MB | `02a65179172a4c78` | 2026-12-06 18:28 |
| E. RF antenna engineering | 1 min 04 s | 8.2 MB | `46099d3a26b7bf09` | 2026-12-06 21:39 |
| F. Inverse design | 1 min 11 s | 5.3 MB | `65039d5e77a8f46d` | 2026-12-06 21:38 |
| G. Experimental correlation | 2 min 41 s | 9.0 MB | `5985c126e6d69d19` | 2026-12-06 18:40 |
| H. Python automation | 40 s | 2.4 MB | `f9765689e4fdec9b` | 2026-12-06 18:30 |
| I. The Electric Bell | 4 min 12 s | 24.6 MB | `6e45a35e433309e8` | 2026-12-06 19:00 |
| J. The Energy-Focusing Metamaterial | 6 min 37 s | 35.4 MB | `6596b8e4cafca4b5` | 2026-12-06 22:55 |
| K. Architected Matter | 9 min 04 s | 27.1 MB | `9a2405a465f6ed81` | 2026-12-06 22:48 |
| L. From Experiment to Model | 3 min 24 s | 11.4 MB | `da2018952445a0c9` | 2026-12-06 23:06 |
| M. The Energy Ledger | 3 min 01 s | 8.8 MB | `d42bdbe64e1af455` | 2026-12-06 18:49 |
| N. The Resonant Pendulum | 3 min 19 s | 105.4 MB | `c513eb515ba096e4` | 2026-12-06 19:06 |
| O. The Resonant Energy Harvester | 3 min 28 s | 10.8 MB | `105fc333d23321df` | 2026-12-06 19:07 |
| P. The Adaptive Resonator | 3 min 10 s | 11.7 MB | `3511927f741c6420` | 2026-12-06 19:21 |
| Q. Matter That Reconfigures | 3 min 41 s | 14.6 MB | `0761c1ceebd11da6` | 2026-12-06 19:32 |
| R. Computing With Waves | 4 min 55 s | 16.2 MB | `5df41909a31635fa` | 2026-12-06 19:55 |
| S. A Material That Changes Its Mind | 3 min 58 s | 13.0 MB | `70c438b456a7cdd2` | 2026-12-06 20:05 |
| T. The Programmable Physical Computer | 6 min 47 s | 26.3 MB | `11a828e5bc1a854e` | 2026-12-06 20:39 |
| U. A Cooperative Physical Network | 2 min 50 s | 10.2 MB | `5c93f2a643a2b11d` | 2026-12-06 20:26 |
| V. The Living Wave Engine | 2 min 47 s | 50.4 MB | `7ffbddd3302a0555` | 2026-12-06 21:02 |
| W. The Vibrational Matter Fabricator | 3 min 27 s | 95.1 MB | `cc994577f40202d4` | 2026-12-06 21:02 |

## Sculpting Light (REQ-CHAT-20261206-009)

The flagship presentation, "Sculpting Light: Eight Optical Experiments" (`demo-optics-flagship`,
RES-COPT-035), and the eight demonstrations Optics A to H, recorded on 2026-12-07 in the same way.

```bash
python3 tools/demo/record_videos.py --resonant build/req003-debug/src/main/resonant \
        --output dist/demo-videos --only demo-optics-flagship,demo-optics-a-refractive-typography,...
```

- **Profile** `standard`: 1920 x 1080, 30 frames a second, H.264 with AAC, as above.
- **Voice**: the owner's synthesized voice (`steve-xtts-v2-rvc30`), every step. 187 clips; each
  run's manifest was checked for the engine of every narrated step.
- **Build**: a Debug build of the `track/p30-demo` worktree with this request's changes.
- **The flagship's numbers**: its run completed with 22 of 22 checks of the eight designs.
  Every picture in it is a view of a result designed or traced in that run.

| Video | Length | Size | SHA-256 (start) | Recorded (UTC) |
|---|---|---|---|---|
| Sculpting Light: Eight Optical Experiments | 4 min 10 s | 51.0 MB | `b77673ce7a7b2e6d` | 2026-12-07 08:20 |
| Optics A. Refractive Typography | 2 min 31 s | 8.8 MB | `b9d056f4ee6ea879` | 2026-12-07 05:52 |
| Optics B. Grayscale Image Caustics | 2 min 20 s | 8.9 MB | `7c3e2d0e0eaba7f5` | 2026-12-07 06:46 |
| Optics C. Reflective Caustic Sculpture | 2 min 10 s | 6.5 MB | `69f5ec593ce55dbf` | 2026-12-07 06:44 |
| Optics D. Angularly Multiplexed Images | 1 min 50 s | 6.4 MB | `23fe717c0d08d492` | 2026-12-07 06:03 |
| Optics E. Chromatic and Multispectral Caustics | 2 min 03 s | 8.4 MB | `a0b8930331dc4607` | 2026-12-07 06:16 |
| Optics F. Multiple Focal Points and Illumination Patterns | 2 min 06 s | 7.2 MB | `5150b9312dc4a76b` | 2026-12-07 08:08 |
| Optics G. Three-Dimensional Caustic Formation | 1 min 52 s | 7.2 MB | `92f4aba04b5df5a5` | 2026-12-07 07:17 |
| Optics H. Precision Beam Shaping | 2 min 06 s | 6.7 MB | `713cb7acf6397119` | 2026-12-07 06:53 |

What making them found, each fixed before the recordings listed:

- **A mirrored word.** The engineering, ray and presentation views looked at the screen from
  above, through its back: the word read RESONANT mirrored. Every view of a scene but the surface
  view now looks from the side the light reaches the screen (RES-COPT-033).
- **The montage.** The session kept only its latest six runs in full, so the montage could not
  show the first designs again after the later ones. It now also keeps each kept scene's latest
  design (RES-COPT-031).
- **The title card under the panel.** A step that brings the optics panel forward raised its
  dock above the annotations: the window-wide title was cut off at the panel. The annotations,
  and the narration above them, are put back on top each frame.
- **Another scene's result.** Between experiments, the next experiment was introduced over the
  previous experiment's picture. Switching scenes now clears the other scene's result from the
  viewport and the panel, and the flagship shows a chapter card while each experiment is designed.
- **The wrong target.** A configuration with several named targets showed the first of them in
  the Target tab (B showed "abstract", not the portrait its design uses). It now shows the
  selected one. B, C, F and H were recorded again.
- **A faint volume.** G's energy density was drawn on a scale ending at its single densest
  voxel: a faint haze, small in a view framed on the whole layout. The volume view is now framed
  on the volume, and its scale ends at the 99th percentile of the lit voxels. G was recorded again.
- **Length.** The first take of the flagship ran 5 min 14 s, more than the 3 to 4 minutes asked
  for. Its narration was cut from 483 to 309 words and four views were dropped; it now runs
  4 min 10 s.
- **Words.** One line said "in sunlight" over a green picture. The configurations' sun is
  modelled at one wavelength (550 nm), so the line now says "in light of one wavelength".
- **Intelligibility.** Every clip of the nine (187) was transcribed with Whisper (`small.en`) and
  compared word by word with its line, counting "five" and "5", "colour" and "color" as the same.
  Seven lines were misheard: six of the flagship's shortest ("Experiment three: a mirror." was
  heard as "experiment three and the Earth") and one of F's. Each was reworded after candidates
  were synthesized on their own and transcribed by two Whisper models. The flagship and F were
  then recorded again. In the recordings listed:

  | Word match | Clips |
  |---|---|
  | 0.95 or better | 52 % |
  | 0.90 or better | 70 % |
  | 0.85 or better | 78 % |
  | 0.75 or better | 95 % |

  Two short montage and chapter lines are still misheard: "placed" as "flakes" and "mirror" as
  "year". A line that came out clean when synthesized on its own was not always clean in the run,
  so rewording is checked in the recording itself. The words are also on screen and in the
  subtitles.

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
- **Intelligibility.** Every narration clip of the 23 recordings (423 clips) was
  transcribed with Whisper and compared, word by word, with the line it was given:

  | Word match | Clips |
  |---|---|
  | 0.95 or better | 49 % |
  | 0.90 or better | 75 % |
  | 0.85 or better | 87 % |
  | 0.75 or better | 98 % |

  Most of the difference is how the transcript is written ("two" heard as "2",
  possessives, punctuation). A few words are spoken unclearly: "graded" heard as
  "grated" (K), "shunts" as "shots" and "mouth" as "mouse" (T), the first or last
  word of a few clips (E, K). The engine is deterministic: recording a clip again
  gives the same sound, so such a line is corrected by rewording it, not by
  recording again. The narration is also on screen and in the subtitles.
- **Limits.** The voice is synthetic (above). The workspace composition shows the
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
