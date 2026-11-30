# ADR-000278: The core and GUI suites in three parallel shards; load-sensitive cases alone

**Status:** ACCEPTED (process change, approved by the owner on 2026-11-30)
**Date:** 2026-11-30
**Request:** REQ-CHAT-20261129-014 (PROCESS-CHANGE)
**Work:** WORK-000108
**Requirements:** REQ-DEVOPS-046 (the tiered test orchestrator), amended
**Builds on:** ADR-000186 (tiered tests), ADR-000249 (time limits for parallel
tracks), ADR-000277 (CMake verified periodically on master)

## Context

After ADR-000277 a ticket's t2 run is the qmake build, the static checks and two
test programs: the core suite (`core/unit`, about 1 260 cases) and the GUI suite
(`app/gui`, about 190 cases). Each ran as one process, so a run took at least as
long as the slower of the two, about 200 s alone and more under the load of
several tracks.

`scripts/run_tests.py` can already split a group into shards that run as
parallel processes, balanced by the recorded duration of every case, and can run
named timing-sensitive cases (`load_sensitive`) alone after the parallel phase.
It does so only for a program that implements the runner contract: it lists its
cases (`PROJECT_TEST_LIST`), runs a given list (`PROJECT_TEST_CASES`) and reports
a result per case as JSON lines (`PROJECT_TEST_RESULTS`, `"results": "json"`).
The two GoogleTest programs did not: they wrote a JUnit report and read none of
these variables.

Three cases fail under load and pass alone (from 168 run records of the track
worktrees):

- `PythonUiTest/ALongScriptIsInterruptedAndNeverBlocksTheInterface` waits a
  fixed time for an interrupted Python worker to become idle. It failed three
  times in recent track runs (32 s, the wait's limit).
- `FunctionalServices/AnAnalysisRunsAsAJobAndItsResultBecomesStaleWhenTheGeometryChanges`
  waits at most 30 s for a full-wave job that takes about 8 s alone. It failed
  three times in recent track runs (about 31 s each), twice it passed when re-run
  alone, and the lead reported a fourth failure at load 24-26.
- The scripts suite's
  `WebPanel.test_the_event_stream_sends_a_snapshot_and_again_when_a_message_arrives`
  timed out under load and passed alone (WORK-000069). It is a race in the test:
  after the second snapshot it sets the stream's interval to 60 s and sends a
  change without announcing it. Under load the stream's thread reaches its next
  wait only after the new interval is set, waits 60 s, and the test's 20 s read
  times out. Delaying the stream's flush by 0.5 s reproduces it every time.

The owner was asked which further test-process changes to make and answered:
"Split core and GUI suites (run the core and GUI suites in 3 parallel processes
each; same tests, same pass rules) and Load-sensitive cases (mark the few
timing-sensitive tests - web-panel event stream, Python interrupt - to run on
their own after the parallel phase; they still must pass)."

## Decision

1. **Both test programs implement the runner contract** in one shared header,
   `tests/support/test_runner_contract.h`, used by `tests/core/main.cpp` and
   `tests/app/main.cpp`:
   - a case is named `<test suite>/<test>`, as the JUnit report named it, so the
     recorded durations, the quarantine globs and earlier run records keep
     their names;
   - `PROJECT_TEST_LIST=1` prints `CASE <name>` for every case the run would
     execute, in execution order, and exits; the GUI program does so before it
     creates its `QApplication`, because the orchestrator lists without a
     display;
   - `PROJECT_TEST_CASES` (a file of names), `PROJECT_TEST_SHARD` (`i/n`) and a
     repeatable `--filter <pattern>` narrow GoogleTest's own selection; the
     selected names become an exact GoogleTest filter; nothing selected exits 2;
   - `PROJECT_TEST_RESULTS` receives one JSON line per finished case (suite,
     name, PASS / FAIL / SKIP, seconds), flushed line by line, a line for a
     failure outside any case, and a summary line;
   - while results are written, a per-case watchdog (`PROJECT_TEST_CASE_TIMEOUT`,
     600 s by default) records a hung case as TIMEOUT and exits 124, so the rest
     of its shard runs in a continuation process;
   - `PROJECT_TEST_JUNIT` still writes GoogleTest's XML report, and a run
     without any of these variables (CTest, a developer's run) is unchanged.
2. **Registry** (`scripts/test_manifest.json`): `core` and `app` report
   `"results": "json"`.
   - `core/unit` runs as 3 shards.
   - The GUI suite runs as 3 processes: `app/gui` in 2 shards and `app/gui-demos`,
     one process for `DemoStudioTest/*` and `ElectricBellDemo/*`
     (`cases` / `exclude_cases`). These two suites share one calculation, the
     struck bell, through the session's result cache
     (`BellPresentationController`): the first case that opens the bell computes
     it, and the others reuse it. A first measurement with the GUI suite in three
     plain shards put the bell's cases into different shards. Each shard computed
     the bell again: `ElectricBellDemo` cases went from 0.4-4 s to 130-230 s. The
     GUI group then took 474 s instead of 368 s and 1 160 s of CPU instead of 367 s.
     Cases that share a per-process cache are kept in one process.
   - Each GUI process searches for a free virtual display in a range of its own:
     `xvfb-run -a -n {display}` (300, 310, ... for the shards) and `-n 350` for
     the demonstrations.
   - Each GUI process already keeps its settings in a directory of its own
     (REQ-CHAT-20261129-012).
   - `run_tests.py` is unchanged: shards, case lists, `cases` / `exclude_cases`
     and `load_sensitive` are existing features of the orchestrator.
3. **Load-sensitive cases** run alone after the parallel phase (`load_sensitive`):
   the two cases above. They still run and must pass; only their scheduling
   changes. The full-wave job wait of `FunctionalServices` gets a limit of its own
   of 120 s instead of 30 s (the lead approved it). It is the polling helper's
   limit only; every check is unchanged.
4. **The web-panel case** waits for its synchronisation step by announcing it,
   instead of relying on the stream's thread having started its short wait. The
   case checks the same three things: the first snapshot, a polled change and a
   pushed change within 10 s with a 60 s polling interval.
5. **Use.** The shards run in parallel only when the run has the workers for
   them: a t2 run uses `--jobs 6` or more (the default is 8 on this machine).
   With `--jobs 2` the six processes run two at a time, and the run takes about
   as long as before.

Nothing else changes. Every case still runs and must pass; nothing is
quarantined, skipped or weakened; the time limits of ADR-000249 apply to each
shard.

## Consequences

- A sharded run executes the same cases as an unsharded one; the comparison and
  the times before and after are recorded in the evidence of WORK-000108.
- A failing case is re-run alone by its name (`--filter`), so a case that fails
  only under load is reported FLAKY, as for the other JSON runners.
- The core and GUI suites run three processes each at the same time, so cases
  of one suite now overlap each other. They already ran next to other worktrees'
  runs, and each process has private profile, runtime and temporary
  directories.
- Parallel processes compete for the machine. The full-wave cases use every
  core and were 3-7 times slower in a shard at load 20-24. The core suite's
  wall time still fell from 800 s to 463 s. The gain is larger on a quieter
  machine and smaller on a busier one.
- Cases that depend on a per-process cache cost more when they are split.
  `AdaptiveReferenceStudy` repeats its study in a second shard (about 14 s),
  which is accepted. A new suite that shares a cache with another belongs in
  that suite's process.
- A test program built before this change cannot list its cases. It is STALE
  after the change (its main source is newer), so a run rebuilds it first
  (`--build`).
