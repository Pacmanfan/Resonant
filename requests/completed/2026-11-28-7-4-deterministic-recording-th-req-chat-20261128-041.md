# Request: ## 7.4 Deterministic recording

The recording system must be able to reproduce t

**Request ID:** REQ-CHAT-20261128-041
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:36:00-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> ## 7.4 Deterministic recording

The recording system must be able to reproduce the same demonstration from the same configuration.

Support:

- Fixed simulation parameters.
- Controlled random seeds where applicable.
- Deterministic simulation playback where supported.
- Stable camera keyframes.
- Stable visualization configurations.
- Fixed output timing.
- Recorded application version.
- Recorded solver version.
- Recorded dataset identifiers.

Where simulation nondeterminism exists, document it.

## 7.5 Frame accuracy

Do not rely exclusively on wall-clock timing.

The recording engine must support simulation-time-based frame capture.

Where a simulation is slower than real time, it should be possible to render the sequence offline without dropping scientific states.

Implement a controlled frame scheduler.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: BUG (confidence medium)
  - validation: PASS
  - classifier_reason: override FEATURE accepted (text alone suggests BUG: request statement is framed as bug: reproduce)
  - evidence: 'must be able' [head]; 'Support' [body]; 'must support' [body]; 'Implement' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 9 of 24 of Prompt 29 (REQ-CHAT-20261128-033, Demo Studio evolution and scientific video production): Frame scheduler and deterministic capture. Extends Demo Studio (commit 5e62735) and builds on Prompt 28's visualization engine; the demonstration schema and timeline are owned by one request at a time.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 9 of 24 of Prompt 29 (REQ-CHAT-20261128-033, Demo Studio evolution and scientific video production): Frame scheduler and deterministic capture. Extends Demo Studio (commit 5e62735) and builds on Prompt 28's visualization engine; the demonstration schema and timeline are owned by one request at a time.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000071
- Evidence: pending
