# WORK-000082: Demonstration I with the struck hand bell: strike, ringing, sound, resonator, chain

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-10-1-new-demonstration-i-the-e-req-chat-20261128-048.md
**Requirements:** RES-BELLDEMO-008, RES-BELLDEMO-009, RES-BELLDEMO-010
**Decision:** ADR-000255
**Evidence:** VER-000088
**Test-Suites:** core, gui, cmake, layering, audits
**Test-Run:** 20261129T171333-3398336

## Scope

REQ-CHAT-20261128-048 (10.1, Demonstration I: "Introduce the bell geometry ... Present the
final numerical results"), taken over by the p30-demo track after the owner rejected the
point-source demonstration of REQ-070/071 ("I would have expected to see an actual bell being
struck. This is not what we agreed on."). The demonstration now starts from a hand bell struck
by its clapper and follows its computed sound through a Helmholtz resonator and a
piezoelectric cantilever into a load, with the bell's computed ringing heard.

## Resolution

The owner decided (2026-11-29, relayed by the lead):
1. the bell is a **hand bell struck by its clapper**;
2. the bell's **computed ringing must be heard** in the live demonstration and in the video
   (provenance computed: nothing recorded or invented);
3. a **Helmholtz resonator** tuned to a bell partial sits between the bell and the cantilever:
   bell -> sound -> Helmholtz resonator -> piezoelectric cantilever -> load.
The physics is REQ-CHAT-20261129-006 (the struck bell), -009 (the resonator) and -011 (the
two-way cavity-beam coupling, after this work found that the one-way coupling of 009 gave the
cantilever more energy than the sound delivered at the mouth). The lead ruled that this work
implements the computed sound in the demonstration standard (Demo paths registered
concurrently, additive; the p29-demo owner agreed and asked for the writing step and digest in
the manifest).

## Implementation

- `src/core/coupling/BellDemonstration.{h,cpp}`: `computeStruckBellPreview` (the bell's modes,
  the strike, its surface, its placement, and the prime, the retuned cantilever and the
  resonator chosen as the ringing chooses them) and `computeStruckBellDemonstration` (the
  ringing with the display's field grid, the chain's readings on the cantilever as driven, a
  finely sampled copy of the chain, and the same strike fed to the given cantilever, to ten
  times the load and to the cantilever without the resonator); `handBellSurface` (the boundary
  of the 20-node mesh), `handBellPlacement`, `struckBellPartialEnvelope`,
  `struckBellToneEnvelope`. The calculation refuses a ringing that tuned or placed anything
  otherwise than the preview drew it.
- `src/app/BellPresentationController.{h,cpp}`: eleven scenes (system, strike, ringing,
  radiation, resonator, mechanics, transducer, electrical, energy, exploration, conclusion),
  the strike/ring/run/mode/cycle clocks, the bell cut away for the strike, each partial's shape
  at its own stated factor, the decay in dB per tone, the sound field slice, the resonator cut
  away with its outline, the record by key for the narration check (bell, strike, partials,
  sound, resonator, chain, comparisons), the `sound` operation writing the bell's WAV, a
  session result per configuration, two background jobs.
- `src/core/demo/Demo.{h,cpp}`, `src/app/DemoController.{h,cpp}`: a step's sound may be
  computed (`output`): resolved in the run folder when its step begins (missing = the step
  fails), named `computed` with the writing step and its SHA-256, mixed into recordings, played
  live through a second player (never while recording).
- `demos/sequences/demo-i-electric-bell.json` (49 steps, 24 narrated), its profile, presenter
  notes and manifest entry.

## Tests

- Core: `BellDemonstration.TheBellsSurfaceIsTheBoundaryOfItsMesh`,
  `TheClapperFollowsTheStrikesRecord`, `TheStruckBellsReadingsAreTheRingingsOwn`,
  `TheStruckBellRefusesWhatItCannotShow`; `DemoNarration.AStepMayPlayASoundItsDemonstrationComputed`.
- GUI: `ElectricBellDemo.TheDemonstrationRunsToCompletionAndEveryNarratedNumberAgrees`,
  `ANarrationThatStatesAnotherNumberFailsItsStep`, `TheStrikeIsDrawnFromTheCalculation`,
  `ThePresentationDrawsTheCalculatedState`, `EachSceneShowsItsKeyNumberLargeEnoughToRead`,
  `TheBellsComputedSoundIsWrittenAndNamedComputed` (rewritten for the struck bell).

## Regression impact and documentation

- The prescribed-tone presentation of REQ-070/071 is replaced; `coupling::computeBellDemonstration`
  is unchanged and used for the chain's readings. The demonstration standard gains a sound kind
  (additive; supplied sounds unchanged).
- Documentation: RES-BELLDEMO-008..010 (`docs/requirements/electric_bell_demonstration.md`),
  RES-DEMO-017 (`docs/requirements/automation.md`), ADR-000255, `docs/demos/ELECTRIC_BELL_DEMO.md`,
  `docs/demos/DEMO_STANDARD.md`, `docs/demos/DEMO_SEQUENCE_FORMAT.md`, `docs/demos/DEMO_CATALOG.md`,
  `help/src/ui/electric-bell.md`, `IMPLEMENTATION_STATUS.md`, `DECISIONS.md`.

## Limitations

- An illustrative bell with assumed damping; one-way air coupling; a lumped resonator; a
  reduced-order cantilever; the radiated numbers carry the two-resolution change as their
  uncertainty. All stated on screen and in the documentation.
- The struck bell takes tens of seconds to calculate; the sequence narrates the system and the
  strike meanwhile, and a slow machine can make the step that needs the sound wait.
- Live playback of the computed sound needs an audio player; the frame-clock guard of
  REQ-CHAT-20261128-041 is added when that request lands.

## Traceability

REQ-CHAT-20261128-048 -> RES-BELLDEMO-008, RES-BELLDEMO-009, RES-BELLDEMO-010 -> WORK-000082 -> evidence (pending)

## Transitions

- 2026-11-29T19:43:14.677187+00:00 created in active by agent-dev-20261129104852-c8369e
- 2026-11-29T22:34:01.972878+00:00 active -> completed by agent-dev-20261129104852-c8369e
