# WORK-000078: The Electric Bell demonstration: presentation quality and the recording

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-8-3-presentation-quality-use-c-req-chat-20261128-071.md
**Requirements:** RES-BELLDEMO-007
**Decision:** ADR-000251
**Evidence:** VER-000075
**Test-Suites:** core, gui, cmake, layering, audits
**Test-Run:** 20261129T134559-1520757

## Scope

Prompt 30 Part VIII.3: the presentation quality of Demonstration I (framing, transitions,
synchronized views, annotations, readable callouts, units, colour scales, pacing) and a
recording suitable for a technical presentation, in the owner's voice.

## Implementation

- `src/app/BellPresentationController`: a key-number callout per scene (blocked
  pressure, tip amplitude, voltage, average power, efficiency, the change with the
  operating point, the two best loads), drawn large in the lower left with what it is;
  the overlay's fade-in on a scene change (REQ-070) kept; "periods" segments keep the
  steady state's phase continuous across steps.
- `demos/sequences/demo-i-electric-bell.json`: the narration trimmed to about 173 s of
  speech (the first recording in the owner's voice ran 4:18); every narrated segment
  timed to its synthesized line; one slow-motion rate (a period in three seconds);
  side views of the beam in the transducer and coupling scenes; no captures inside
  the narrated flow (a capture hid the narration for a moment). 40 steps.
- Profile, presenter notes, manifest and catalog follow the sequence.

## Tests

- `ElectricBellDemo.EachSceneShowsItsKeyNumberLargeEnoughToRead` (new): the callout is drawn
  in every scene that has one, and the overview leaves its place empty.
- `ElectricBellDemo.*`, `DemoStudioTest.*`, `DemoNarration.*`, `Demo.*` cover the changed
  sequence (every narrated number still agrees with the run).

## Regression impact and documentation

- Only the bell's own presentation and sequence change.
- Documentation: RES-BELLDEMO-007 in `docs/requirements/electric_bell_demonstration.md`,
  `docs/demos/ELECTRIC_BELL_DEMO.md` ("Presentation"), `IMPLEMENTATION_STATUS.md`,
  `docs/requirements/requirements.txt`, `docs/demos/DEMO_CATALOG.md`.

## Limitations

- The recorder captures the window on the wall clock: about 8 distinct frames per
  second at 1920 x 1184 on the development machine (the video is 30 fps with repeated
  frames). A frame-locked recording clock is REQ-CHAT-20261128-041's.
- The kept recordings are outside the repository (the owner's cloned voice).

## Traceability

REQ-CHAT-20261128-071 -> RES-BELLDEMO-007 -> WORK-000078 -> evidence (pending)

## Transitions

- 2026-11-29T18:15:47.560048+00:00 created in active by agent-dev-20261129104852-c8369e
- 2026-11-29T18:58:10.351808+00:00 active -> completed by agent-dev-20261129104852-c8369e
