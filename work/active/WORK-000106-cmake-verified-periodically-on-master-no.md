# WORK-000106: CMake verified periodically on master, not in each ticket's t2; batching small tickets

**Status:** active
**Type:** process-change
**Request:** requests/processing/2026-11-29-how-should-cmake-be-verified-o-req-chat-20261129-013.md
**Requirements:** REQ-DEVOPS-046
**Decision:** ADR-000277
**Evidence:** pending
**Test-Suites:** scripts, audits

## Scope

A process change decided by the owner on 2026-11-30. The lead asked with the
numbers: a t2 run took about 25 minutes, about 17 of them the exclusive,
never-reused `cmake/build_and_ctest` group, and two t2 slots capped throughput
at about 4-5 tickets an hour. The owner chose "Periodic on master". The CMake
build and CTest leave each ticket's t2. They run in tier t3, on master at least
every 2 hours, and before any release. A CMake-only break is filed as a bug
request. The same decision lets a track verify up to three consecutive small
tickets with one full t2 run.

## Resolution

Owner's decision (human review of this process change), verbatim: "How should
CMake be verified? -> Periodic on master: per ticket: qmake build, core and GUI
suites; the CMake build and tests run on master every 2 hours and before any
release; a CMake-only break is caught within about 2 hours and fixed as a bug
ticket." In the same exchange the owner approved "Batch small tickets" (up to 3
consecutive tickets of a track verified by one test run, each committed,
recorded and gated separately). Suite splitting and load-sensitive cases, also
approved there, are REQ-CHAT-20261129-014.

## Implementation

- `scripts/test_manifest.json`: the `cmake/build_and_ctest` group's tiers move
  from `t2` to `t3`. Nothing else changes.
- ADR-000277 (new) amends ADR-000204. ADR-000204 now names the periodic and t3
  verification.
- `docs/requirements/application_foundation.md`: the verification note names
  the tier and the periodic run.
- `DECISIONS.md` and `docs/decisions/decisions.txt`: the new row.
- The periodic master run is the lead's operational duty: `run_tests.py --tier
  t3 --suite cmake` on a checkout of master, through the shared t2 slots.

## Tests

- The scripts' own tests (`scripts/tests/test_run_tests.py` reads and validates
  the manifest) and the audits: t2 on this request (scope: scripts, audits).
- `run_tests.py --plan --tier t2` on a source change no longer selects
  `cmake/build_and_ctest`, and `--plan --tier t3` still does (checked below).

## Regression impact and documentation

- **Impact.** No test is skipped, weakened or quarantined. The CMake build moves
  from every ticket to a periodic run, so a CMake-only break is found up to
  about 2 hours later. qmake stays verified per ticket.
- **Documentation.** ADR-000277, ADR-000204, application_foundation.md and the
  decision indexes.

## Traceability

REQ-CHAT-20261129-013 -> REQ-DEVOPS-046 -> WORK-000106 -> evidence (pending)

## Transitions

- 2026-11-30T04:22:19.694320+00:00 created in active by agent-dev-20261129231049-54b815
