# Request: The gui-demos test group runs as a single process with no shards, so its total t

**Request ID:** REQ-CHAT-20261204-004
**Source:** chat
**Type:** PROCESS-CHANGE
**Priority:** NORMAL
**Created:** 2026-12-04T03:09:18-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The gui-demos test group runs as a single process with no shards, so its total time grows with every bundled demonstration: after REQ-CHAT-20261204-002 (commit c65bee3) split the all-demos case into one case per demo, each case is far inside the 600 s per-case watchdog (longest 199-211 s, demo I), but the group as a whole takes 449-559 s against its 900 s limit and gets longer with each new demo. Expected: scripts/test_manifest.json gives app/gui-demos shards (for example 2-3, splitting the DemoStudioTest per-demo cases), keeping the one cached calculation the demo suites share working, so the group stays well inside its limit as the catalog grows.

## Classification

- Type: PROCESS-CHANGE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: PROCESS-CHANGE (override)
  - final_type: PROCESS-CHANGE
  - heuristic_type: INVESTIGATION (confidence low)
  - validation: PASS
  - classifier_reason: override PROCESS-CHANGE accepted (text alone suggests INVESTIGATION: no classifiable statement; recorded for investigation)

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate process-change per classification; derive requirement and verify.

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
- Work: WORK-000249
- Evidence: pending
