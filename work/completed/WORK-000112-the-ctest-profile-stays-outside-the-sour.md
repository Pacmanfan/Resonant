# WORK-000112: The CTest profile stays outside the sources when TMPDIR lies inside them

**Status:** completed
**Type:** BUG
**Request:** requests/processing/2026-11-29-on-master-the-cmake-suite-s-ct-req-chat-20261129-015.md
**Requirements:** RES-APP-019
**Evidence:** VER-000107
**Test-Suites:** cmake
**Test-Run:** 20261130T002021-3372631

## Scope

BUG (HIGH), found in the lead's t2 20261129T232225-2709120 in the main checkout
after REQ-CHAT-20261129-012: the CMake suite's CTest app run failed
`PythonUiTest.TheScriptEditorRunsScriptsAndSelectionsAndPointsAtErrors`
(test_python_console.cpp:170, the user's script directory inside the source
dir). It passed in the worktrees.

**Cause.** Not a string-prefix match. `tools/verify_cmake_build.sh` made the
private profile with `mktemp -d "${TMPDIR:-/tmp}/..."`. The test orchestrator
gives each job a TMPDIR under the checkout's `tmp/tr/<run>/<job>/tmp` when that
path is short enough for local sockets, which holds for `/home/dev/Resonant`.
For the longer worktree paths it falls back to the system's temp directory. In
the main checkout the profile, and with it HOME, `$HOME/.qttest/share/...` and
the script directory, lay inside the sources.

Reproduced: a stub ctest printing HOME under `TMPDIR=<worktree>/tmp/inside-tmp`
showed HOME at `<worktree>/tmp/inside-tmp/resonant-ctest.*/home`.

## Implementation

- **`tools/verify_cmake_build.sh`:**
  - The profile's base is TMPDIR only when it lies outside the source tree
    (resolved with `pwd -P`, compared with a trailing slash, so a sibling such
    as `<root>-worktrees` is not taken for the tree), otherwise `/tmp`.
  - The check: a profile that is still inside the tree stops the run with the
    reason.
  - The log line says the profile is outside the source tree.

## Tests

- Stub cmake and ctest, three TMPDIRs (inside the worktree, /tmp, unset): HOME
  was in /tmp every time. Before the fix, with TMPDIR inside, it was inside the
  tree (scratch check, not committed).
- The real verification, `TMPDIR=<worktree>/tmp/inside-tmp bash
  tools/verify_cmake_build.sh` (the main checkout's condition):
  - the profile went to the system's /tmp ("outside the source tree");
  - the Python import check passed;
  - CTest passed 2/2: resonant_core_tests 750 s, resonant_app_tests 536 s,
    PythonUiTest.TheScriptEditorRunsScriptsAndSelectionsAndPointsAtErrors
    included.
- The t2 (audits; cmake/build_and_ctest is t3 since ADR-000277):
  20261130T002021-3372631 PASS.

## Regression impact and documentation

- Only where the CTest profile lives; nothing else in the script changes.
- `docs/requirements/application_foundation.md` (RES-APP-019),
  `requirements.txt`, `BUILDING.md`.

## Traceability

REQ-CHAT-20261129-015 -> RES-APP-019 -> WORK-000112 -> evidence (pending)

## Transitions

- 2026-11-30T05:19:53.468104+00:00 created in active by agent-dev-20261128230417-d19bcd
- 2026-11-30T05:48:03.108999+00:00 active -> completed by agent-dev-20261128230417-d19bcd
