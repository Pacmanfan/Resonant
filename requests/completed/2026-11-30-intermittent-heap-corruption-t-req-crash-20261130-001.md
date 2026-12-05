# Request: Intermittent heap corruption: the core test process aborted (SIGABRT, glibc 'cor

**Request ID:** REQ-CRASH-20261130-001
**Source:** crash
**Type:** CRASH
**Priority:** NORMAL
**Created:** 2026-11-30T19:11:22-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Intermittent heap corruption: the core test process aborted (SIGABRT, glibc 'corrupted double-linked list') in MultiphysicsServices.ACoupledSimulationRunsAsAJobWithProvenance (tests/core/test_multiphysics_services.cpp) during t2 run 20261130T190125-4056456 (core/unit shard 3 of 4, 280 tests in one process, load average about 49). The case passed when re-run alone, and 300 isolated repetitions pass, so the corruption is probably made earlier in the same process (a job thread outliving its fixture, or a race in the job system) and detected here. It passed in the earlier full run 20261130T053429-2164033 on the same code. No core file was written (gtest processes do not use the application's dump handler). Seen by p28-viz while verifying REQ-CHAT-20261128-026; the visualization code is not involved in this test.

## Classification

- Type: CRASH (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: crash
- classification:
  - proposed_type: CRASH (override)
  - final_type: CRASH
  - heuristic_type: CRASH (confidence high)
  - validation: PASS
  - classifier_reason: reported fatal runtime failure: SIGABRT, aborted, heap corruption
  - evidence: 'heap corruption' [head]; 'aborted' [head]; 'SIGABRT' [head]

## Inferred Intent (agent interpretation — not user statement)

Observed: application crashed (user report). Unknown: file/format, crash location, reproducibility, dump availability, recent changes. Intent: investigate crash, identify root cause, implement minimal fix, add regression test, verify without regression.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: file, format, crash dump, reproducibility, logs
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
- Work: WORK-000177
- Evidence: pending
