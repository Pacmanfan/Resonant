# WORK-000237: Programmable structures stage 10: verification against closed forms, fidelity classes and the milestone's acceptance

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-22-testing-and-scientific-veri-req-chat-20261128-142.md
**Requirements:** RES-PGM-045
**Evidence:** VER-000238
**Test-Suites:** core, app, layering, audits

## Scope

REQ-CHAT-20261128-142, stage 10 of 10 of Prompt 35 (programmable matter and reconfigurable wave
structures): section 22 (testing and scientific verification), 23 (fidelity, limitations and
scientific honesty), 25 (documentation and governance) and 27 (completion criteria). Stages 1 to 9
(RES-PGM-001..044) had implemented and tested most items; this stage maps every listed item to its test
and independent reference, adds closed-form checks where the earlier tests compared configurations only
with each other, states every capability's fidelity class, and classifies the completion criteria.

Audit, item by item (existing = implemented and tested before this request; added = this request):

- 22.1 geometry and configuration: all eight items existing (`ProgrammableStructure.*`, `ProgrammableGeometry.*`).
- 22.2 connectivity and topology: switchable states, graph, components, topology changes and the
  mechanical interpretation existing; connection creation and removal (with the configurations that
  named a removed connection made stale) added, with the path graph's algebraic connectivity.
- 22.3 reconfiguration mechanics: all eight items existing (`ProgrammableTransitions.*`, path checks).
- 22.4 structural physics: added closed forms per configuration (one cantilever in five configurations:
  statics, root stress, strain energy, reactions, a compliant root mount as a boundary-condition change,
  a hooked weight as configuration-dependent mass, the frequency equations of each boundary condition,
  the exact tip receptance); the portal, truss, Euler-load and PWS-1 plate checks existing.
- 22.5 wave physics: added a gate that shuts a branch of a T junction (the junction's 1/9 and 4/9
  split, the quarter-wave stub's closed form at five frequencies, lossless balance); routing, the
  telescoping neck, the cell's dispersion and the power balance existing.
- 22.6 control and actuation: existing, except a failed transition's handling (the structure's document
  unchanged after a refused perform) and the completed transition kept with the project, added. A
  failure part-way through a motion is not modelled (stated).
- 22.7 energy accounting: all seven items existing (`ProgrammableTransitions.*`, `ProgrammableEnergy.*`).
- 22.8 GUI and automation: existing except project persistence through the project file in the GUI
  (added) and structure creation through the service (added); the panel creates no new structure
  (stated, deferred).
- 23: every capability's fidelity class in one vocabulary in the service's catalog, with the classes no
  capability claims (added); the classification table in the validation document.
- 25 and 27: the documents mapped, the 26 completion criteria classified, the deferred capabilities in
  the roadmap.

No model disagreed with its closed form beyond the numerical error: the cantilever's statics agree to
1e-8, its first modes to 1e-5, its receptance to 1e-4, the junction's split and the stub to 1e-9. One
behaviour of the lossless duct network was found and is stated rather than changed: a lossless duct of
an exact number of half wavelengths is refused (its two-port admittance is singular there; the refusal
names the duct and asks for wall losses).

## Implementation

- `src/core/coupling/ProgrammableOperations.cpp`: the catalog's `fidelityVocabulary`, `fidelityClasses`
  (configuration, designer state change, connection switch, manual and actuated transitions, structural,
  wave, cell, laboratory: their classes and model) and `notClaimed`; the wave, structural and cell model
  texts are the result structures' own fidelity strings.

## Tests

- `tests/core/test_programmable_verification.cpp` (new, 7 cases):
  `ProgrammableVerification.AConnectionAddedAndRemovedChangesTheGraphAndTheConfigurationsThatNamedIt`,
  `ProgrammableVerification.ACantileverFollowsTheEulerBernoulliClosedFormsInEveryConfiguration`,
  `ProgrammableVerification.ItsModesAndForcedResponseFollowTheFrequencyEquationsOfEachConfiguration`,
  `ProgrammableVerification.AGateThatShutsABranchTurnsItIntoAQuarterWaveStub`,
  `ProgrammableVerification.AFailedTransitionChangesNothingAndACompletedOneIsKeptWithTheProject`,
  `ProgrammableVerification.TheServiceCreatesAndDeletesAStructureThroughTheCoresChecksAsUndoableSteps`,
  `ProgrammableVerification.EveryCapabilityStatesItsFidelityClassAndWhatItDoesNotClaim`. The frequency
  equations are solved in the test by bisection, checked against the tabulated roots.
- `tests/app/test_programmable_panel.cpp`: `ProgrammablePanelTest.TheStateConfigurationsAndTransitionHistoryAreKeptWithTheProjectFile`.
- Existing programmable tests rerun unchanged.

**Test-Run:** 20261204T110351-2913398 (t2, PASS: core/unit 1901 cases, app/gui 270, app/gui-demos 39, audits, layering)

## Regression impact and documentation

- Additive: three keys in the programmable catalog; no result or behaviour changes.
- Documentation: `docs/programmable/PROGRAMMABLE_STRUCTURE_VALIDATION.md` (new: catalogue, fidelity
  classes, documentation map, completion criteria, deferred capabilities), RES-PGM-045 in
  `docs/requirements/programmable_structures.md`, `docs/requirements/requirements.txt`,
  `docs/programmable/WORKSPACE_AND_AUTOMATION.md`, `docs/architecture/PROGRAMMABLE_STRUCTURES_ARCHITECTURE.md`,
  `docs/architecture/roadmap.md` (M35 delivered, deferred capabilities), `IMPLEMENTATION_STATUS.md`
  (three stale stage-1 notes brought up to date, the verification row), `docs/README.md`.
- Stated limitations: verification against closed forms, not validation against a built structure; a
  failure part-way through a motion is not modelled; the panel does not create structures; the CMake
  build and CTest run in t3 and the periodic master check, not in this request's t2.

## Traceability

REQ-CHAT-20261128-142 -> RES-PGM-045 -> WORK-000237 -> evidence (pending)

## Transitions

- 2026-12-04T15:44:07.953295+00:00 created in active by agent-dev-20261204103256-eeab5e
- 2026-12-04T16:23:56.117750+00:00 active -> completed by agent-dev-20261204103256-eeab5e
