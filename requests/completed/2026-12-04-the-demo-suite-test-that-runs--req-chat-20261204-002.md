# Request: The demo-suite test that runs every bundled demonstration in one case times out 

**Request ID:** REQ-CHAT-20261204-002
**Source:** chat
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-04T01:30:11-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The demo-suite test that runs every bundled demonstration in one case times out under load: DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults (tests/app/test_demo_studio.cpp line 105) runs all 19 bundled demos one after another in a single test case. Its recent durations are 290-540 s per worktree (p40 542 s, crash 510 s, p34 487 s) against the 600 s per-case watchdog, and on 2026-12-04 t2 run 20261204T011414-3793950 (track p30-demo, REQ-CHAT-20261128-046) the watchdog stopped it at 600 s with the machine at load 25-34. Every new demo (J, L, M, N, T landed on 2026-12-04) makes it longer, so it fails for unrelated requests. Expected: each bundled demonstration is its own test case (for example a parameterized test over the demo catalog), so each case stays well inside the watchdog, the shards can spread them, and a failure names the demo.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: fails, failure
  - evidence: 'fails' [head]; 'failure' [head]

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
- Work: WORK-000217
- Evidence: pending
