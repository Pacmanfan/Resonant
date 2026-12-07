# WORK-000298: LumaForge phase 8: integration and release readiness

**Test-Run:** 20261206T221448-4180662

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-lumaforge-phase-8-integration--req-chat-20261206-020.md
**Requirements:** RES-LUMA-018, RES-LUMA-021, RES-LUMA-023, RES-LUMA-016, RES-LUMA-002
**Decision:** ADR-000337
**Evidence:** VER-000303
**Test-Suites:** lumaforge, layering, core, app, scripts

## Scope

LumaForge phase 8 (the prompt's phase 8, sections 17, 20, 21, 24 and 25): the automation
transport, the documentation and its scientific references, the full regression run, the
usability, performance and architecture audits, the example verification, packaging and
installation in the Linux bundle, and the independent launch.

Decisions (ADR-000337 decision 4 applied; no new ADR: the transport follows ADR-000235's server
and the proto convention):
- `LumaForgeService` stays in package `resonant.v1` (`proto/resonant/v1/lumaforge`), so the
  Python client reaches it by attribute like every resonant.v1 service; it is served only by the
  LumaForge process. Resonant's dispatcher and the two tests that compare it with the whole
  contract (core `TheDispatcherImplementsExactlyTheContractsMethods`, Python
  `test_automation_api.py`) leave it out by name.
- Five RPCs with Struct/Value payloads, one per permission class (Describe without a session;
  Read, Modify, Execute, Files), rather than one RPC per operation: 55 operations would double
  the contract and every operation already has a JSON schema in `docs/lumaforge/API.md`. The
  permission is enforced per operation (`operationAccess`, `requiredAccess`: a `path` or a
  `directory` makes any operation a files operation) and a misrouted call names the right RPC.
- Files are offered only with `--allow-files <folder>` and confined to that folder (the
  default policy is read, modify, execute, as for Resonant's remote sessions).
- The dispatcher gained registration groups and `addUnary`/`addBlocking` (two small public
  additions) instead of a second dispatcher: sessions, permissions, audit, the Hello handshake
  and the JSON-call path stay one implementation.
- The window serves with `--automation` by marshalling each call to its GUI thread through the
  same `LumaProjectController` (`reply`), so the window shows what a client changes and the GUI
  and automation share one path.
- A full ZIP and the package lane are a release activity (ADR-000186); this phase extends the
  bundle and its validation and records what ran (`docs/audits/lumaforge-release-readiness.md`).

## Implementation

- `proto/resonant/v1/lumaforge/lumaforge_service.proto` (new): `LumaForgeService`
  (`DescribeLumaForge`, `ReadLumaForge`, `ModifyLumaForge`, `ExecuteLumaForge`,
  `FilesLumaForge`), every service and RPC commented.
- `src/automation_api/Dispatcher.{h,cpp}`: `Group` (application, project and scene, physics,
  automation, streams; all by default) and `addUnary`/`addBlocking`.
- `src/lumaforge/automation/` (new static library, no Qt): `LumaForgeAutomation` (the server,
  the session host, the dispatcher with the application group, `GetApplicationInfo` naming
  LumaForge, the five RPCs with permission routing, file confinement, error mapping and audit;
  the default socket `lumaforge.sock` and token `lumaforge.token`); `lumaforge_automation.pro`.
- `src/lumaforge/model/LumaForgeService.{h,cpp}`: `operationAccess`, `requiredAccess`,
  `access` in `service.describe`, `examples.check`; `ExampleBuilder.{h,cpp}`:
  `ExampleCheck::toJson`, `wasRebuilt`.
- `src/lumaforge/main/main.cpp`: `--serve` (headless, `QCoreApplication`, until SIGINT or
  SIGTERM) and `--automation` (the window) with `--socket`, `--no-socket`, `--tcp`,
  `--token-file`, `--discovery-dir`, `--no-discovery`, `--allow-files`, `--open`;
  `LumaProjectController::reply` (the whole envelope; `call` wraps it).
- Build: `project.pro` (the library inside the automation API block), `lumaforge.pro`,
  `lumaforge_tests.pro`, `src/lumaforge/CMakeLists.txt`, `tests/lumaforge/CMakeLists.txt`,
  top-level `CMakeLists.txt` (the bundle target depends on `lumaforge`).
- `tools/check_layering.py`: only `src/lumaforge/automation` includes the services or the
  automation API, and it includes no Qt.
- Release: `src/lumaforge/CMakeLists.txt` installs `bin/lumaforge` and
  `share/lumaforge/{examples,docs}` in the bundle layout too; `tools/release/launcher/lumaforge`
  (new); `package.py` (required files, the launcher written); `validate_bundle.py`
  (executables, `lumaforge.token` as a private file, `lumaforge --version`, `--smoke-test`, the
  automation server with the bundled Python client); `tools/release/README.txt`;
  `docs/release/DEPLOYMENT.md`.
- Usability audit fixes: the preview's four tabs fit the panel (`LumaTheme.cpp`), the gallery
  says "9 examples" (`ExampleGallery.cpp`), the guide window reads the pages in the guide's order
  (`DocumentationWindow.cpp`).
- Documentation: `docs/lumaforge/LIGHTS.md`, `PROJECTION.md`, `MATERIALS.md`, `SCIENCE.md`
  (new); `API.md` (the transport, `examples.check`, versioning); `README.md`,
  `CAPABILITIES.md`; `docs/audits/lumaforge-release-readiness.md` (new: the audits and the
  section 25 checklist); `docs/architecture/LUMAFORGE_ARCHITECTURE.md` (phase 8 as
  delivered); `docs/requirements/lumaforge.md` (RES-LUMA-002, 016, 018, 021, 023 delivered);
  `IMPLEMENTATION_STATUS.md`; `docs/README.md`; `docs/reference/PROTOBUF_API.md` regenerated by
  `tools/automation/generate_protobuf_docs.py`.
- `src/lumaforge/model/LumaDesign.cpp`: a local renamed (`conditionTask`) so the Release build
  of the ZIP compiles without the `-Wshadow` warning.

## Release run (ZIP)

A ZIP was built from the interim commit 7fd7aa5a (a committed tree, in a separate worktree) by
`tools/release/build_linux_zip.sh` on 2026-12-07 UTC and validated by
`tools/release/validate_bundle.py`: 62 checks passed, 0 failed (2043.8 s), among them
`lumaforge --version`, `lumaforge --smoke-test` under a virtual display and the bundled Python
client calling `lumaforge --serve`. The record is
`evidence/VER-000303/RESONANT-Linux-x86_64-0.1.0.validation.json`. The
clean-machine lane and the package lane's own run were not run; the ZIP is not published (the
owner's licensing decision and the LGPL sources are needed, `docs/release/DEPLOYMENT.md`).

## Test run

t2 run 20261206T221448-4180662 (`--build`, 23 jobs): PASS with FLAKY cases. lumaforge/model
(74), lumaforge/gui (31) and lumaforge/examples (8) passed, with core/unit (2168), app/gui
(321), app/gui-demos (46), scripts/unit, layering and the audits. Under a load average of 65 to
76 from other work, four shards timed out or failed and every listed case passed alone
(OpticsOperations/EveryConfigurationIsDesignedThroughTheFunnel, SingingBowl/TheSingingFrequencies
ChangeLittleWithTheMesh, StructureDisplay/TheSteadyField..., PhysicalComputingPanelTest/AFullWave
FieldIsShownInTheViewportInStepWithThePlot, ResonantPendulumDemo/TheDemonstrationRunsUnattended...):
none is in code this request changed; classification EXPECTED / PRE-EXISTING load timing.

## Tests

- `tests/lumaforge/test_lumaforge_automation.cpp` (new, `LumaAutomation`, model group):
  the contract lists the five RPCs and every operation has its method and class; a server in
  process (application information, discovery without project methods and without files,
  Describe without a session, refusal without one, the flow, misrouted, unknown, files without
  the permission, a service error's code, a calculation, a read-only session refused a change,
  the audit trail); the `lumaforge --serve` executable (a design calculated and validated
  through the transport, files saved inside the folder and refused outside, an export, an
  example checked, SIGTERM removing the socket and the token); the Python client.
- `tests/core/test_automation_api.cpp`: `ADispatcherServesTheGroupsItIsGivenAndAHostsOwnMethods`
  (new); the contract comparison leaves LumaForgeService out. `python/tests/test_automation_api.py`:
  the same for the Python checks.
- `tests/lumaforge/test_lumaforge_gui.cpp`: the guide's new pages and the four classes;
  `test_lumaforge_fabrication_gui.cpp`: the preview tabs fit; `test_lumaforge_examples_gui.cpp`:
  the gallery's message.
- `scripts/test_manifest.json`: `LumaAutomation/*` in the lumaforge model group.

## Regression impact and documentation

- The dispatcher's default is all groups, so Resonant's server is unchanged (the core contract
  test still compares every Resonant method). The new proto adds a service to the descriptor
  set; the schema compatibility check allows additions.
- The bundle gains a launcher and an executable; `validate_bundle.py` gains checks that need a
  built ZIP (see the release audit for what ran).
- Documentation as listed above.

## Traceability

REQ-CHAT-20261206-020 -> RES-LUMA-018, RES-LUMA-021, RES-LUMA-023, RES-LUMA-016, RES-LUMA-002 -> WORK-000298 -> evidence (pending)

## Transitions

- 2026-12-07T01:47:27.211859+00:00 created in active by agent-dev-20261206131719-ff86ad
- 2026-12-07T03:47:16.429832+00:00 active -> completed by agent-dev-20261206131719-ff86ad
