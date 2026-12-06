# WORK-000273: Demonstration T shows its views and PAPN-1's field, played with the recorded frames

**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-12-06-demonstration-t-the-programmab-req-auto-20261206-007.md
**Requirements:** RES-PHC-049, RES-PHC-080
**Evidence:** VER-000278
**Test-Suites:** app
**Test-Run:** 20261206T051926-283013

## Scope

Found reviewing the recorded demonstration videos (REQ-CHAT-20261205-002). For most of its 6 min 35 s,
Demonstration T (The Programmable Physical Computer) showed the Physical Computing Studio on the
design's JSON with an empty box while its status reported views computed, and its PAPN-1 ending
showed the pistons on a grey grid without the field.

Causes:
- The Studio's Run page, where the views are plotted, was never brought to the front. Fixed with
  Demonstration R (REQ-AUTO-20261206-005, 9cde2942); this request checks T on its own frames.
- PAPN-1's drawn network (resonators, cavities, necks, pistons) and its two mouths lay over the field
  plane through the necks, and the grid crossed it.
- A new full-wave run kept the frame index of the previous one, so the shorted run's playback
  started wherever the open run's had stopped.
- The Studio's field playback ran on a real-time timer that the frame clock did not drive: a recorded
  frame takes 70-230 ms to draw and save, so in R's and T's videos the field played two to seven
  times too fast, unevenly.
- With the field on screen, its narration claimed the combining cavity "fills" and "stays far
  quieter" there. Its pressure (0.26 Pa open, 0.07 Pa shorted) is too small for the field's colour
  scale (resonator 1 at 13 Pa); the difference is in the cavity's view.

## Implementation

- src/app/PhysicalComputingController.cpp/.h: `setFrameLocked`, `advancePlayback(seconds)`. While
  frame-locked, the timer does not move the field; each recorded frame advances it by its playback
  time at the playback rate (15 field frames a second), the fractions owed.
- src/app/DemoController.cpp: the Studio's playback is frame-locked with the other animations for a
  recording on the frame clock, advanced in frameTick and released at the end.
- demos/sequences/demo-t-programmable-physical-computer.json (44 to 51 steps):
  - `papn-network` without grid or axes; `papn-hide` (network-visibility) and the two mouths hidden
    (`scene.set`) after it; the network, the mouths, the grid and an overview back before the
    conclusion;
  - `papn-open-play` and `papn-short-play` play from frame 0;
  - their narration says what the field shows and points to the piston and the combining cavity.
- demos/presenter_notes/demo-t-programmable-physical-computer.md: steps regenerated from the sequence.
- demos/assets/demo-t-programmable-physical-computer/*: the preview recaptured at `propagate-view` (it
  showed the Design page and an empty box); its results summary now includes PAPN-1's runs.
  docs/demos/DEMO_CATALOG.md regenerated; DEMONSTRATION_COVERAGE.md unchanged.

## Tests

- PhysicalComputingPanelTest.InARecordingTheFieldPlaysWithTheFrames (new): frame-locked, 300 ms of
  wall clock move nothing, one second of playback moves 15 frames, half a frame is owed, a stopped
  playback does not move, unlocked the timer plays again. Without the lock it fails at the first check.
- T's views checked on 1920 x 1080 frames of its own steps: the filter's error, the transfer after
  reprogramming, PAPN-1's field at the burst's peak (frame 75) open and shorted, the combining
  cavity's view in both states, the overview.

## Test runs

- t2 20261206T051926-283013: PASS (app/gui 316 cases, app/gui-demos 46, audits; core/unit cached from
  20261206T041737-9539, its binary relinked and unchanged).

## Regression impact and documentation

- The frame lock changes every recording that plays a Studio field: R's and T's (both re-recorded).
  Interactive playback is unchanged.
- RES-PHC-049 and RES-PHC-080 amended; requirements.txt notes it.
- docs/computing/DEMO_T.md: stage 14.

## Traceability

REQ-AUTO-20261206-007 -> RES-PHC-049, RES-PHC-080 -> WORK-000273 -> evidence (pending)

## Transitions

- 2026-12-06T10:18:59.744395+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-06T10:36:40.275126+00:00 active -> completed by agent-dev-20261204224355-fd84e4
