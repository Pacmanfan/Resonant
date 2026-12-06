# Request: Demonstration S (A Material That Changes Its Mind) shows no wave in the viewport

**Request ID:** REQ-AUTO-20261206-001
**Source:** automation
**Type:** BUG
**Priority:** HIGH
**Created:** 2026-12-06T00:13:27-05:00
**Status:** completed
**Attachments:** - `tmp/review/s-135.png`

## Original User Statement

> Demonstration S (A Material That Changes Its Mind) shows no wave in the viewport: its show steps report 'Flexural displacement shown as a layer' (the Field-Programmable Materials panel's status, 9 datasets in the viewport's registry), but the viewport shows only the grey plate, and the panel's plot says 'No data' for most steps. In the standard-profile recording the narration box is also cut off at the panel's edge. Found reviewing the demonstration videos (REQ-CHAT-20261205-002); frame at 2 min 15 s of the recording attached.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: automation
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: INVESTIGATION (confidence medium)
  - validation: PASS
  - classifier_reason: override BUG accepted (text alone suggests INVESTIGATION: request statement is framed as investigation: reviewing)

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: Found by the agent while reviewing the recorded demonstration videos for REQ-CHAT-20261205-002 (owner's request: create demo videos for all demos). The help screenshot for S was dropped for the same reason in REQ-CHAT-20261205-001.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Found by the agent while reviewing the recorded demonstration videos for REQ-CHAT-20261205-002 (owner's request: create demo videos for all demos). The help screenshot for S was dropped for the same reason in REQ-CHAT-20261205-001.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000270
- Evidence: pending
