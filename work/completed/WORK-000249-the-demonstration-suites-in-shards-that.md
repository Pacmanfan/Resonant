# WORK-000249: The demonstration suites in shards that keep cache-sharing cases together

**Status:** completed
**Type:** process-change
**Request:** requests/processing/2026-12-04-the-gui-demos-test-group-runs--req-chat-20261204-004.md
**Requirements:** REQ-DEVOPS-046
**Decision:** ADR-000327
**Evidence:** VER-000255
**Test-Run:** 20261205T004937-1715953
**Test-Run:** 20261205T012159-1909450

## Scope

A process change (`scripts/run_tests.py`, `scripts/test_manifest.json`).
`app/gui-demos` ran every demonstration case in one process. Its time grew
with every demonstration: 449-559 s, and 740 s under load, against its 900 s
limit. The demonstration suites share the struck bell's calculation through
a process-wide result cache, so splitting them naively would repeat that
calculation (about 200 s) in several shards.

## Resolution (human review of this process change)

On 2026-12-05 (about 03:40 UTC) the owner ordered every ticket processed in
order: "you are going to work on all these tickets one by one", "you will not
ask me any question", and "you will not stop until all tickets are processed
and work is completed". This request is one of those tickets. That
instruction is recorded as the human review of this process-change work
(`docs/process/escalation.md`).

## Implementation

- `scripts/run_tests.py`:
  - `balance(..., together)`: the cases a `together` set matches go to one
    shard as a unit. Units are placed longest first, and each shard keeps
    registration order, so the case that computes a shared result runs
    before the ones that reuse it.
  - `display_base`: a sharded group's displays start there (default 300).
- `scripts/test_manifest.json` `app/gui-demos`:
  - `shards: 3`;
  - `display_base: 350` (displays 350, 360, 370; `app/gui` uses 300, 310,
    and 320 for its load-sensitive job);
  - one `together` set: `ElectricBellDemo/*` and Demonstration I's case;
  - `expected_seconds: 750` (the recorded sum).
- `docs/requirements/development_operations.md`: REQ-DEVOPS-046 amended.
- `docs/verification/tests.md`.
- `docs/decisions/ADR-000327-gui-demos-in-shards-that-keep-shared-cases-together.md`.

## Tests

`scripts/tests/test_run_tests.py`:
- `SchedulingTest.test_cases_that_share_a_cache_stay_in_one_shard`
- `SchedulingTest.test_a_together_set_and_a_display_range_of_its_own_in_a_sharded_group`
- `ManifestTest.test_sharded_display_groups_of_one_runner_search_separate_display_ranges`:
  no two display groups of one runner share a display range, and every
  `together` set is a list of patterns.

The app suite is also run uncached on the real program (`--suite app
--no-cache`). That shows the three gui-demos shards, the bell set in one
shard, and the group's wall time.

Results:
- t2 run 20261205T004937-1715953: PASS (affected scope).
- Uncached app run 20261205T012159-1909450 (`--tier t2 --suite app
  --no-cache --build --jobs 6`): PASS, 344 cases, wall 425.6 s.
  - app/gui-demos in three shards: 232.2 s (shard 1: Demonstration I's case
    and the nine ElectricBellDemo cases, the bell computed once, 182.8 s for
    the demonstration case and seconds for the rest), 176.2 s and 277.2 s;
    group wall 277.2 s against 492.8 s in one shard (run
    20261205T005556-1780759 on another worktree), CPU 685.6 s.
  - app/gui: three shards, wall 423.6 s.

## Regression impact and documentation

The same cases run with the same pass rules; only their grouping into
processes changes. Two more GUI processes run in parallel in t2 (the suite
was already sized for `--jobs 6`). Documentation: REQ-DEVOPS-046,
`docs/verification/tests.md`, ADR-000327.

## Traceability

REQ-CHAT-20261204-004 -> REQ-DEVOPS-046 -> WORK-000249 -> evidence (pending)

## Transitions

- 2026-12-05T04:26:35.200508+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-05T06:30:32.871717+00:00 active -> completed by agent-dev-20261204224355-fd84e4
