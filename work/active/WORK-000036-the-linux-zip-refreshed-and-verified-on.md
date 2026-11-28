# WORK-000036: The Linux ZIP refreshed and verified on clean machines with the essential operations

**Status:** active
**Type:** feature
**Request:** requests/processing/2026-11-28-9-2-linux-distribution-produce-req-chat-20261128-010.md
**Requirements:** RES-DIST-016, RES-DIST-012, RES-DIST-013
**Decision:** ADR-000239
**Evidence:** pending
**Test-Suites:** core, gui, cmake, audits, package

## Scope

Prompt 27, Parts IX.2 and IX.3:
- the self-contained Linux ZIP, with the executable, Qt runtime and plugins,
  resources, supporting libraries, offline help, examples, reference data and
  demonstrations; no root, installer or environment set-up; the baseline
  documented;
- clean-machine validation in the `resonant-clean/*` images: start-up, GUI
  rendering, physics calculations, example loading, data import, saving and
  reopening, service availability, MCP where supported, offline operation
  and resource discovery;
- every missing dependency and failure recorded; not complete until the
  clean-machine tests pass.

## Implementation

- **`src/app/EssentialChecks.{h,cpp}`** (new) and **`src/main/main.cpp`**:
  `resonant --check-essentials <folder>`, run in the real main window:
  - resources, all inside the package for a bundle;
  - four solvers against closed forms;
  - the focused-array field job through the job system, focused laterally
    at its target, with the axial focal shift reported;
  - a laboratory CSV import, the original's SHA-256 unchanged;
  - saving and reopening, identical, the dataset readable;
  - the automation server answering the package's Python client;
  - MCP's tools through it;
  - `resonant-automation methods` and a call.
- **`tools/release/validate_bundle.py`:** runs `--check-essentials` on the
  extracted ZIP in the sanitized environment.
- **`tools/release/clean_machine_test.sh`:** step 18 runs `--check-essentials`
  in every desktop container, offline; the summary carries its result and
  names failing checks.
- **`tests/core/test_automation_api.cpp`:** the REQ-003 stream test failed
  once under load in the CMake ctest. All 20 rounds ran in 0.6 s, because
  each round stopped listening as soon as the create's reply arrived, before
  the event stream (which starts "from now" when its handler first runs) was
  live. It now listens for a second after each reply. It passed eight
  concurrent runs.

## Tests

- **`tests/app/test_essential_checks.cpp`** (new): every check passes in the
  build tree, with no skip.
- **The package lane on a ZIP built from a commit in a clean worktree:**
  `validate` and `clean-machine` (results below).

## Regression impact and documentation

- **Regression impact.** A new command-line mode only; the existing checks
  are unchanged.
- **Documentation.**
  - ADR-000239;
  - `docs/requirements/distribution.md` RES-DIST-016;
  - `DEPLOYMENT.md` (the lane's checks; building in a clean worktree);
  - `LINUX_ZIP_DISTRIBUTION.md` (`--check-essentials`);
  - `RELEASE_REPORT.md` and `LINUX_COMPATIBILITY.md` (this run's results);
  - `IMPLEMENTATION_STATUS.md`, the gap analysis (section 8), and the
    indexes.

## Traceability

REQ-CHAT-20261128-010 -> RES-DIST-016, RES-DIST-012, RES-DIST-013 -> WORK-000036 -> evidence (pending)

## Transitions

- 2026-11-28T23:20:55.365234+00:00 created in active by agent-dev-20261126151713-76f632
