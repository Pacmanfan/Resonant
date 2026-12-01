# Request: The test-run records that scripts/evidence.py copies into evidence/VER-*/run-<id

**Request ID:** REQ-CHAT-20261130-003
**Source:** chat
**Type:** PROCESS-CHANGE
**Priority:** NORMAL
**Created:** 2026-11-30T03:14:53-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The test-run records that scripts/evidence.py copies into evidence/VER-*/run-<id>.json carry machine-specific absolute paths (build_dir, the app-test command line, the user's home), in every track's evidence since the tool exists, which breaks the owner's rule that no machine paths appear in evidence.

## Classification

- Type: PROCESS-CHANGE (reclassified 2026-11-30T12:04:53-05:00 from BUG: PASS, request statement is framed as process-change: scripts/evidence.py)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: PROCESS-CHANGE (confidence medium)
  - validation: PASS
  - classifier_reason: override BUG accepted (text alone suggests PROCESS-CHANGE: request statement is framed as process-change: scripts/evidence.py)

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: Reported by the lead to the owner on 2026-11-29 and again by Birch on 2026-11-30 (e.g. VER-000113, VER-000121..128). scripts/evidence.py and scripts/run_tests.py are protected: the fix (store repository-relative paths in the copied record, or redact the home and checkout prefixes when copying) is a PROCESS-CHANGE that needs the owner's approval; existing evidence copies may need the same redaction.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Reported by the lead to the owner on 2026-11-29 and again by Birch on 2026-11-30 (e.g. VER-000113, VER-000121..128). scripts/evidence.py and scripts/run_tests.py are protected: the fix (store repository-relative paths in the copied record, or redact the home and checkout prefixes when copying) is a PROCESS-CHANGE that needs the owner's approval; existing evidence copies may need the same redaction.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000161
- Evidence: pending
