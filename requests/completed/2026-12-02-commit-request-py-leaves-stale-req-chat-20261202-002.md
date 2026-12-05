# Request: commit_request.py leaves stale active rows in work/work.txt when two requests co

**Request ID:** REQ-CHAT-20261202-002
**Source:** chat
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-02T12:21:47-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> commit_request.py leaves stale active rows in work/work.txt when two requests complete together: completing WORK-000170 and WORK-000171 (requests 20261130-009 and -010) committed their new completed rows, but the hunk that removes the two old active rows named both requests, so each request's commit skipped it and the duplicate active rows stayed in the working tree. The track agent had to repair it by hand with claim.py --snapshot --from-head and a one-path commit (e108054). Expected: the completion of each work item removes its own active row in the same commit, whatever other rows share the hunk, so no manual repair of a manifest is needed.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: duplicate, repair, stale
  - evidence: 'stale' [head]; 'duplicate' [head]; 'repair' [head]; 'repair' [head]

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
- Work: WORK-000248
- Evidence: pending
