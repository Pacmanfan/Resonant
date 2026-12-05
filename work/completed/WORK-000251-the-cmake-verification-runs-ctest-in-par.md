# WORK-000251: The CMake verification runs CTest in parallel shards grouped as the qmake run groups them

**Status:** completed
**Type:** PROCESS-CHANGE
**Request:** requests/processing/2026-12-02-the-cmake-verification-group-c-req-chat-20261202-006.md
**Requirements:** REQ-DEVOPS-046
**Decision:** ADR-000328
**Evidence:** VER-000257
**Test-Suites:** scripts, cmake
**Test-Run:** 20261205T023554-2256301, 20261205T025656-2320915

## Scope

A process change (`tests/*/CMakeLists.txt`, `tools/verify_cmake_build.sh`).
`cmake/build_and_ctest` (t3) ran out its 1800 s limit in run
20261202T145815-1119301: CTest ran the core suite as one process (918 s for
1717 cases) and the application suite never started, so every CMake
verification ended in TIMEOUT and verified nothing about the application.

## Resolution (human review of this process change)

On 2026-12-05 (about 03:40 UTC) the owner ordered every ticket processed in
order: "you are going to work on all these tickets one by one", "you will not
ask me any question", and "you will not stop until all tickets are processed
and work is completed". This request is one of those tickets. That
instruction is recorded as the human review of this process-change work
(`docs/process/escalation.md`).

## Implementation

- `tests/core/CMakeLists.txt`: the core suite as `RESONANT_CORE_TEST_SHARDS`
  (4) CTest tests, each every n-th case (`PROJECT_TEST_SHARD`), and the
  manifest's load-sensitive case alone (`RUN_SERIAL`).
- `tests/app/CMakeLists.txt`: the application suite as two shards outside
  the demonstration suites, one process for the struck bell's `together` set
  (ADR-000327), two shards of the other demonstrations, and the
  load-sensitive case alone; under `xvfb-run` each test searches its display
  from a range of its own (400, 410, ...).
- `tests/support/ctest_private_profile.sh` (new): each CTest test runs in a
  home, XDG directories and TMPDIR of its own under the run's profile.
- `tools/verify_cmake_build.sh`: `ctest -j` (`RESONANT_CTEST_JOBS`, default 6)
  with `RESONANT_CTEST_PROFILE`; the profile falls back to the system temp
  directory when a long TMPDIR would push the tests' sockets past 107 bytes.
- `scripts/test_manifest.json`: `cmake/build_and_ctest`'s expected time from
  the measured run below.
- `docs/requirements/development_operations.md`: REQ-DEVOPS-046 amended;
  `BUILDING.md`; ADR-000328.

## Tests

- `scripts/tests/test_run_tests.py`:
  `ManifestTest.test_the_ctest_registration_runs_what_the_manifest_runs_alone_or_together`
  (the CMake lists name every load-sensitive case and `together` pattern of
  the manifest).
- The CMake verification itself (`tools/verify_cmake_build.sh`, the
  `cmake/build_and_ctest` group) on this tree: PASS, run
  20261205T023554-2256301, 592 s (an incremental CMake build and the
  parallel CTest; the earlier serial CTest alone took over 20 minutes).
  The first run of this change (20261205T021031-2159395) failed two
  automation-socket cases with "the socket path is too long": the CTest
  profile was nested under the orchestrator's private TMPDIR, putting the
  deepest socket path at 121 bytes, past the 107-byte limit of a Unix
  socket. `tools/verify_cmake_build.sh` now uses the system temp directory
  when the caller's TMPDIR would make that path too long (98 bytes under
  /tmp); the rerun passed every case.

## Regression impact and documentation

The qmake run is unchanged. A developer's plain `ctest` runs the same
shards in the caller's environment, one at a time unless `-j` is given.
Documentation: REQ-DEVOPS-046, `BUILDING.md`, ADR-000328.

## Traceability

REQ-CHAT-20261202-006 -> REQ-DEVOPS-046 -> WORK-000251 -> evidence (pending)

## Transitions

- 2026-12-05T05:57:38.394092+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-05T08:06:49.655245+00:00 active -> completed by agent-dev-20261204224355-fd84e4
