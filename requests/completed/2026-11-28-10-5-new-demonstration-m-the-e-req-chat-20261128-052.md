# Request: ## 10.5 New demonstration M — The Energy Ledger

Scientific objective:

Make ene

**Request ID:** REQ-CHAT-20261128-052
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:36:02-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> ## 10.5 New demonstration M — The Energy Ledger

Scientific objective:

Make energy transformations understandable.

Sequence:

1. Introduce a physical system.
2. Identify energy inputs.
3. Display stored energy.
4. Reveal energy transfer.
5. Show conversion mechanisms.
6. Display dissipative processes.
7. Reveal the system energy ledger.
8. Compare input and output.
9. Examine conservation residuals.

Use:

- Spatial energy-density maps.
- Energy flux vectors.
- Animated flow.
- Sankey diagrams.
- Numerical energy panels.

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
  - evidence: 'objective' [head]; 'Make ' [body]; 'Introduce' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 20 of 24 of Prompt 29 (REQ-CHAT-20261128-033, Demo Studio evolution and scientific video production): Demonstration M - The Energy Ledger. Extends Demo Studio (commit 5e62735) and builds on Prompt 28's visualization engine; the demonstration schema and timeline are owned by one request at a time.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 20 of 24 of Prompt 29 (REQ-CHAT-20261128-033, Demo Studio evolution and scientific video production): Demonstration M - The Energy Ledger. Extends Demo Studio (commit 5e62735) and builds on Prompt 28's visualization engine; the demonstration schema and timeline are owned by one request at a time.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000204
- Evidence: pending
