# WORK-000108: Core and GUI suites in three parallel shards; load-sensitive cases alone

**Status:** completed
**Type:** process-change
**Request:** requests/processing/2026-11-29-which-further-test-process-cha-req-chat-20261129-014.md
**Requirements:** REQ-DEVOPS-046
**Decision:** ADR-000278
**Evidence:** VER-000132
**Test-Suites:** scripts, audits, core, app
**Test-Run:** 20261130T025709-794973

## Scope

A process change approved by the owner (the request's text is the owner's
answer). Each ticket's t2 runs the core suite and the GUI suite as three
parallel processes each, with the same cases and the same pass rules, and runs
the few timing-sensitive cases on their own after the parallel phase; they still
must pass.

## Resolution (human review of this process change)

The owner was asked "Which further test-process changes do you approve?" and
answered (REQ-CHAT-20261129-014, 2026-11-30): "Split core and GUI suites (run the
core and GUI suites in 3 parallel processes each; same tests, same pass rules)
and Load-sensitive cases (mark the few timing-sensitive tests - web-panel event
stream, Python interrupt - to run on their own after the parallel phase; they
still must pass)." This approval is the human review of this process-change
work (`docs/process/escalation.md`). The lead (Cody) assigned the request.

## Implementation

- `tests/support/test_runner_contract.h` (new): the runner contract of
  `scripts/run_tests.py` for GoogleTest programs. Case names `<suite>/<test>`
  (the JUnit names, so recorded durations and quarantine globs keep their keys);
  `PROJECT_TEST_LIST` (exits before anything runs), `PROJECT_TEST_CASES`,
  `PROJECT_TEST_SHARD` and a repeatable `--filter` narrow GoogleTest's own
  selection and become an exact GoogleTest filter (nothing selected: exit 2);
  `PROJECT_TEST_RESULTS` JSON lines per case, flushed per line, a line for a
  failure outside a case, a summary line; a per-case watchdog
  (`PROJECT_TEST_CASE_TIMEOUT`, 600 s, TIMEOUT row and exit 124);
  `PROJECT_TEST_JUNIT` as before.
- `tests/core/main.cpp`, `tests/app/main.cpp`: use it. The GUI program lists
  its cases before it creates the `QApplication` (the orchestrator lists without
  a display). Without the variables both behave as before (CTest, direct runs).
- `tests/core/core_tests.pro`, `tests/app/app_tests.pro`: the header as an input
  of both projects (test selection and freshness). CMake needs no change (the
  header is included by a relative path).
- `tests/app/test_settings_isolation.cpp`: the probe copy of the GUI program
  gets none of the run's contract variables (it runs no case).
- `scripts/test_manifest.json` (protected; registered once the lead said it was
  free, after REQ-CHAT-20261129-002 and -013): `core` and `app` report
  `"results": "json"`; `core/unit` `"shards": 3`; the GUI suite in three
  processes: `app/gui` `"shards": 2` without `DemoStudioTest/*` and
  `ElectricBellDemo/*`, and the new group `app/gui-demos` with those two suites
  in one process (they share the struck bell's calculation through the session's
  result cache; see Results); `load_sensitive`: core
  `FunctionalServices/AnAnalysisRunsAsAJobAndItsResultBecomesStaleWhenTheGeometryChanges`,
  app `PythonUiTest/ALongScriptIsInterruptedAndNeverBlocksTheInterface`; GUI
  wrappers `xvfb-run -a -n {display}` (shards) and `-n 350` (demonstrations), so
  no two GUI processes search the same display range.
- `tests/core/test_functional_services.cpp`: `waitForJobs()` polls up to 120 s
  instead of 30 s (approved by the lead; its owner request
  REQ-CHAT-20261126-017 is completed). Every check is unchanged.
- `scripts/tests/test_agent_coordination.py` (protected test, part of this
  change): `WebPanel.test_the_event_stream_sends_a_snapshot_and_again_when_a_message_arrives`
  announces its "settle" step. The race: after the second snapshot the test sets
  the interval to 60 s; under load the stream's thread reaches its next wait
  only after that, waits 60 s for an unannounced change and the 20 s read
  timeout fires. Reproduced by delaying the stream's flush by 0.5 s (TimeoutError
  after 21 s); with the change it passes with 0, 0.5 and 2 s delays, and it still
  fails when the push is broken (announcements dropped). It checks the same
  three things as before.
