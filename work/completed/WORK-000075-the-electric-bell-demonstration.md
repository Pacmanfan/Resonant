# WORK-000075: The Electric Bell demonstration

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-viii-the-electric-bell-de-req-chat-20261128-070.md
**Requirements:** RES-BELLDEMO-001, RES-BELLDEMO-002, RES-BELLDEMO-003, RES-BELLDEMO-004, RES-BELLDEMO-005, RES-BELLDEMO-006
**Decision:** ADR-000251
**Evidence:** VER-000072
**Test-Suites:** core, gui, cmake, layering, audits
**Test-Run:** 20261129T124546-1005247

## Scope

Prompt 30 Part VIII: the flagship demonstration "The Electric Bell" in Demo Studio
(`demo-i-electric-bell`), built on the chain that is solved (REQ-CHAT-20261128-057..064):
eight scenes from the system to the engineering conclusion, narrated (DEMO_STANDARD),
at about three and a half minutes, nothing waiting on a calculation, every number
calculated in the run and every narrated number checked against it. The unmodelled
stages (the bell's shell, a Helmholtz resonator, the air around the resonator) are
stated on screen and in the limitations; none is drawn as if it existed.

## Implementation

- `src/core/coupling/BellDemonstration.{h,cpp}`: one calculation of everything shown
  (chain at the drive at reduced-order and modal fidelity, frequency responses with
  load / open / short, load sweep with most-power and best-efficiency loads, response
  from rest, operating conditions, modes, energy diagnostics) and the reconstruction
  along the beam (`bellBeamProfile`, `bellGeneratedCharge`).
- The source's pressure field with the baffle's image, harmonic and from switch-on, is
  REQ-CHAT-20261128-065's (`coupling/ElectricBellSpatial`, `bellPressureSnapshot`,
  `bellPressureField`): used, not duplicated.
- `src/app/BellPresentationController.{h,cpp}`: the presentation (volume with a cut
  slice, the deformed beam, presentation solids, the overlay of numbers, plots, the
  energy flow, the conclusion and limits), three stated clocks, eased camera moves,
  the `bell` demo action with `says` checks, report export and `expect` checks; the
  calculation starts when a project with a bell is opened.
- `src/app/ViewportWidget`: presentation solids drawn while the scene is hidden.
- `src/app/DemoController`, `src/core/demo/Demo.cpp`: the `bell` action; Back re-shows
  `show` steps. `src/app/MainWindow`: the controller and Tools > THE ELECTRIC BELL.
- `examples/conversion/electric-bell.resonant` (extension `electricBell` in the 063
  workspace format), the profile, sequence (42 steps, 21 narrated) and presenter notes,
  the manifest entry; the scenario file updated (partly ready; the Helmholtz stage
  partial, with why).

## Tests

- `tests/core/test_bell_demonstration.cpp`: `BellDemonstration.EveryReadingIsTheChainsOwnSolution`,
  `.TheReconstructedChargeIsTheModelsCoupling` (independent: quadrature of the
  reconstructed strain against the closed-form theta, lumped and modal, full and
  partial electrodes), `.TheProfileFollowsTheModel`, `.RefusesWhatItCannotShow`;
  `BellDemonstrationField.TheFieldOnTheFaceIsTheBlockedPressure` (the field as the demonstration uses it).
- `tests/app/test_electric_bell_demo.cpp`: `ElectricBellDemo.TheDemonstrationRunsToCompletionAndEveryNarratedNumberAgrees`,
  `.ANarrationThatStatesAnotherNumberFailsItsStep`, `.ThePresentationDrawsTheCalculatedState`.
- Existing suites that now include the demonstration: `Demo.EveryBundledDemonstrationLoadsAndTellsItsStory`,
  `DemoNarration.EveryBundledDemonstrationIsNarratedHonestly`, `DemoScenarios.*`, `DemoTours.*`,
  `Examples.EveryExampleProjectLoads`, `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults`.

## Regression impact and documentation

- Shared app files changed additively (a new action branch, a new controller, a new
  viewport list); the Living Wave Engine's `animate` path is unchanged.
- Documentation: `docs/requirements/electric_bell_demonstration.md` (RES-BELLDEMO-001..006),
  ADR-000251, `docs/demos/ELECTRIC_BELL_DEMO.md`, `help/src/ui/electric-bell.md`,
  `docs/demos/DEMO_CATALOG.md`, `docs/demos/DEMO_SCENARIOS.md`, `docs/README.md`,
  `IMPLEMENTATION_STATUS.md`, `examples/README.md`, `examples/conversion/README.md`,
  `DECISIONS.md`, `docs/help/DOCUMENTATION_COVERAGE.md`.

## Limitations

- A prescribed tone (no bell shell), no Helmholtz resonator in the chain, the air not
  solved around the resonator, reduced-order with a modal check, reconstructed
  strain / field / charge, schematic leads and resistor, handbook constants; nothing
  measured. All stated on screen and in `docs/demos/ELECTRIC_BELL_DEMO.md`.
- The scenario's planned 60-90 s is shorter than the owner's chosen pace (about
  three and a half minutes); recorded in `docs/demos/DEMO_SCENARIOS.md`.
- The recorded video in the owner's voice is made after publication (REQ-CHAT-20261128-071
  carries the presentation-quality work).

## Traceability

REQ-CHAT-20261128-070 -> RES-BELLDEMO-001, RES-BELLDEMO-002, RES-BELLDEMO-003, RES-BELLDEMO-004, RES-BELLDEMO-005, RES-BELLDEMO-006 -> WORK-000075 -> evidence (pending)

## Transitions

- 2026-11-29T16:47:48.625187+00:00 created in active by agent-dev-20261129104852-c8369e
- 2026-11-29T18:00:04.400375+00:00 active -> completed by agent-dev-20261129104852-c8369e
