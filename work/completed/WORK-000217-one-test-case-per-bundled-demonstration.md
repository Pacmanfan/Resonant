# WORK-000217: One test case per bundled demonstration in the Demo Studio GUI suite

**Status:** completed
**Type:** BUG
**Request:** requests/processing/2026-12-04-the-demo-suite-test-that-runs--req-chat-20261204-002.md
**Requirements:** RES-DEMO-009, RES-DEMO-006
**Evidence:** VER-000216
**Test-Suites:** app
**Test-Run:** 20261204T021305-4112462

## Scope

REQ-CHAT-20261204-002 (BUG): `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults` ran all 19 bundled demonstrations one after another in a single test case. In recent t2 runs it took 236-542 s (per-worktree recorded durations 291-542 s) against the runner's 600 s per-case watchdog, and it was stopped at 600 s under load (TIMEOUT in runs 20261202T114533-3781997 and 20261202T125827-285752 and in the reported run 20261204T011414-3793950). Every new demonstration made it longer, so it failed t2 runs for unrelated requests. The demonstrations themselves were not at fault. One case simply held work that grew with the catalog.

## Implementation

- `tests/app/test_demo_studio.cpp`:
  - The case is value-parameterized over the demonstration catalog: `TEST_P(DemoStudioTest, EveryDemonstrationRunsFromACleanStateWithRealResults)` with `INSTANTIATE_TEST_SUITE_P(, DemoStudioTest, ValuesIn(bundledDemonstrations()), ...)`.
  - The ids come from `loadDemoLibrary()` (core, Qt-free) on the resource root the application uses (`RESONANT_RESOURCE_ROOT` when set, as `ResourcePaths` reads it first, else the source tree). They are read once when GoogleTest makes the cases, which happens in `InitGoogleTest`, before the QApplication exists and before the orchestrator's listing. No list is written by hand: a demonstration added to the catalog gets its case without a change to the test.
  - Each case starts from a clean application (the fixture's `SetUp`; the old loop called `fresh()` for each demonstration). It makes exactly the checks the single case made for each demonstration: the run completes, every step is `Done`, the run manifest exists, and the project's SHA-256 is recorded. Demonstration H is skipped (`GTEST_SKIP`) when Python is not available, where the loop printed a skip line and went on.
  - A failure names its demonstration: `DemoStudioTest/EveryDemonstrationRunsFromACleanStateWithRealResults/demo_b_acoustic_focusing`. GoogleTest allows only letters, digits and `_` in a case name, so each `-` of the id becomes `_`.
  - The instantiation has no prefix, and the fixture class is the same one the other cases use (now `TestWithParam<std::string>`; they ignore the parameter). The cases therefore keep the suite name `DemoStudioTest`, which the `app/gui-demos` group selects (`DemoStudioTest/*`) and the `app/gui` group leaves out. `scripts/test_manifest.json` is unchanged. The family keeps the old case's name, so the requirement and document references to `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults` still name what verifies them.
  - `DemoStudioTest.EveryBundledDemonstrationHasItsOwnCase` is the fast whole-catalog check (under 1 s). It keeps the old case's `ASSERT_GE(..., 8)` (A to H, and those added since) and checks, against GoogleTest's registered cases, that every demonstration the application lists has its own case, none missing and none left over.
  - Placement: GoogleTest registers the parameterized cases after every TEST_F of the suite, but `TestSuite::Run()` runs a suite's cases sorted by (file, line). Placed at the top of the file, the per-demonstration cases ran before the other DemoStudioTest cases while being listed after them. The runner contract (`scripts/run_tests.py` `continue_after_abort`) takes the first listed case without a result as the one a crash or hang ended in, so that order mismatch would have named the wrong case. The block is therefore at the end of the file, with a comment that says why. A run of four selected cases confirmed that the execution order now matches the listed order.
- `docs/requirements/automation.md`: RES-DEMO-009 amended with the per-demonstration cases, their names, their checks and the whole-catalog case.
- `docs/verification/tests.md`: the per-demonstration cases in `app/gui-demos`, and how to run one alone.

## Tests

- `python3 scripts/run_tests.py --plan` (and the plan's own case selection, read with a scratch script calling `run_tests.plan()`): `app/gui-demos` holds 37 cases: 31 `DemoStudioTest` (the 11 other cases, the whole-catalog case and 19 per-demonstration cases) and 6 `ElectricBellDemo`. The `app/gui` shards hold no `DemoStudioTest` case. `PROJECT_TEST_LIST=1` lists all 19 demonstrations, demo A to demo V.
- Direct runs: the whole-catalog case (0.6 s), demo B (1.2-1.6 s) and demo C (3.0 s) pass. The execution order of a filtered run matches the listed order.
- t2 run 20261204T021305-4112462 (linked as **Test-Run:**): classification PASS, wall 902.5 s at `--jobs 2`, one-minute load about 19-25 on 16 cores. Every group passed: structure, drift, doc integrity, invariants, repository, layering, `app/gui` (3 jobs, 246 cases, 423.2 s wall) and `app/gui-demos` (one process, 37 cases, all PASS, 559.4 s). The 37 cases ran in their listed order.
- Before and after:

  | | Longest single case | `app/gui-demos` group |
  |---|---|---|
  | Before (the single case, recent t2 runs) | 236-542 s (this worktree's last recorded: 487 s; TIMEOUT at 600 s in 20261202T114533-3781997, 20261202T125827-285752 and 20261204T011414-3793950) | 252-575 s wall, 18 cases |
  | After (run 20261204T021305-4112462) | 210.5 s (`.../demo_i_electric_bell`), next 154.2 s (`.../demo_j_energy_focusing_metamaterial`), 44.0 s (demo O); the other 16 demonstrations 1-31 s each | 559.4 s wall, 37 cases (536.3 s in the 19 per-demonstration cases) |

  The group's total is about what it was: the same demonstrations run, each from a clean application as before. What changed is the per-case watchdog, which now covers one demonstration (longest 210.5 s) instead of all 19.

## Regression impact and documentation

- Test structure only. No application code changed. `app/gui-demos` still runs as one process (the manifest gives it no shards), so the demonstration suites keep sharing one cached calculation. The group's total time is about the same as before. Each per-case watchdog now covers one demonstration instead of the whole catalog.
- Not changed, because the manifest is protected: spreading the demonstration cases over several processes would need a `shards` entry for `app/gui-demos` in `scripts/test_manifest.json`, and it would also split the cached calculation the group shares. The group's 900 s process timeout still bounds the whole group (559.4 s in this run), and the group still grows with every demonstration added, which is a limit for the manifest's owner to watch.
- Docs: RES-DEMO-009 (`docs/requirements/automation.md`), `docs/verification/tests.md`. No ADR: no architectural change.

## Traceability

REQ-CHAT-20261204-002 -> RES-DEMO-009, RES-DEMO-006 -> WORK-000217 -> VER-000216

## Transitions

- 2026-12-04T06:35:59.082441+00:00 created in active by agent-dev-20261204013045-9bcc96
- 2026-12-04T07:30:31.545052+00:00 active -> completed by agent-dev-20261204013045-9bcc96
