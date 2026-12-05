# ADR-000327: The demonstration suites in shards that keep cache-sharing cases together

**Status:** ACCEPTED (process change; the owner's instruction of 2026-12-05 to process every ticket to completion is recorded as the human review in the work record)
**Date:** 2026-12-05
**Request:** REQ-CHAT-20261204-004 (PROCESS-CHANGE)
**Requirements:** REQ-DEVOPS-046 (tiered tests, shards), amended
**Builds on:** ADR-000278 (core and GUI suites in parallel shards), ADR-000186

## Context

ADR-000278 put the demonstration suites (`DemoStudioTest/*`,
`ElectricBellDemo/*`) in one process, `app/gui-demos`. The reason: they share
the struck bell's calculation through a process-wide result cache
(`BellPresentationController`, "the session keeps one result per
configuration"), and in shards of their own they would each repeat it.

REQ-CHAT-20261204-002 split the all-demos case into one case per
demonstration. Each case is now far inside the 600 s per-case watchdog, but
the group runs them one after another:
- it took 449-559 s, and 740 s under load, against its 900 s limit;
- it grows with every new demonstration.

Recorded durations: Demonstration I 208 s (it computes the struck bell), J 114,
S 97, O 66, R 33, the `ElectricBellDemo` cases about 45 s together (they reuse
the bell), and the rest a few seconds each.

## Decision

- **`together`.** A group may name sets of case patterns. `balance()` places
  each set's cases in one shard as a unit (longest unit first), and each
  shard still runs its cases in registration order. The case that computes a
  shared result therefore runs before the cases that reuse it, in the same
  process.
- **`display_base`.** A sharded group may start its display ranges somewhere
  other than 300, so two sharded GUI groups of one runner never search the
  same range: `app/gui` uses 300 and 310, `app/gui-demos` 350, 360 and 370.
- **`app/gui-demos` runs in three shards**, with one `together` set: the
  `ElectricBellDemo/*` cases and Demonstration I's case.

## Alternatives considered

- **Put the bell cases in a group of their own.** It would work for this
  case, but every new cache-sharing set would need a new group and its own
  selection patterns in two places. Rejected for the general key.
- **A cache on disk shared between shards.** It would change the application
  for the tests' sake, and the shards would race to compute it. Rejected.

## Consequences

- With the recorded durations, the group's wall time is that of its longest
  shard: the bell set (about 255 s). It was the sum (about 740 s). A new
  demonstration goes to the least-loaded shard.
- Two more GUI processes run in parallel in t2. The suite was already sized
  for `--jobs 6`.
- Covered by `scripts/tests/test_run_tests.py` (`SchedulingTest`): a set stays
  in one shard in registration order, the rest is spread, and the shard
  displays are 350, 360 and 370.
