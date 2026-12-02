# Request: # PART IX — METAMATERIAL DESIGN WORKSPACE

Integrate the new capability into the

**Request ID:** REQ-CHAT-20261128-089
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:39:05-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PART IX — METAMATERIAL DESIGN WORKSPACE

Integrate the new capability into the existing Resonant application.

Provide a coherent workspace with:

1. Geometry editor.
2. Unit-cell editor.
3. Material assignment.
4. Periodic assembly controls.
5. Wave source configuration.
6. Boundary conditions.
7. Solver configuration.
8. Dispersion analysis.
9. Wave propagation analysis.
10. Effective-property analysis.
11. Optimization.
12. Visualization.
13. Results and validation.

Do not duplicate existing geometry, material, optimization, or visualization interfaces.

Reuse the existing project and revision model.

## 9.1 Guided workflow

Provide a guided workflow:

1. Select a wave domain.
2. Create or import geometry.
3. Define the unit cell.
4. Assign materials.
5. Configure periodicity.
6. Define excitation.
7. Select analysis type.
8. Run simulation.
9. Inspect results.
10. Evaluate energy behavior.
11. Optimize geometry.
12. Compare design revisions.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Integrate, new capability
  - evidence: 'Integrate' [head]; 'new capability' [head]; 'Provide' [body]; 'Reuse' [body]; 'Provide' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 16 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Metamaterial design workspace. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 16 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Metamaterial design workspace. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000176
- Evidence: pending