- `scripts/run_tests.py` is not changed: it already shards JSON runners,
  balances by recorded duration, runs `load_sensitive` cases alone and retries a
  failed case alone with `--filter`.
- ADR-000278; REQ-DEVOPS-046 amended (`docs/requirements/development_operations.md`);
  `docs/process/build-contract.md`, `docs/verification/tests.md`; rows in
  `docs/requirements/requirements.txt`, `docs/decisions/decisions.txt`,
  `DECISIONS.md`.

## Load-sensitive cases (evidence)

From the run records of the track worktrees (168 records searched):

- `PythonUiTest/ALongScriptIsInterruptedAndNeverBlocksTheInterface`: failed 3
  times (32.3 s, its wait for the interrupted worker to go idle), passes alone.
- `FunctionalServices/AnAnalysisRunsAsAJobAndItsResultBecomesStaleWhenTheGeometryChanges`:
  failed 3 times at its 30 s job wait (30.9-31.3 s; about 8 s alone), twice
  FLAKY (passed when re-run alone).
- Not load-sensitive: `Jobs/RunningJobIsCancelledPromptly` (one FLAKY, a real
  defect fixed by REQ-CHAT-20261128-003); `PythonApi/ThePackageTestsPassAgainstThisBuildsModule`,
  `AutomationApi/...`, `AdaptiveStudies/...`, `Dynamics/...` and the
  `NonlinearNetwork` cases failed on code that was being changed (missing
  methods, out-of-date generated docs, wrong expectations), not on load.

## Tests

- `tests/core/test_runner_contract.cpp` (new, `RunnerContract`, 7 cases, and 4
  `RunnerContractProbe` cases that do nothing unless asked): the listing equals
  GoogleTest's registered, enabled cases in order; three shards partition them;
  a case list runs exactly its cases and records PASS / SKIP; a failure is
  recorded and fails the program; the watchdog names a hung case (TIMEOUT, exit
  124); `--filter` repeats and narrows `--gtest_filter`; GoogleTest's filter and
  disabled-case rules are reproduced. A copy never starts copies of its own.
- `scripts/tests/test_agent_coordination.py` `WebPanel` (changed case above).
- `scripts/tests/test_run_tests.py` (`SchedulingTest`, `ManifestTest`) on the
  changed registry.

## Results

All measurements on this worktree's build tree (qmake, no debug configuration),
`--jobs 6`, while the other tracks built and tested (load average 14-27 on 16
processors). "Before" runs the suites as registered before this request (JUnit,
one process each); the comparison scripts read the run records.

| Run | Configuration | core/unit wall | app/gui wall | Run wall | Load |
|---|---|---:|---:|---:|---|
| `20261130T011833-4003722` | before, 1 process each | 799.7 s (1343 cases) | 368.4 s (195) | 799.7 s | 23-24 |
| `20261130T013154-4133239` | 3 + 3 plain shards, same binaries | 463.3 s (1343) | 474.5 s (195) | 484.0 s | 20-24 |
| `20261130T023740-568594` | GUI before, final binaries | - | 396.0 s (199) | 396.0 s | 23 -> 14 |
| `20261130T024417-630975` | GUI as registered, final binaries | - | 181.5 s (199: 129.3 s shards, 179.7 s demonstrations) | 181.5 s | 14 -> 25 |
| `20261130T022723-434979` | the request's t2 (final registry) | 346.9 s (1420) | 161.7 s + 258.8 s demonstrations (199) | 456.4 s | 21-22 |

- **The same cases.** A sharded run executes exactly the cases of an unsharded
  run. The first pair, on the same binaries: 1343 = 1343 core cases and
  195 = 195 GUI cases, identical sets, no case twice, all PASS. The unsharded
  JUnit record lists one more core "case",
  `AcceleratedBenchmark/DISABLED_BenchmarkSolversAndKernels`. GoogleTest reports
  it as `status="notrun" result="suppressed"`, and the JUnit parser counts it as
  PASS; it ran in neither run. The final GUI pair has 199 = 199 identical cases.
  In the request's t2, the executed sets equal GoogleTest's own list of each
  program (`--gtest_list_tests` without disabled cases): 1420 core, 199 GUI.
