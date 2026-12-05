# ADR-000297: The demonstration definition and explicit run states

**Status:** ACCEPTED
**Date:** 2026-12-02
**Requests:** REQ-CHAT-20261128-034 (Prompt 29 step 2, demonstration
definition), REQ-CHAT-20261128-035 (step 3, demonstration execution, state,
step execution and failure recovery)
**Requirements:** RES-DEMO-022, RES-DEMO-023 (`docs/requirements/automation.md`)
**Builds on:** ADR-000215 (Demo Studio), ADR-000252 (deterministic recording),
ADR-000280 (video export), ADR-000296 (one owner of the engine)

## Context

The audit of Prompt 29 (`docs/demos/DEMO_STUDIO_GAP_REPORT.md`) found the
following gaps:

- a profile that does not say what a demonstration is meant to teach, which
  physics it needs, what it checks or how it is exported;
- `camera` and `visualization` fields that were parsed and never applied;
- step comments that promised parameters the engine does not implement;
- no explicit run state: the engine's flags (running, paused, a private wait
  kind) and the manifest's status string were all there was;
- `onFailure: continue` was possible after any step, including a calculation;
- a failure left only the step's message.

Steps 2 and 3 of the milestone share one verification run (ADR-000296).

## Decision

1. **The definition extends version 1 of the profile format.** The new
   fields are optional, so every existing profile is read unchanged, and the
   format's version stays 1. Versioning with migration is step 14
   (REQ-CHAT-20261128-046). The new fields are: `objective`,
   `learningObjectives`, `capabilities`, `simulation`, `geometry`,
   `materials`, `timing.budgetSeconds`, `verification` and `export`.
   Existing fields cover identity, description, datasets, sequence,
   presenter notes, expected observations and duration.
2. **Capabilities are a closed vocabulary.** It is the `run` kinds plus the
   calculating step actions. `checkDefinition` matches a profile that
   declares capabilities against its sequence when the library loads. A
   declared list is therefore never out of date.
3. **A numerical verification criterion is a JSON pointer and a range.** The
   pointer reads a number that the run itself produced: the result an earlier
   step recorded, or a JSON file an `export` step wrote through the
   automation contract. Nothing is computed by the criterion, so it cannot
   hide a calculation of its own. Profile criteria are evaluated when the
   sequence completes; a failing one turns the run into `failed`. The `verify`
   step evaluates one criterion at its place in the sequence. The mechanics
   `run` step records its modal frequencies as numbers (`frequenciesHz`) so
   that a criterion can read them. Demonstration D checks its first mode
   against the Euler-Bernoulli cantilever.
4. **The initial view is applied.** The profile's `camera` and
   `visualization` are checked with the same rules as the `camera` and
   `visualization` steps. They are applied after the first `open-project`
   step, or before the first step of a sequence that opens no project. The
   step parameters that the engine never implemented were removed from the
   documented vocabulary: the `run` kinds `em.steer` and `em.taper`, and the
   visualization parameters `slices`, `mode` and `component`. The
   visualization parameters are now refused when the sequence is checked.
5. **The export configuration is a default, not an override.** Demo Studio
   preselects the recording profile and the package from it; the command line
   keeps its own options, which are explicit.
6. **The run state is derived, not stored.** `DemoController` derives one of
   ten states (`src/core/demo/RunState`) from what it is doing, at the points
   where that changes (`publishState()`). It records each change with its
   time. A fixed table names the allowed transitions. A derived state cannot
   drift from the engine's real condition. The table turns an unexpected
   combination into a logged, flagged engine error instead of a silent one.
7. **Run modes are a label of how a run was started**: interactive,
   presenter, unattended, recording, replay. Replay is a recording on the
   frame clock, whose determinism RES-DEMO-019 already guarantees. No new
   execution path is added.
8. **Step operations are a classification, not a new step model.** Every
   existing action keeps its implementation. `stepOperations()` says which of
   the ten kinds a step performs. Only `marker`, `wait` and `verify` are new
   actions. An action the classification does not know counts as scientific:
   the safe side for failure handling.
9. **Failure recovery.** A failed run writes `failure.json` (context and the
   run's log entries) and restores a safe application state: animations,
   presentations and presenter mode the run switched on are switched off. It
   keeps the project and its results: they are the user's evidence of what
   happened. `onFailure: continue` is refused on scientific steps and steps
   with checks, so a run never goes on after a calculation or a check failed;
   other steps may continue, and the run's message names them.

## Consequences

- Later steps of Prompt 29 add to the profile (camera choreography, timeline,
  versioning) and to the step operations without changing these fields.
- A demonstration whose numbers drift outside their stated range fails in the
  test that runs every bundled demonstration.
- Bundled demonstrations other than D gain their definitions when they are
  upgraded (step 15, REQ-CHAT-20261128-047).
- New step actions added by other tracks (for example `layers` of the
  visualization workspace) should be classified in `primaryKind()`. Until
  they are, they count as scientific.
