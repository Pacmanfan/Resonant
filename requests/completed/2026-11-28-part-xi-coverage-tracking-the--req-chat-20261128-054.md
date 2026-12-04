# Request: # PART XI — COVERAGE TRACKING

The previous coverage report identified 21 of 38 

**Request ID:** REQ-CHAT-20261128-054
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:36:02-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PART XI — COVERAGE TRACKING

The previous coverage report identified 21 of 38 listed features without demonstrations.

Implement a persistent demonstration coverage system.

## 11.1 Coverage model

Each major application capability must be associated with:

- Demonstration identifier.
- Demonstration status.
- Relevant scientific objective.
- Visualization techniques used.
- Verification status.
- Documentation reference.

## 11.2 Coverage categories

Distinguish:

- Demonstrated.
- Partially demonstrated.
- Demonstration prepared.
- Not demonstrated.
- Not currently supported.

## 11.3 Coverage report

Generate an updated coverage report.

Include:

- Existing features.
- New features.
- Demonstration references.
- Screenshot availability.
- Scientific verification status.

Do not claim that a feature is demonstrated simply because its panel is visible in a screenshot.

## 11.4 Screenshot coverage

Expand help documentation and the demonstration catalog.

Generate genuine application screenshots for new major features.

Aim to provide at least one useful screenshot for every major user-facing capability.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: features
  - evidence: 'features' [head]; 'Implement' [body]; 'capability' [body]; 'objective' [body]; 'Generate' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 22 of 24 of Prompt 29 (REQ-CHAT-20261128-033, Demo Studio evolution and scientific video production): Coverage tracking. Extends Demo Studio (commit 5e62735) and builds on Prompt 28's visualization engine; the demonstration schema and timeline are owned by one request at a time.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 22 of 24 of Prompt 29 (REQ-CHAT-20261128-033, Demo Studio evolution and scientific video production): Coverage tracking. Extends Demo Studio (commit 5e62735) and builds on Prompt 28's visualization engine; the demonstration schema and timeline are owned by one request at a time.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000229
- Evidence: pending
