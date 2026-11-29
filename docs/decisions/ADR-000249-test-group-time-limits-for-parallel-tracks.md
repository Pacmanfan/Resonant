# ADR-000249: Explicit time limits for the core and GUI test groups

**Status:** ACCEPTED (process change, approved by the owner on 2026-11-29)
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261129-002 (PROCESS-CHANGE)
**Requirements:** REQ-DEVOPS-046 (the tiered test orchestrator)
**Builds on:** ADR-000186 (tiered tests)

## Context

`scripts/run_tests.py` gives a group without per-case durations a time limit of
`max(300, 4 * expected_seconds + 120)` seconds. The `core/unit` group declared
`expected_seconds: 5` and `app/gui` declared `20`, so both had the 300 s floor.

The core suite has grown to about 1 100 cases. It needs about 185 s alone, and
the GUI suite needs about 185 s. Several track agents now build and test in
their own worktrees at once, which puts the machine's load average at 12–14
on 16 cores. Under that load the core suite reached the floor: a passing run
took 296.6 s, and runs timed out with no failing case. The result was:

- every track's t2 failed on load rather than on code;
- each failed run was repeated, which added to the load;
- the agents serialized their test runs behind a lock, which turned the limit
  into a queue of one to one and a half hours per ticket.

## Decision

1. `core/unit` and `app/gui` state an explicit `timeout_seconds: 900`, about
   three times their measured duration under today's load.
2. They state realistic `expected_seconds` values, 200 and 190, so the
   orchestrator orders and estimates them correctly.

Nothing else changes:

- every case still runs and must pass;
- a case that hangs is still stopped and reported as a TIMEOUT, at 900 s
  instead of 300 s;
- nothing is quarantined and no tier is skipped.

The owner approved the change on the agent roster (operator message, 2026-11-29):
"raise the core/unit and app/gui time limits in scripts/test_manifest.json as a
process change".

## Consequences

- t2 runs no longer fail on load alone, and several can overlap instead of
  queuing.
- A genuinely hung GUI or core run now takes up to 15 minutes to be reported,
  instead of 5.
- Long cases are still to be kept short. The physics tracks move full-resolution
  convergence sweeps to the `perf` lane (`DISABLED_Benchmark*`), keeping an
  independent reference in the unit case.
