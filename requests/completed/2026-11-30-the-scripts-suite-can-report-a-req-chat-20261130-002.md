# Request: The scripts suite can report a cached PASS although the repository files its tes

**Request ID:** REQ-CHAT-20261130-002
**Source:** chat
**Type:** PROCESS-CHANGE
**Priority:** NORMAL
**Created:** 2026-11-30T03:09:02-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The scripts suite can report a cached PASS although the repository files its tests read have changed: test_workers.Identity (e.g. test_no_machine_specific_paths) scans nearly every tracked file outside requests/ and evidence/, but the scripts suite's manifest inputs list only scripts/**, devsys.json, a process doc and tools/panel/**. A machine path in a landed work record (WORK-000112) failed the test on master while runs reported the suite CACHED.

## Classification

- Type: PROCESS-CHANGE (reclassified 2026-11-30T12:05:19-05:00 from BUG: PASS, request statement is framed as process-change: manifest, work record)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: PROCESS-CHANGE (confidence high)
  - validation: PASS
  - classifier_reason: override BUG accepted (text alone suggests PROCESS-CHANGE: request statement is framed as process-change: manifest, work record)
  - evidence: 'failed' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: Found 2026-11-30 by the lead (REQ-CHAT-20261130-001) and analysed by Rowan (REQ-CHAT-20261129-014, recorded in WORK-000108): declaring all scanned files as inputs would pull the 5-8 minute scripts suite into nearly every ticket's t2. A narrower fix: run the repository-scanning test classes as a light, always-run t0 group (they take seconds), with an inventory of which scripts tests read repository content. scripts/test_manifest.json and scripts/tests are protected: this is a PROCESS-CHANGE that 

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Found 2026-11-30 by the lead (REQ-CHAT-20261130-001) and analysed by Rowan (REQ-CHAT-20261129-014, recorded in WORK-000108): declaring all scanned files as inputs would pull the 5-8 minute scripts suite into nearly every ticket's t2. A narrower fix: run the repository-scanning test classes as a light, always-run t0 group (they take seconds), with an inventory of which scripts tests read repository content. scripts/test_manifest.json and scripts/tests are protected: this is a PROCESS-CHANGE that needs the owner's approval.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000162
- Evidence: pending
