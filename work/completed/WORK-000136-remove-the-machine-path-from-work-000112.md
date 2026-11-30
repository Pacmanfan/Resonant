# WORK-000136: Remove the machine path from WORK-000112

**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-11-30-work-000112-req-chat-20261129--req-chat-20261130-001.md
**Requirements:** RES-APP-019
**Evidence:** VER-000125
**Test-Suites:** scripts, audits
**Test-Run:** 20261130T025006-690083, 20261130T025019-692207

## Scope

WORK-000112 (REQ-CHAT-20261129-015, landed in c65c9aa) named the main checkout by
its absolute home path on line 22. That broke
`test_workers.Identity.test_no_machine_specific_paths` on master (found by
REQ-CHAT-20261129-014's t2) and the owner's rule against machine paths in records.

## Implementation

- `work/completed/WORK-000112-the-ctest-profile-stays-outside-the-sour.md`: the
  absolute path becomes "the main checkout". The meaning is unchanged.

## Tests

- `test_workers.Identity.test_no_machine_specific_paths` passes (it failed before
  the edit). t2 on this request (scripts suite and audits) is linked below.

## Regression impact and documentation

- Documentation only. No code or test changes.

## Traceability

REQ-CHAT-20261130-001 -> RES-APP-019 -> WORK-000136 -> evidence (pending)

## Transitions

- 2026-11-30T07:49:55.407595+00:00 created in active by agent-dev-20261129231049-54b815
- 2026-11-30T07:55:12.779887+00:00 active -> completed by agent-dev-20261129231049-54b815