- **Core:** 799.7 s -> 463.3 s on the same binaries (-42%); 346.9 s in the t2
  with 77 more cases.
- **GUI:** plain 3 shards made it slower (368.4 s -> 474.5 s; CPU 367 s ->
  1160 s). `ElectricBellDemo/*` reuses the struck bell that
  `DemoStudioTest/EveryDemonstrationRunsFromACleanStateWithRealResults` puts in
  `BellPresentationController`'s session cache, and every shard computed it
  again (0.4-4 s -> 130-230 s per case). With those two suites in one process
  (`app/gui-demos`) and the rest in 2 shards: 396.0 s -> 181.5 s on the same
  binaries (-54%), and CPU 396 s -> 429 s.
- **Contention:** the full-wave cases (EmYee, CavityResonator, Fdtd*) were 3-7
  times slower in parallel shards at this load; they use every processor. The
  gain is smaller on a saturated machine and larger on a quieter one.
  `AdaptiveReferenceStudy/TheAnswersFollowFromTheNumbers` repeats its suite's
  study in another shard (0.0 s -> 14 s): accepted.
- **Load-sensitive cases:** alone after the parallel phase they passed in every
  run: FunctionalServices 7.8 s and 8.4 s, PythonUiTest 1.4-1.8 s.
- **The gate's run.** `20261130T022723-434979` (the request's t2 after merging
  master) passed every core and GUI shard, the demonstration group, the
  load-sensitive jobs and the static checks. Its scripts suite failed one test,
  `test_workers.Identity.test_no_machine_specific_paths`. The cause was another
  request's landed record, `WORK-000112`, which named the checkout's absolute
  path; it was fixed on master by REQ-CHAT-20261130-001 (75d8f37), a
  documentation-only change. Classification: PRE-EXISTING / not this change.
  Only 75d8f37 was cherry-picked, so the binaries stayed unchanged. The rerun
  `20261130T025709-794973` PASSED: the scripts suite (378 tests) and the audits
  ran, and core/unit, app/gui, app/gui-demos and layering were CACHED from
  022723, so their binaries and inputs were identical. That rerun is the linked
  Test-Run. 022723's record is kept with the evidence for its case-level
  results.
- **`--jobs`:** the shards run at the same time only with enough workers. With
  the tracks' `--jobs 2` the processes would run two at a time; use `--jobs 6`.

## Regression impact and documentation

- **Impact.** Every t2 that selects the core or the GUI suite now runs them in
  parallel processes, and the two load-sensitive cases run alone after the
  parallel phase. No case is skipped, quarantined or weakened. The cases run in
  each shard keep GoogleTest's order. A run without the contract's variables
  (CTest in the CMake verification, a developer's direct run) is unchanged. A
  test binary built before this change is STALE until it is rebuilt. Cases of
  one suite now run at the same time as each other. They already ran beside
  other worktrees' runs, and every process has private profile, runtime and
  temporary directories. In the measured runs nothing collided and every case
  passed.
- **Documentation.** ADR-000278; REQ-DEVOPS-046 amended in
  `docs/requirements/development_operations.md`; `docs/process/build-contract.md`;
  `docs/verification/tests.md`; rows in `docs/requirements/requirements.txt`,
  `docs/decisions/decisions.txt` and `DECISIONS.md`.

## Finding reported to the lead

The scripts suite's tests scan repository files that are not among its
registry `inputs`. For example, `test_workers.Identity` reads nearly every
tracked file outside `requests/` and `evidence/`. A change to such a file
(`work/**`, `docs/**`, ...) can therefore leave the suite CACHED. The lead's
REQ-CHAT-20261130-001 met exactly this: its fix of WORK-000112 was reported
CACHED. Adding those paths as inputs would select the 5-8 minute scripts suite
for nearly every ticket, against the aim of this request. A narrower fix
belongs in its own process change: for example, the repository-scanning
classes as a light, always-run t0 group. The lead was told on 2026-11-30.

## Traceability

REQ-CHAT-20261129-014 -> REQ-DEVOPS-046 -> ADR-000278 -> WORK-000108 -> VER-000132

## Transitions

- 2026-11-30T04:41:49.726304+00:00 created in active by agent-dev-20261129232431-8704f6
- 2026-11-30T08:07:08.830805+00:00 active -> completed by agent-dev-20261129232431-8704f6
