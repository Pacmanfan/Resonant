# Request: The layering suite's cache ignores the qmake project files: in scripts/test_mani

**Request ID:** REQ-CHAT-20261203-001
**Source:** chat
**Type:** PROCESS-CHANGE
**Priority:** NORMAL
**Created:** 2026-12-03T20:11:19-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The layering suite's cache ignores the qmake project files: in scripts/test_manifest.json its inputs are only tools/check_layering.py and src/**, so a change to project.pro, a .pri file or a tests/**/*.pro is reported CACHED in t2 and the new build-order rule of tools/check_layering.py (added with REQ-CHAT-20261202-001, commit 9ac2a9c) does not run on it until a t3 or --no-cache run. Expected: the layering suite's inputs include project.pro, *.pri and every .pro file, so a t2 after a qmake project change reruns the check.

## Classification

- Type: PROCESS-CHANGE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: PROCESS-CHANGE (override)
  - final_type: PROCESS-CHANGE
  - heuristic_type: BUG (confidence high)
  - validation: PASS
  - classifier_reason: override PROCESS-CHANGE accepted (text alone suggests BUG: request statement is framed as bug: does not, ignores)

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
- Work: WORK-000246
- Evidence: pending
