# Request: The CMake verification group can no longer finish inside its time limit: cmake/b

**Request ID:** REQ-CHAT-20261202-006
**Source:** chat
**Type:** PROCESS-CHANGE
**Priority:** NORMAL
**Created:** 2026-12-02T15:36:33-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The CMake verification group can no longer finish inside its time limit: cmake/build_and_ctest (t3, tools/verify_cmake_build.sh) ran out its 1800 s budget in run 20261202T145815-1119301 on master ac74830 and was killed. The CMake build itself compiled and CTest's resonant_core_tests passed, but CTest runs the core suite serially (918 s for 1717 cases, which the qmake t2 runs as 3-4 parallel shards of 270-380 s), so resonant_app_tests never started. The core suite grew today, and the converged bell mesh plus the deflated Lanczos restarts made modal tests slower. Since ADR-000277 the CMake build and CTest run only in t3 and the lead's periodic check, so as it stands every CMake verification ends in TIMEOUT and verifies nothing about the app tests. Expected: the CMake group finishes well inside its budget on the current suite (for example by running CTest's test binaries sharded or in parallel the way the qmake groups are, or with a budget derived from the measured suite time), and reports a real PASS or FAIL.

## Classification

- Type: PROCESS-CHANGE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: PROCESS-CHANGE (override)
  - final_type: PROCESS-CHANGE
  - heuristic_type: REGRESSION (confidence high)
  - validation: PASS
  - classifier_reason: override PROCESS-CHANGE accepted (text alone suggests REGRESSION: evidence of previously working behaviour now broken: Since ADR-)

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
- Work: WORK-000251
- Evidence: pending
