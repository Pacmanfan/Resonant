# ADR-000328: The CMake verification runs CTest in parallel shards grouped as the qmake run groups them

**Status:** ACCEPTED (process change; the owner's instruction of 2026-12-05 to process every ticket to completion is recorded as the human review in the work record)
**Date:** 2026-12-05
**Request:** REQ-CHAT-20261202-006 (PROCESS-CHANGE)
**Requirements:** REQ-DEVOPS-046 (tiered test orchestration), amended
**Builds on:** ADR-000186 (the tiered test orchestrator), ADR-000277 (the CMake build in t3 and the lead's check), ADR-000327 (gui-demos in shards that keep shared cases together)

## Context

`cmake/build_and_ctest` (t3, `tools/verify_cmake_build.sh`) builds the
project with CMake and runs CTest. CTest knew two tests: `resonant_core_tests`
and `resonant_app_tests`, one process each, run one after the other. On
2026-12-02 the core process alone took 918 s for 1717 cases (the qmake t2
runs them as four shards of 270-380 s); the group's 1800 s limit ran out
before the application tests started. Every CMake verification ended in
TIMEOUT and verified nothing about the application.

The qmake run of `scripts/run_tests.py` already groups the cases so that
they run side by side: shards of every n-th case (`PROJECT_TEST_SHARD`), the
cases that share the struck bell's calculation in one process (the
manifest's `together` set, ADR-000327), and the load-sensitive cases alone
afterwards.

## Decision

- **CTest registers the suites as the qmake run groups them**
  (`tests/core/CMakeLists.txt`, `tests/app/CMakeLists.txt`):
  - core: `RESONANT_CORE_TEST_SHARDS` shards (default 4), and the
    load-sensitive case alone (`RUN_SERIAL`);
  - application: `RESONANT_APP_GUI_SHARDS` shards of every case outside the
    demonstration suites (default 2), one process for the struck bell's set,
    `RESONANT_APP_DEMO_SHARDS` shards of the other demonstrations (default 2),
    and the load-sensitive case alone (`RUN_SERIAL`);
  - under `xvfb-run` each test starts its display search in a range of its
    own (400, 410, ...), so tests started together never race for a display.
- **Each test runs in a profile of its own.**
  `tests/support/ctest_private_profile.sh` gives a test a home, XDG
  directories and a TMPDIR under the run's private profile
  (`RESONANT_CTEST_PROFILE`, set by the verification script). Without it, a
  developer's plain `ctest` runs the command as it is.
- **The verification runs `ctest -j`** (`RESONANT_CTEST_JOBS`, default 6).
- **The registration follows the manifest.** A test
  (`ManifestTest.test_the_ctest_registration_runs_what_the_manifest_runs_alone_or_together`)
  fails when a load-sensitive case or a `together` pattern of
  `scripts/test_manifest.json` is missing from the CMake lists.
- **The group's expected time is measured**, not guessed: it is set from the
  verification run recorded in the work record.

## Alternatives considered

- **Raise the limit.** It would pass today and time out again as the suites
  grow, and keep the CMake verification three times slower than it needs to
  be. Rejected.
- **`gtest_discover_tests`** (one CTest test per case). Thousands of
  processes, each building the application's state again; the struck bell's
  calculation would be made once per case. Rejected.
- **Run CTest's tests through `scripts/run_tests.py`.** The CMake check is
  there to show that the CMake build works on its own, with CMake's tools.
  Rejected.

## Consequences

- The CMake verification finishes well inside its limit and reports a real
  PASS or FAIL for both suites.
- A new load-sensitive case or `together` set in the manifest must be named
  in the CMake lists as well; the manifest test says so.
- `ctest -N --test-dir build/cmake-verify` lists the shards; the shard counts
  are cache variables.
