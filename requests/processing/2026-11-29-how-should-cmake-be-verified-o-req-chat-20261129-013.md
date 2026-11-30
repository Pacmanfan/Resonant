# Request: How should CMake be verified? Owner's answer: Periodic on master - per ticket: q

**Request ID:** REQ-CHAT-20261129-013
**Source:** chat
**Type:** PROCESS-CHANGE
**Priority:** HIGH
**Created:** 2026-11-29T23:10:22-05:00
**Status:** processing
**Attachments:** - none

## Original User Statement

> How should CMake be verified? Owner's answer: Periodic on master - per ticket: qmake build, core and GUI suites; the CMake build and tests run on master every 2 hours and before any release; a CMake-only break is caught within about 2 hours and fixed as a bug ticket.

## Classification

- Type: PROCESS-CHANGE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: PROCESS-CHANGE (override)
  - final_type: PROCESS-CHANGE
  - heuristic_type: BUG (confidence high)
  - validation: PASS
  - classifier_reason: override PROCESS-CHANGE accepted (text alone suggests BUG: request statement is framed as bug: bug, fixed)

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate process-change per classification; derive requirement and verify.
Conversational context: Owner decision of 2026-11-30 (asked by the lead with the numbers: each ticket's t2 took about 25 minutes, about 17 of them the exclusive, never-cached cmake/build_and_ctest group; two t2 slots cap throughput at about 4-5 tickets an hour). Change scripts/test_manifest.json so cmake/build_and_ctest leaves t2 (runs in t3 and as a periodic master check), record the decision in an ADR, update the process documentation that says t2 includes the CMake build, and keep qmake support alongside CMake (CMak

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Owner decision of 2026-11-30 (asked by the lead with the numbers: each ticket's t2 took about 25 minutes, about 17 of them the exclusive, never-cached cmake/build_and_ctest group; two t2 slots cap throughput at about 4-5 tickets an hour). Change scripts/test_manifest.json so cmake/build_and_ctest leaves t2 (runs in t3 and as a periodic master check), record the decision in an ADR, update the process documentation that says t2 includes the CMake build, and keep qmake support alongside CMake (CMake stays verified, periodically and before release).

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000106
- Evidence: pending
