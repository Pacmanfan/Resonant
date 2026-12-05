# Request: ## 10.2 New demonstration J — Energy-Focusing Metamaterial

Scientific objective

**Request ID:** REQ-CHAT-20261128-049
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:36:01-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> ## 10.2 New demonstration J — Energy-Focusing Metamaterial

Scientific objective:

Demonstrate geometry-driven wave interaction and energy redistribution.

Sequence:

1. Show the structure.
2. Reveal its internal geometry.
3. Display the material architecture.
4. Introduce an incoming wave.
5. Show propagation through the structure.
6. Reveal focusing and interference.
7. Compare against a reference geometry.
8. Display energy distribution.
9. Explore parameter changes.
10. Present optimization or comparison results where supported.

Use:

- Volumetric fields.
- Isosurfaces.
- Wavefronts.
- Particle tracers where appropriate.
- Streamlines where the underlying vector field supports them.
- Cross-sections.
- Density maps.
- Energy-density visualizations.

Do not describe ordinary geometric focusing as metamaterial behavior unless the structure and physics actually justify that classification.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: objective
  - evidence: 'objective' [head]; 'Introduce' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 17 of 24 of Prompt 29 (REQ-CHAT-20261128-033, Demo Studio evolution and scientific video production): Demonstration J - Energy-Focusing Metamaterial. Extends Demo Studio (commit 5e62735) and builds on Prompt 28's visualization engine; the demonstration schema and timeline are owned by one request at a time.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 17 of 24 of Prompt 29 (REQ-CHAT-20261128-033, Demo Studio evolution and scientific video production): Demonstration J - Energy-Focusing Metamaterial. Extends Demo Studio (commit 5e62735) and builds on Prompt 28's visualization engine; the demonstration schema and timeline are owned by one request at a time.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000197
- Evidence: pending
