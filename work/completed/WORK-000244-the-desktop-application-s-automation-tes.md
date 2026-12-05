# WORK-000244: The desktop application's automation test gives the application a runtime directory whose socket path fits

**Status:** completed
**Type:** BUG
**Request:** requests/processing/2026-12-02-the-desktop-application-s-auto-req-auto-20261202-002.md
**Requirements:** RES-API-GUI-002
**Evidence:** VER-000253

## Scope

`test_the_desktop_application_serves_the_same_protocol_and_cleans_up_on_a_signal`
(`python/tests/test_automation_api.py`, run by the core test
`PythonApi.ThePackageTestsPassAgainstThisBuildsModule`) failed in every t2 run
from the crash track's worktree. It made the application's `XDG_RUNTIME_DIR`
with `tempfile.mkdtemp()` under the runner's TMPDIR. That checkout's path just
meets `scripts/run_tests.py`'s 60-character scratch budget, so the runtime
directory was 86 characters long, and `$XDG_RUNTIME_DIR/resonant/automation.sock`
no longer fit the 107 bytes of `sun_path`. The application printed "automation
server: the socket path is too long" and exited before reporting its server.
The test had discarded its stderr, so the failure only said "the application
did not report its automation server".

## Implementation

- `python/tests/test_automation_api.py`:
  - `_runtime_dir_whose_socket_fits()` makes the runtime directory under
    TMPDIR when the application's socket path fits `sun_path`, else a short
    directory under `/tmp`, as `scripts/run_tests.py` falls back for its own
    scratch.
  - The desktop test asserts that the path fits before starting the
    application.
  - The application's stderr goes to a file in the runtime directory (outside
    the checked `resonant/` folder) and is quoted in the failure message.
- `docs/requirements/automation_api.md`: RES-API-GUI-002's verification names
  the new cases.
- The same cause in two more tests (found by this worktree's t2 runs
  20261205T002101-1422435 and 20261205T002949-1570114, where they were the
  only failures): `tests/core/test_demo_package.cpp` (`DemoPackage.*`) and
  `tests/app/test_demo_packages.cpp` (`DemoPackagesTest.*`) put "the user's
  own" files in the system temp directory and expect them to be copied into
  a package as not Resonant's resources. With the runner's TMPDIR inside the
  checkout those files are under `RESONANT_SOURCE_DIR`, which a development
  build treats as its resources, so they were not copied. Both tests now put
  them outside the source tree (`/tmp` when the temp directory is inside it),
  as the desktop test does for its runtime directory.

## Tests

- `DesktopRuntimeDirectory.test_a_runtime_directory_under_a_long_tmpdir_falls_back_to_one_whose_socket_fits`:
  under a TMPDIR whose runtime directory would not fit, the helper returns a
  directory whose socket path fits and leaves nothing behind in the long one.
  Without the fix the runtime directory would be the long one.
- `DesktopRuntimeDirectory.test_a_runtime_directory_under_a_short_tmpdir_is_kept_there`.
- `DemoPackage.*` (7) and `DemoPackagesTest.*` (3) pass with
  `TMPDIR=<checkout>/tmp/tt/tmp`, the condition under which they failed.
- The desktop test itself runs in the t2 of this worktree (the one that used to
  fail), through `PythonApi.ThePackageTestsPassAgainstThisBuildsModule`
  (`--suite core --no-cache`, because the core cache ignores `python/tests/`).

**Test-Run:** 20261205T004947-1719656 (t2, PASS)
**Test-Run:** 20261205T010644-1869800 (PASS) (`--suite core --no-cache`, t1, run against this request: the Python package tests and the desktop test from this worktree)

## Regression impact and documentation

Test-only. Where TMPDIR already fit (every other worktree, the main checkout),
the runtime directory is made exactly as before. Documentation:
RES-API-GUI-002's verification line.

## Traceability

REQ-AUTO-20261202-002 -> RES-API-GUI-002 -> WORK-000244 -> evidence (pending)

## Transitions

- 2026-12-05T03:54:46.978137+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-05T06:13:32.107529+00:00 active -> completed by agent-dev-20261204224355-fd84e4
