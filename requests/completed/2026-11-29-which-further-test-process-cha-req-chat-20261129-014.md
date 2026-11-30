# Request: Which further test-process changes do you approve? Owner's answer: Split core an

**Request ID:** REQ-CHAT-20261129-014
**Source:** chat
**Type:** PROCESS-CHANGE
**Priority:** HIGH
**Created:** 2026-11-29T23:21:44-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Which further test-process changes do you approve? Owner's answer: Split core and GUI suites (run the core and GUI suites in 3 parallel processes each; same tests, same pass rules) and Load-sensitive cases (mark the few timing-sensitive tests - web-panel event stream, Python interrupt - to run on their own after the parallel phase; they still must pass).

## Classification

- Type: PROCESS-CHANGE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: PROCESS-CHANGE (override)
  - final_type: PROCESS-CHANGE
  - heuristic_type: INVESTIGATION (confidence low)
  - validation: PASS
  - classifier_reason: override PROCESS-CHANGE accepted (text alone suggests INVESTIGATION: no classifiable statement; recorded for investigation)

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate process-change per classification; derive requirement and verify.
Conversational context: Owner decision of 2026-11-30, together with REQ-CHAT-20261129-013 (CMake periodic on master; batching small tickets). scripts/run_tests.py shards and schedules load-sensitive cases only for binary suites whose test program supports PROJECT_TEST_LIST / PROJECT_TEST_CASES (case lists) and reports results it can split (results 'json'); the core and app suites use GoogleTest with junit output and do not read those variables. Needed: case-list, shard and results support in tests/core/main.cpp and tes

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Owner decision of 2026-11-30, together with REQ-CHAT-20261129-013 (CMake periodic on master; batching small tickets). scripts/run_tests.py shards and schedules load-sensitive cases only for binary suites whose test program supports PROJECT_TEST_LIST / PROJECT_TEST_CASES (case lists) and reports results it can split (results 'json'); the core and app suites use GoogleTest with junit output and do not read those variables. Needed: case-list, shard and results support in tests/core/main.cpp and tests/app/main.cpp (GoogleTest filter, json output), then shards: 3 and load_sensitive entries in scripts/test_manifest.json (after REQ-013 releases it); the scripts suite's web-panel case needs its own exclusive scheduling. Verify that a sharded run executes exactly the same cases as an unsharded one.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000108
- Evidence: pending
