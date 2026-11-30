# WORK-000069: Explicit time limits for the core and GUI test groups

**Status:** completed
**Type:** process-change
**Request:** requests/processing/2026-11-29-raise-the-time-limits-of-the-c-req-chat-20261129-002.md
**Requirements:** REQ-DEVOPS-046
**Decision:** ADR-000249
**Evidence:** VER-000097, VER-000110
**Test-Suites:** scripts, audits, core, gui, cmake
**Test-Run:** 20261130T001713-3317495

## Scope

A process change approved by the owner on the agent roster (2026-11-29). It
raises the time limits of the `core/unit` and `app/gui` test groups in the
protected `scripts/test_manifest.json`. They had the 300 s floor, which the core
suite reached under the load of several parallel tracks.

## Implementation

- `scripts/test_manifest.json`:
  - `core/unit`: `expected_seconds` 5 -> 200, `timeout_seconds` 900;
  - `app/gui`: `expected_seconds` 20 -> 190, `timeout_seconds` 900.
  - Nothing else changes.
- ADR-000249.

## Tests

- The scripts' own tests: `scripts/tests/test_run_tests.py` reads and validates
  the manifest.
- t2 on this request.

## Results

- Run `20261129T214209-1563470` (t2, affected scope, fresh build of the main
  checkout): audits, core/unit (1261 cases), cmake/build_and_ctest and layering
  PASS. scripts/unit had one ERROR, in
  `test_agent_coordination.WebPanel.test_the_event_stream_sends_a_snapshot_and_again_when_a_message_arrives`:
  a socket read timed out while the machine ran two other t2 runs (load average
  11-13). The case is unrelated to this change. It passed three times out of three
  when run alone, and the whole scripts suite passed in the rerun. Classification:
  FLAKY / ENVIRONMENTAL. A proposal to mark this case load-sensitive is left to
  the owner, because it is a further change to the protected manifest.
- Run `20261129T220851-1856681` (scripts suite rerun): PASS.
- Earlier attempts in the main checkout went STALE or failed to link because
  other tracks published new sources during the build. They were rebuilt after
  `make qmake_all`, and those attempts are not linked.

## Regression impact and documentation

- **Impact.** No test is skipped, quarantined or weakened. A hung run is
  reported after 900 s instead of 300 s.
- **Documentation.** ADR-000249, `decisions.txt` and `DECISIONS.md`.

## Traceability

REQ-CHAT-20261129-002 -> REQ-DEVOPS-046 -> WORK-000069 -> evidence (pending)

## Transitions

- 2026-11-29T15:51:41.462666+00:00 created in active by agent-dev-20261126151713-76f632
- 2026-11-30T06:23:18.809534+00:00 active -> completed by agent-dev-20261126151713-76f632
