# Request: scripts/create_request.py run inside a git worktree writes the new request into 

**Request ID:** REQ-CHAT-20261130-004
**Source:** chat
**Type:** PROCESS-CHANGE
**Priority:** NORMAL
**Created:** 2026-11-30T03:15:03-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> scripts/create_request.py run inside a git worktree writes the new request into that worktree's own requests/inbox (untracked) instead of the shared inbox in the main checkout, so the request is invisible to every other agent; claim.py already resolves the shared state through git rev-parse --git-common-dir.

## Classification

- Type: PROCESS-CHANGE (reclassified 2026-11-30T11:50:37-05:00 from BUG: PASS, request statement is framed as process-change: claim.py, scripts/create_request.py)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: PROCESS-CHANGE (confidence high)
  - validation: PASS
  - classifier_reason: override BUG accepted (text alone suggests PROCESS-CHANGE: request statement is framed as process-change: claim.py, scripts/create_request.py)

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: Found 2026-11-29 when Willow's REQ-CHAT-20261129-008 existed only in the p30-bell worktree and was deleted, which led to a duplicate and a mistaken rejection (REQ-007/008/009). Workaround in force: run create_request.py only from the main checkout. Fix: resolve requests/ through the common git dir like claim.py, with a test. scripts/ is protected: a PROCESS-CHANGE needing the owner's approval.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Found 2026-11-29 when Willow's REQ-CHAT-20261129-008 existed only in the p30-bell worktree and was deleted, which led to a duplicate and a mistaken rejection (REQ-007/008/009). Workaround in force: run create_request.py only from the main checkout. Fix: resolve requests/ through the common git dir like claim.py, with a test. scripts/ is protected: a PROCESS-CHANGE needing the owner's approval.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000159
- Evidence: pending
