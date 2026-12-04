# Request: ## 9.4 Demonstration versioning

Support versioned demonstration profiles.

Pres

**Request ID:** REQ-CHAT-20261128-046
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:36:01-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> ## 9.4 Demonstration versioning

Support versioned demonstration profiles.

Preserve compatibility with older profiles.

Provide migration procedures when schemas change.

## 9.5 Import and export

Allow demonstration packages to be exported and imported.

A package should include, where appropriate:

- Demonstration definition.
- Configuration.
- Geometry.
- Material references.
- Required datasets.
- Visualization presets.
- Camera paths.
- Narration.
- Documentation.
- Asset manifest.

Respect licensing and data provenance.

Do not include proprietary or user-private source data without explicit authorization.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Support
  - evidence: 'Support' [head]; 'Provide' [body]; 'Allow' [body]; 'should include' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 14 of 24 of Prompt 29 (REQ-CHAT-20261128-033, Demo Studio evolution and scientific video production): Demonstration package import/export. Extends Demo Studio (commit 5e62735) and builds on Prompt 28's visualization engine; the demonstration schema and timeline are owned by one request at a time.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 14 of 24 of Prompt 29 (REQ-CHAT-20261128-033, Demo Studio evolution and scientific video production): Demonstration package import/export. Extends Demo Studio (commit 5e62735) and builds on Prompt 28's visualization engine; the demonstration schema and timeline are owned by one request at a time.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000213
- Evidence: pending
