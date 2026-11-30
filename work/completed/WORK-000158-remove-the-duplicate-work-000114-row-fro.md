# WORK-000158: Remove the duplicate WORK-000114 row from work.txt

**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-11-30-work-work-txt-lists-work-00011-req-chat-20261130-006.md
**Requirements:** RES-APP-019
**Evidence:** VER-000149
**Test-Suites:** audits
**Test-Run:** 20261130T114553-171856

## Scope

Master's `work/work.txt` listed WORK-000114 on two identical rows (lines 117 and
124). A union merge brought the second one in. `scripts/drift_detect.py` then
reported DUPLICATE_MANIFEST_ROW, which failed `audits/drift` in every track's t2
and blocked every landing for several hours. Filed by Willow as this request.

## Implementation

- `work/work.txt`: the second, byte-identical WORK-000114 row is removed.
  `scripts/` has no tool that repairs a duplicate manifest row, so the row was
  removed by hand: one exact line, checked identical to the remaining row first.

## Tests

- `scripts/drift_detect.py`: 0 FAIL (it failed before the edit). t2 on this
  request (audits) is linked below.

## Regression impact and documentation

- Manifest data only. Root cause: keep-both merges of the shared manifests can
  duplicate a row. The brief tells agents to keep master's rows and add only
  their own.

## Traceability

REQ-CHAT-20261130-006 -> RES-APP-019 -> WORK-000158 -> evidence (pending)

## Transitions

- 2026-11-30T16:45:44.769193+00:00 created in active by agent-dev-20261129231049-54b815
- 2026-11-30T16:46:12.634853+00:00 active -> completed by agent-dev-20261129231049-54b815
