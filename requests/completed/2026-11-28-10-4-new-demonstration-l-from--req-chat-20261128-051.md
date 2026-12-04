# Request: ## 10.4 New demonstration L — From Experiment to Model

Scientific objective:

S

**Request ID:** REQ-CHAT-20261128-051
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:36:01-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> ## 10.4 New demonstration L — From Experiment to Model

Scientific objective:

Show the experimental laboratory workflow.

Sequence:

1. Import a measurement file.
2. Display its import report.
3. Visualize measured data.
4. Compare against a physical model.
5. Calibrate supported parameters.
6. Display parameter identifiability.
7. Validate using independent measurements.
8. Show residuals.
9. Apply calibration as a new material revision.
10. Preserve the original record.

Use actual laboratory capabilities and data.

Clearly identify synthetic examples.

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
  - evidence: 'objective' [head]; 'capabilities' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 19 of 24 of Prompt 29 (REQ-CHAT-20261128-033, Demo Studio evolution and scientific video production): Demonstration L - From Experiment to Model. Extends Demo Studio (commit 5e62735) and builds on Prompt 28's visualization engine; the demonstration schema and timeline are owned by one request at a time.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 19 of 24 of Prompt 29 (REQ-CHAT-20261128-033, Demo Studio evolution and scientific video production): Demonstration L - From Experiment to Model. Extends Demo Studio (commit 5e62735) and builds on Prompt 28's visualization engine; the demonstration schema and timeline are owned by one request at a time.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000198
- Evidence: pending
