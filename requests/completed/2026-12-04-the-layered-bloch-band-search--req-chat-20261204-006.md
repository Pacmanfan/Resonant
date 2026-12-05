# Request: The layered Bloch band search misses bands that touch at a closed gap: for an ex

**Request ID:** REQ-CHAT-20261204-006
**Source:** chat
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-04T05:05:55-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The layered Bloch band search misses bands that touch at a closed gap: for an exact quarter-wave stack the band gap at the zone centre (Gamma) closes and two bands meet, and the search reports no band at that crossing, so the band structure of that example is incomplete. Found 2026-12-04 by track p34-adaptive while adding the starter example library (REQ-CHAT-20261128-090, commit 8fe1c93), where it is stated as a limitation in IMPLEMENTATION_STATUS and not fixed. Expected: the band search finds degenerate and touching bands (for example by bracketing on the dispersion function's extrema as well as its sign changes), with a regression test on the exact quarter-wave stack against the closed-form band edges.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: fixed
  - evidence: 'fixed' [head]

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
- Work: WORK-000231
- Evidence: pending
