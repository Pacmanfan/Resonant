# Request: Cancelling the struck-bell calculation does not stop it promptly: BellPresentati

**Request ID:** REQ-CHAT-20261204-009
**Source:** chat
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-04T10:33:05-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Cancelling the struck-bell calculation does not stop it promptly: BellPresentationController::cancel() asks its preview and ringing jobs to stop, but each job ends only when its current part ends, measured 28 s and 86 s after cancel(). Opening the bell project starts those jobs, so stopping Demo I early leaves them running, and closing a window meanwhile blocks in the job join for up to that long. Found 2026-12-04 by track p30-demo while testing REQ-CHAT-20261128-056, whose per-demo stop/restart test skips the restart for Demo I because of it. Expected: the bell jobs check for cancellation inside their long parts (time stepping, modal solve, synthesis) and end within a fraction of a second, a window closes without blocking, and the stop/restart test covers Demo I too.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: does not
  - evidence: 'does not' [head]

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
- Work: WORK-000240
- Evidence: pending
