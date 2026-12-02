# WORK-000186: The demonstration definition: objectives, capabilities, configuration, initial view, time budget, numerical verification, export defaults (Prompt 29 step 2)

**Test-Run:** 20261202T140913-780755
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-2-1-demonstration-definition-e-req-chat-20261128-034.md
**Requirements:** RES-DEMO-022
**Decision:** ADR-000297
**Evidence:** VER-000193
**Test-Suites:** core, app

## Scope

Step 2 of Prompt 29 (REQ-CHAT-20261128-034): each demonstration describes its
identity, name, description, scientific objective, learning objectives,
required physics capabilities and datasets, initial simulation configuration,
geometry, materials, visualization configuration, sequence, camera, presentation
text, presenter notes, timing, expected observations, numerical verification
criteria and export configuration. Processed as one batch with step 3
(REQ-CHAT-20261128-035, WORK-000187): one verification run (ADR-000296, the
lead's approval of the 034+035 batch).

## Implementation

- `src/core/demo/Demo.{h,cpp}`: optional definition fields in version 1 of the
  profile format (`objective`, `learningObjectives`, `capabilities`,
  `simulation`, `geometry`, `materials`, `timing.budgetSeconds`,
  `verification`, `export`), read, validated and written back; the
  capabilities vocabulary (`physicsCapabilities()`); the quantities of each
  visualization domain; `validateCameraParams` and
  `validateVisualizationParams` used for the profile's initial view and for
  the `camera` and `visualization` steps; `VerificationCriterion` (a JSON
  pointer into a step's result or an exported file, and a range),
  `evaluateCriterion`; `checkDefinition` (capabilities against the sequence,
  a criterion's step and file) called when the library loads; the run
  manifest's `definition` and `verification`; the step comments no longer
  name the `run` kinds and visualization parameters the engine does not
  implement; the new step actions `marker`, `wait` and `verify` in the
  vocabulary and checked before a run (their execution is WORK-000187).
- `demos/profiles/demo-d-mechanical-resonance.json`: the whole definition,
  with the first natural frequency checked against the Euler-Bernoulli
  cantilever (16.33 Hz, within 3 %).
- `demos/profiles/demo-v-living-wave-engine.json`: its initial
  `visualization` named a domain that does not exist (`wave`), which the
  stricter check refuses; the wave experiment's mode is set by its sequence,
  so the entry is removed.
- ADR-000297; RES-DEMO-022 (`docs/requirements/automation.md`); rows in
  `docs/requirements/requirements.txt`, `DECISIONS.md`,
  `docs/decisions/decisions.txt`; `docs/demos/DEMO_PROFILE_FORMAT.md`.

## Tests

- `tests/core/test_demo.cpp`: `DemoDefinition.AProfileDescribesItsObjectivesConfigurationAndChecksAndKeepsThemThroughJson`,
  `AWrongDefinitionIsRefusedWithTheReason`,
  `AProfileMatchesItsSequenceCapabilitiesStepsAndExports`,
  `ACriterionChecksTheComputedNumberAndSaysWhy`,
  `MarkersWaitsAndVerificationStepsAreCheckedBeforeARun`,
  `DemonstrationDDescribesEveryPartOfItsDefinitionAndChecksItsFirstModeAgainstTheory`
  (the criterion's range against an independent Euler-Bernoulli calculation).
- In the app (with WORK-000187): `DemoStudioTest.AProfilesInitialViewNumericalChecksAndTimeBudgetApplyToItsRun`;
  `EveryDemonstrationRunsFromACleanStateWithRealResults` now checks
  demonstration D's computed first mode.

## Regression impact and documentation

- Every bundled profile and sequence still loads (the stricter camera and
  visualization checks refused only demonstration V's descriptive `wave`
  entry). A profile without the new fields is read as before.
- Limitations (IMPLEMENTATION_STATUS.md): only demonstration D gives the
  whole definition so far; a criterion checks one number against a range; the
  command line does not read the export defaults.

## Traceability

REQ-CHAT-20261128-034 -> RES-DEMO-022 -> WORK-000186 -> evidence (pending)

## Transitions

- 2026-12-02T16:37:43.944891+00:00 created in active by agent-dev-20261128230635-217366
- 2026-12-02T19:18:32.207289+00:00 active -> completed by agent-dev-20261128230635-217366
