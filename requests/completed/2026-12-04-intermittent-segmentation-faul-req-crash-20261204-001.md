# Request: Intermittent segmentation fault (signal 11) in the core test FpcmLaboratory.AMat

**Request ID:** REQ-CRASH-20261204-001
**Source:** crash
**Type:** CRASH
**Priority:** NORMAL
**Created:** 2026-12-04T07:52:49-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Intermittent segmentation fault (signal 11) in the core test FpcmLaboratory.AMaterialIsCalibratedIntoACopyAndValidatedOnHeldOutSyntheticData, added with REQ-CHAT-20261128-162 (commit 6530d0a, on master since 2026-12-04 11:37 UTC). In t2 run 20261204T071949-1761746 (track p32-matter, REQ-CHAT-20261128-169, tree merged with master) the core/unit shard 1/4 process died inside that case with no output after its RUN line; the case passes when run alone. No core dump was written (core size limit 0, apport). The shard ran FpcmArchitecture.* and FpcmElectrostatics.* just before it, so shared state left by an earlier case or a race in the calibration job are suspects. Expected: the root cause found and fixed (reproduce with the same shard's case order and --gtest_repeat, and under AddressSanitizer/ThreadSanitizer), a regression check, and no crash in any order.

## Classification

- Type: CRASH (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: crash
- classification:
  - proposed_type: CRASH (override)
  - final_type: CRASH
  - heuristic_type: CRASH (confidence high)
  - validation: PASS
  - classifier_reason: reported fatal runtime failure: segmentation fault
  - evidence: 'segmentation fault' [head]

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
- Work: WORK-000234
- Evidence: pending
