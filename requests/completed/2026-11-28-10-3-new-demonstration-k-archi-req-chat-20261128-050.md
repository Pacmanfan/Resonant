# Request: ## 10.3 New demonstration K — Architected Matter

Scientific objective:

Show ho

**Request ID:** REQ-CHAT-20261128-050
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:36:01-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> ## 10.3 New demonstration K — Architected Matter

Scientific objective:

Show how internal material organization affects physical behavior.

Sequence:

1. Introduce the material.
2. Reveal its regions and layers.
3. Display interface properties.
4. Reveal graded material fields.
5. Show the physical model.
6. Display structural response.
7. Display thermal response.
8. Highlight stress concentrations.
9. Explore manufacturing constraints.
10. Compare alternative architectures.

Use:

- 3D material visualization.
- Layer boundaries.
- Tensor glyphs.
- Stress and strain.
- Thermal fields.
- Interface visualization.
- Deformation.
- Manufacturing feasibility displays.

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
Conversational context: Step 18 of 24 of Prompt 29 (REQ-CHAT-20261128-033, Demo Studio evolution and scientific video production): Demonstration K - Architected Matter. Extends Demo Studio (commit 5e62735) and builds on Prompt 28's visualization engine; the demonstration schema and timeline are owned by one request at a time.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 18 of 24 of Prompt 29 (REQ-CHAT-20261128-033, Demo Studio evolution and scientific video production): Demonstration K - Architected Matter. Extends Demo Studio (commit 5e62735) and builds on Prompt 28's visualization engine; the demonstration schema and timeline are owned by one request at a time.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000250
- Evidence: pending
