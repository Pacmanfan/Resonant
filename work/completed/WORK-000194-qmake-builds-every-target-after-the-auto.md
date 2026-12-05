# WORK-000194: qmake builds every target after the automation library it links

**Status:** completed
**Type:** BUG
**Request:** requests/processing/2026-12-02-qmake-build-order-the-core-and-req-chat-20261202-001.md
**Requirements:** RES-API-PB-002
**Evidence:** VER-000197
**Test-Suites:** layering
**Test-Run:** 20261203T195547-1483056

## Scope

BUG. A clean qmake build at -j16 linked `resonant_core_tests` before
`libresonant_automation_api.a` was written (2026-12-02; earlier in t2 run
20261202T115346-3791916, where
`AutomationApi.TheDispatcherImplementsExactlyTheContractsMethods` failed only
because the test program was linked 3 s before the library was rewritten).

**Cause.** In `project.pro` the automation block added `automation_api` to
`app.depends`, `main.depends`, `core_tests.depends` and `app_tests.depends`
with `+=`, and the base assignments further down (`app.depends = core hardware
render`, ...) replaced those lists with a plain `=`. qmake evaluates in order,
so the generated top-level Makefile had no edge from these four sub-projects
to the adapter. Their own `PRE_TARGETDEPS` name the library file, but a
sub-make cannot build it and sees only that it exists, so it links whatever
the adapter's sub-make has written so far.

Before (generated top-level Makefile of this worktree):

    sub-src-app-app-pro-make_first: ...core ...hardware ...render FORCE
    sub-src-main-main-pro-make_first: ...core ...hardware ...render ...app FORCE
    sub-tests-core-core_tests-pro-make_first: ...core ...hardware ...gt_library ...help FORCE
    sub-tests-app-app_tests-pro-make_first: ...core ...hardware ...render ...app ...gt_library ...help FORCE

## Implementation

- `project.pro`: the `.file` and base `.depends` assignments come first; the
  optional blocks (automation API, Python module) follow and extend them with
  `+=`. A comment states why the order matters. Nothing else changes: the
  same sub-projects, files and dependency lists.
- After `make qmake_all` every one of the four rule families checked
  (`make_first`, `all`, `qmake_all`, `check`) of `app`, `main`, `core_tests`
  and `app_tests` names `sub-src-automation_api-automation_api-pro-...`;
  `make` builds `first: make_first`.
- CMake needed no change. A configure-only scratch tree
  (`cmake --graphviz`, then the generated `CMakeFiles/Makefile2`) shows
  `resonant_app`, `resonant`, `resonant_core_tests`, `resonant_app_tests`,
  `_resonant` and `resonant-automation` each with
  `<target>.dir/all: src/automation_api/CMakeFiles/resonant_automation_api.dir/all`:
  `resonant_core_tests`, `_resonant`, `resonant-automation` and
  `resonant_app` link the adapter directly, `resonant` and
  `resonant_app_tests` through `resonant_app` (PUBLIC).

## Tests

- `tools/check_layering.py` (suite `layering`) gains a build-order rule. It
  reads `project.pro` as qmake does (in order; `=`, `+=`, `-=`, `*=`; every
  scope entered, i.e. the build with every optional sub-project), finds each
  sub-project's `$$OUT_PWD/...` references (libraries, generated headers,
  `useAutomationApi(...)`) that point into another sub-project's build
  directory, and requires a path to that sub-project through the `depends`
  lists.
- On the unfixed `project.pro` it reports exactly four violations (`app`,
  `main`, `core_tests`, `app_tests` use `automation_api` without depending on
  it) and exits 1; on the fix it passes with none. `gtest`, `help`, `python`
  and `automation_host` were already ordered and are not reported.
- Scratch checks of the rule (not committed): a plain `=` after the
  automation block, `python.depends = core` after its block, a one-line
  scoped reassignment and `core_tests.depends -= automation_api` are each
  reported; `main` reaching the adapter only through `app` is accepted
  (make orders it transitively).
- The worktree build after `make qmake_all` (make -j4): the adapter archive
  was written before the headless host, the Python module, `resonant`,
  `resonant_app_tests` and `resonant_core_tests` were linked.
- t2 20261203T195547-1483056: PASS (core/unit 1717 cases, app/gui 212,
  app/gui-demos 18, audits, devsys/structure, layering/rules).

## Regression impact and documentation

- Build order only: `make` now waits for the adapter before compiling the
  application library (which uses its generated headers) and before linking
  the executable and the test programs. No source changes.
- Limitation: the `layering` group's cache key covers `tools/check_layering.py`
  and `src/**` (`scripts/test_manifest.json`, protected). A later change to
  `project.pro` or a `tests/*.pro` alone is reported CACHED in t2 until one of
  those inputs changes; t3 and `--no-cache` runs always run the check. Adding
  `project.pro`, `*.pri` and `tests/**/*.pro` to that suite's inputs needs a
  process-change request.
- Documentation: `docs/requirements/automation_api.md` (RES-API-PB-002
  amended), `docs/requirements/requirements.txt`, `BUILDING.md` (qmake
  section: how the build order is declared and checked).

## Traceability

REQ-CHAT-20261202-001 -> RES-API-PB-002 -> WORK-000194 -> evidence (pending)

## Transitions

- 2026-12-04T00:29:14.991027+00:00 created in active by agent-dev-20261203192635-3bb552
- 2026-12-04T01:10:04.180640+00:00 active -> completed by agent-dev-20261203192635-3bb552
