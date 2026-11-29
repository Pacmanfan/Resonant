# WORK-000069: Explicit time limits for the core and GUI test groups

**Status:** active
**Type:** process-change
**Request:** requests/processing/2026-11-29-raise-the-time-limits-of-the-c-req-chat-20261129-002.md
**Requirements:** REQ-DEVOPS-046
**Decision:** ADR-000249
**Evidence:** pending
**Test-Suites:** scripts, audits, core, gui, cmake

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

## Regression impact and documentation

- **Impact.** No test is skipped, quarantined or weakened. A hung run is
  reported after 900 s instead of 300 s.
- **Documentation.** ADR-000249, `decisions.txt` and `DECISIONS.md`.

## Traceability

REQ-CHAT-20261129-002 -> REQ-DEVOPS-046 -> WORK-000069 -> evidence (pending)

## Transitions

- 2026-11-29T15:51:41.462666+00:00 created in active by agent-dev-20261126151713-76f632
