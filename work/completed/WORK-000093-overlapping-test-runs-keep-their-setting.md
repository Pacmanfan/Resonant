# WORK-000093: Overlapping test runs keep their settings apart

**Status:** completed
**Type:** BUG
**Request:** requests/processing/2026-11-29-concurrent-ctest-runs-from-dif-req-chat-20261129-012.md
**Requirements:** RES-APP-019
**Evidence:** VER-000098
**Test-Suites:** app, cmake
**Test-Run:** 20261129T220335-1809339

## Scope

BUG (HIGH), found by Birch in a t2 (REQ-CHAT-20261128-015):
`MainWindowTest.WorkspaceLayoutPersistsBetweenSessions` failed in the
`cmake/build_and_ctest` group. Qt's test mode (`tests/app/main.cpp`) puts the
application tests' settings in `$HOME/.qttest/config/<org>/<app>.conf` and
ignores `XDG_CONFIG_HOME`, so every application-test process on the machine
shares one settings file: CTest of a CMake pre-build in one worktree, a t2's
CMake group in another, a direct run of the test binary. A run that starts
during another clears that file (`QSettings().clear()` at start) and the
other run's saved workspace is gone before it reads it back. Measured with a
small Qt program on this machine: with test mode on, `XDG_CONFIG_HOME` and
`XDG_DATA_HOME` change nothing, `HOME` moves the location. The orchestrator's
private profiles (XDG directories per job) therefore do not isolate it either.

## Implementation

- **`tests/app/main.cpp`:** every application-test process keeps its settings
  in a `QTemporaryDir` of its own (`QSettings::setPath` for the native and the
  INI format, user scope), whatever runs it (CTest, the orchestrator's app
  group, a direct run). A probe mode (`RESONANT_APP_TESTS_SETTINGS_PROBE`)
  starts like every run (clears its settings), writes one value, prints the
  settings file and exits: the second run of the regression test.
- **`tools/verify_cmake_build.sh`:** CTest runs with a home and XDG config,
  data, cache, state and runtime (mode 0700) directories of its own run, in a
  new directory of the system temp directory (`mktemp -d`), removed when the
  run ends. Not under the build tree, as the request first suggested: the
  build tree lies inside the sources, and
  `PythonUiTest.TheScriptEditorRunsScriptsAndSelectionsAndPointsAtErrors`
  checks that a user's script directory (under the home) is never among them;
  the first t2 (20261129T203105-917842) failed on exactly that. This also covers
  the test mode's application data (`$HOME/.qttest/share`) and the core
  tests' XDG lookups. `PYTHONUSERBASE` keeps pointing at the user's Python
  packages, which would otherwise disappear with the home (protobuf and numpy
  live in the user site on this machine). Before CTest runs, the script checks
  that numpy and protobuf, where the user's environment imports them, still
  import in the private profile, and stops with the reason otherwise. The exit
  status of CTest is kept.

## Tests

- `tests/app/test_settings_isolation.cpp`:
  `TestRunnerIsolation.ConcurrentRunsDoNotShareSettings` writes a token,
  starts a second copy of the runner (offscreen) that clears its settings and
  writes its own value, then checks that the token survives, the other value
  never appears here and the two settings files differ. With the old runner
  both used the one file, so the token was cleared.
- The script: two concurrent runs with stub `cmake`/`ctest` (a scratch check,
  not committed) got different homes, XDG and runtime directories, imported
  protobuf from the user site, returned CTest's exit status (0 and 3) and left
  no directory behind.
- t2 20261129T220335-1809339 PASS (app/gui 195 cases with the new one; the
  CMake build and CTest through the changed script; audits; layering).

## Regression impact and documentation

- Application tests no longer see a settings file another run left in
  `$HOME/.qttest` (they cleared it at start anyway). CTest's processes no
  longer see the user's home: user plugins under `~/.config` and the user's
  caches are out of the run, as in the orchestrator's own groups.
- `docs/requirements/application_foundation.md` (RES-APP-019 amended),
  `docs/requirements/requirements.txt`, `BUILDING.md` (testing section).
- The orchestrator's app group (`scripts/run_tests.py`) still keeps `HOME`;
  the runner's own private settings directory covers its settings. Its test
  mode application data stays under the real `$HOME/.qttest/share` (protected
  process file, not changed here).

## Traceability

REQ-CHAT-20261129-012 -> RES-APP-019 -> WORK-000093 -> evidence (pending)

## Transitions

- 2026-11-29T22:52:26.477389+00:00 created in active by agent-dev-20261128230417-d19bcd
- 2026-11-30T03:23:59.229473+00:00 active -> completed by agent-dev-20261128230417-d19bcd
