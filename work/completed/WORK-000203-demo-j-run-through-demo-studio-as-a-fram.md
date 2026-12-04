# WORK-000203: Demo J run through Demo Studio as a frame-clock recording: steps, camera, transitions, synchronized results, comparison, screenshots, video and manifest verified

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-13-5-demonstration-tests-run-e-req-chat-20261128-092.md
**Requirements:** RES-META-034
**Decision:** ADR-000298
**Evidence:** VER-000204
**Test-Suites:** app
**Test-Run:** 20261203T214752-2313791

## Scope

REQ-CHAT-20261128-092 (FEATURE, Prompt 31 step 19, section 13.5): run the Energy-Focusing Metamaterial (Demo J) through Demo Studio and verify all presentation steps, the camera choreography, the visualization transitions, the synchronized numerical results, comparison mode, screenshot generation, video recording and the reproduction manifest.

What existed: `EnergyFocusingDemo.DemoJRunsFromACleanStateAndShowsEveryStepItsRequestLists` runs Demo J unrecorded (every step done, the numbers, the datasets, the exports). Nothing ran it as a recording, so its camera path, the frames, the video and the reproduction record of this demonstration were not checked.

## Implementation

Test-only: no application code changes; Demo J's sequence and profile are unchanged.

- `tests/app/test_energy_focusing_demo.cpp`, `EnergyFocusingDemo.DemoJThroughDemoStudioRecordsItsStepsCameraResultsComparisonScreenshotsVideoAndManifest`: Demo J started from Demo Studio's library (`startProfile`) as a recording on the frame clock (`RecordingClock::Frames`, 10 frames per second, a 960 x 600 window, no narration holds, no voice, nothing played aloud, the video when ffmpeg is found). Its window opens with the wave experiment's segments played 25 times faster instead of the suite's 500 (restored after), so each animated segment spans several frames. Every check reads the run's own records - the run, `run-manifest.json`, `frames/frames.json`, the captures, the exports and the video - never the wall clock (the frame clock puts frame k at k / fps whatever the machine's load; the pattern of facde28 and RES-DEMO-019).

## Tests

What the case verifies, item by item of the request:
- All presentation steps: the 79 steps of the sequence run in order and done, each with its operations in the manifest, each in at least one frame, first seen in the sequence's order; frame k at exactly k / 10 s.
- Camera choreography: each of the five camera steps leaves the camera exactly at its pose, in its last frame and in the run's keyframes (the keyframe in effect at that step); each animated step with a camera ends at its pose; in each of the five animated segments every frame's camera is the eased blend (`render::blend`, `smootherStep`) from the pose the segment began at to its pose, at the fraction n x tempo / (fps x seconds) - 17 frames between the poses.
- Visualization transitions: the picture (the frame's pixel digest) changes at eight steps that change what is shown (the cut-away and back, the isosurface view, the contours over the colour map, the tracers over the streamlines, the uniform slab's energy after the lens's, the exposure after the peak pressure, the plane after the 3D run); the manifest records the presentation's settings (cinematic, side by side).
- Synchronized numerical results: in each segment that spans simulated time, the simulated time of every frame is the segment's start plus the same fraction of its span as the camera's (the picture, the camera and the simulated time move together at the stated tempo); the 11 verification entries (five steps, six profile criteria) passed, and each value equals the step result at its pointer; the comparison's gains, ratio and balance residual equal the focusing runs' numbers.
- Comparison mode: lens against uniform in the plane (ratio above 1.5) and in three dimensions (the comparison's three-dimensional part present), the 3D runs presented side by side for the peak pressure and the exposure (a picture unlike the single view), `efm-1-comparison.json` holding the step's numbers and both runs.
- Screenshot generation: the 15 capture steps each wrote a PNG of the size the step states, all listed in the manifest, all 15 pictures distinct.
- Video recording: with ffmpeg present (it is on this machine) the manifest says written, the file exists with the stated bytes and SHA-256, and the checked duration matches the frames; without it the manifest says not assembled.
- Reproduction manifest: status completed, the profile; the sequence and profile by the SHA-256 of their canonical form, read again from the files in the source tree; the project by its file's SHA-256, also among the datasets read; the frame clock; the solvers; the timing (frames and seconds equal to the frame index); the command line; the stated sources of nondeterminism; both exports by their files' SHA-256.

t2 run 20261203T214752-2313791: PASS, 10 groups (app/gui 221 cases in 3 shards, the new case among them in 63.3 s; app/gui-demos 18 cases; the static audits and layering). Run locally before t2, after merging master: the three `EnergyFocusingDemo` cases passed (the new one in 72 s, 98 frames, 17 of them on an eased camera path; the video written and checked by ffprobe).

## Regression impact and documentation

- Test-only. The case adds about 80 s to a GUI shard (well within its 900 s limit). It restores the playback-rate environment variable it changes, so the other cases of the process are unaffected.
- Docs: RES-META-034 in `docs/requirements/metamaterials.md` (what the recorded run verifies); the validation table of `docs/demos/ENERGY_FOCUSING_METAMATERIAL_DEMO.md`. No ADR: ADR-000298 (Demo J) and the Demo Studio decisions stand.

## Traceability

REQ-CHAT-20261128-092 -> RES-META-034 -> WORK-000203 -> evidence (pending)

## Transitions

- 2026-12-04T02:42:40.922821+00:00 created in active by agent-dev-20261203210017-7d90fb
- 2026-12-04T02:58:23.279483+00:00 active -> completed by agent-dev-20261203210017-7d90fb
