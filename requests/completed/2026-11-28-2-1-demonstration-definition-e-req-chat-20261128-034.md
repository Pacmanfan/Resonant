# Request: ## 2.1 Demonstration definition

Each demonstration must describe:

- Unique ide

**Request ID:** REQ-CHAT-20261128-034
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:35:59-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> ## 2.1 Demonstration definition

Each demonstration must describe:

- Unique identifier.
- Name.
- Description.
- Scientific objective.
- Learning objectives.
- Required physics capabilities.
- Required datasets.
- Initial simulation configuration.
- Geometry.
- Material configuration.
- Visualization configuration.
- Sequence of steps.
- Camera choreography.
- Presentation text.
- Presenter notes.
- Timing.
- Expected observations.
- Numerical verification criteria.
- Export configuration.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence low)
  - validation: PASS
  - classifier_reason: no framing in the request statement; body suggests feature: capabilities, objective, objectives
  - evidence: 'objective' [body]; 'objectives' [body]; 'capabilities' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 2 of 24 of Prompt 29 (REQ-CHAT-20261128-033, Demo Studio evolution and scientific video production): Expanded demonstration profile schema. Extends Demo Studio (commit 5e62735) and builds on Prompt 28's visualization engine; the demonstration schema and timeline are owned by one request at a time.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 2 of 24 of Prompt 29 (REQ-CHAT-20261128-033, Demo Studio evolution and scientific video production): Expanded demonstration profile schema. Extends Demo Studio (commit 5e62735) and builds on Prompt 28's visualization engine; the demonstration schema and timeline are owned by one request at a time.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000186
- Evidence: pending
