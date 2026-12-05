# Request: The web panel's event-stream test fails under load: scripts.tests.test_agent_coo

**Request ID:** REQ-AUTO-20261204-001
**Source:** automation
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-04T23:24:12-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The web panel's event-stream test fails under load: scripts.tests.test_agent_coordination.WebPanel.test_the_event_stream_sends_a_snapshot_and_again_when_a_message_arrives failed in scripts/unit of t2 run 20261204T230159-573340 (load average about 40) with AssertionError 'live update' != 'settle' (and OSError: Directory not empty: 'repo' in its cleanup), and passed 3 of 3 times when run alone right after. tools/panel/web_panel.py sends a new snapshot whenever any part of the snapshot changes, not only its messages, so under load a snapshot that still ends with 'live update' can arrive after the 'live update' one and before 'settle' is sent; the test takes the next snapshot as the one that must hold 'settle'. Expected: the test waits for the snapshot that holds the message it sent (reading snapshots until it arrives, within the read timeout), keeps its check that an announced change is pushed within 10 s, and passes under parallel load.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: automation
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: failed, fails
  - evidence: 'fails' [head]; 'failed' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

_No follow-up yet._

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000266
- Evidence: pending
