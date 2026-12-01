# WORK-000182: Demo Studio evolution: audit, gap report and one owner of the engine (Prompt 29 step 1)

**Test-Run:** 20261130T194842-374368
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-prompt-29-demo-studio-evolutio-req-chat-20261128-033.md
**Requirements:** RES-DEMO-021
**Decision:** ADR-000296
**Evidence:** VER-000172

## Scope

Step 1 of Prompt 29 (the umbrella request REQ-CHAT-20261128-033): the audit of
the existing Demo Studio before any change, its implementation gap report, and
the decision that one track owns the demonstration schema, the execution engine
and the timeline while the milestone's remaining steps are processed in order.
The lead approved closing the umbrella with this audit and carrying its
acceptance list into step 24 (REQ-CHAT-20261128-056), with the grouping of
steps 2+3, 6+7, 13+14 and 22+23 into shared verification runs. Documentation
only.

## Implementation

- `docs/demos/DEMO_STUDIO_GAP_REPORT.md` (new): what works (formats, the 19
  step actions and the `run` kinds, execution modes, event-based waiting,
  start/stop/restart/pause, time limits, failure handling, checks, manifests and
  screenshots, narration, recording, annotations, the catalog, each with its
  tests); what needs modification (no explicit run state, profile camera and
  visualization fields never applied, comments that list `run` kinds and
  visualization options that are not implemented, `onFailure: continue`
  untested, no run time budget, the instant camera step, the strict version 1
  schema, Demo G outside the laboratory, a catalog that says it is generated
  and is not); what is reused; what is missing, per step and request; the
  visualization capabilities available, including the layer stack, presets and
  GPU budgets of Prompt 28; the demonstration concepts J-N against the physics
  that exists; the external tools; the ownership, order and grouping; where the
  acceptance list is checked.
- RES-DEMO-021 (`docs/requirements/automation.md`); ADR-000296; rows in
  `docs/requirements/requirements.txt`, `DECISIONS.md`,
  `docs/decisions/decisions.txt`; pointers in `docs/README.md` and
  `docs/demos/DEMO_SYSTEM_ARCHITECTURE.md`.
- The audit read the sources and tests (src/core/demo, src/app/DemoController,
  DemoStudioPanel, src/render camera, src/core/visualization and the render
  layers, demos/, docs/demos/, tests/app and tests/core demo tests, the
  laboratory, accounting, oscillators, matter and full-wave focusing modules).

## Tests

No code changed, so no build or suite applies. The audits (doc_integrity,
drift, the repository-content tests) run in the linked t2.

## Regression impact and documentation

- Documentation only.
- Coordination: the owner of the visualization layer stack (Birch, Prompt 28)
  was asked how the stack will be exposed to the application before step 6
  changes anything there.

## Traceability

REQ-CHAT-20261128-033 -> RES-DEMO-021 -> WORK-000182 -> evidence (pending)

## Transitions

- 2026-12-01T00:48:01.856148+00:00 created in active by agent-dev-20261128230635-217366
- 2026-12-01T00:49:44.840246+00:00 active -> completed by agent-dev-20261128230635-217366
