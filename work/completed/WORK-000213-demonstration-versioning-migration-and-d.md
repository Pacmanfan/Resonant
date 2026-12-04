# WORK-000213: Demonstration versioning, migration and demonstration packages

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-9-4-demonstration-versioning-s-req-chat-20261128-046.md
**Requirements:** RES-DEMO-030
**Decision:** ADR-000310
**Evidence:** VER-000222
**Test-Suites:** core, app

## Scope

Prompt 29 step 14 (9.4 Demonstration versioning, 9.5 Import and export): versioned
demonstration profiles, compatibility with older profiles, migration procedures when
schemas change, and demonstration packages exported and imported with their
definition, configuration, geometry, material references, datasets, visualization
presets, camera paths, narration, documentation and an asset manifest, respecting
licensing and provenance and never including the user's private data without
explicit authorization.

### Audit: what existed and what was added

| Item | Before | Now |
|---|---|---|
| Versioned profiles | `format`/`version` fields, version 1 only (`Demo.cpp`); `sequenceVersion` for sequences; no profile revision | registry of every demonstration format with current/oldest version and history (`src/core/demo/Versioning`); profile `profileVersion`; profile format 2 |
| Compatibility with older profiles | a profile of another version was refused ("no migration", gap report) | migration chain read in memory by profile, sequence, tour and package readers; newer refused ("written by a newer Resonant"); Demo Studio shows a migrated profile and what to check; run manifest `definition` records profileVersion, format written, migration, origin |
| Migration procedures | none | `resonant --migrate-demo` (keeps key order, indentation, escaping); the documented procedure in `docs/demos/DEMO_VERSIONING.md`; all 19 bundled profiles migrated with the tool; Demo G's version 1 profile kept as the fixture |
| Package export | the presentation package of a recording (042, `writePackage` in DemoController) - not the demonstration | `src/core/demo/Package` plan/write; Demo Studio Export Package...; `--export-demo` |
| Definition, configuration, geometry, materials | in profile/sequence/project files | packaged; `contents` lists the projects' scene objects and materials with value provenance |
| Required datasets | free texts in `data` ("x (SYNTHETIC)") | structured `datasets` (origin, source, licence, redistributable); packaged with provenance; undeclared data files keep their header's provenance |
| Visualization presets, camera paths | in the profile and sequence; bundled bookmarks in `demos/cameras` | in the packaged definition; the bundled bookmarks a sequence names written to the package's `demos/cameras/bookmarks.json`, merged into the imported sequence |
| Narration | texts in sequences; recorded audio and supplied sounds | packaged (texts in the definition, recordings and sounds as files) |
| Documentation | presenter notes; help screenshots | packaged, plus a generated README.md |
| Asset manifest | none for demonstrations | `package.json`: role, origin, provenance, licence, redistributable, referencedBy, size, SHA-256; `excluded` with reasons |
| Licensing and provenance; no private data without authorization | MIT licence decided; data labelled synthetic in texts | resources under MIT; user's own files and non-redistributable datasets left out unless authorized (recorded), listed by package path only, never by machine location |
| Import | none | checked import (format/version, path safety, no links, size and SHA-256, loads alone) copying only listed files into the user's demonstrations folder; Demo Studio Import Package...; `--import-demo`; DemoController loads imported demonstrations and resolves their paths in their own folder first |

## Implementation

- `src/core/demo/Versioning.{h,cpp}` (new): format registry, histories, `migrateDocument` (ordered and plain JSON), profile 1 to 2 migration, `migrateText`.
- `src/core/demo/Package.{h,cpp}` (new): `planPackage`, `packageManifest`, `writePackage`, `checkPackage`, `importPackage`, `addImportedDemonstrations`.
- `src/core/demo/Demo.{h,cpp}`: `DatasetReference`, `datasetOrigins`, `DemoProfile::profileVersion`, `datasets` (replaces `data`), `migration`; `LoadedDemo::root`, `origin`; readers go through the migration; `toJson` writes format 2; validation of datasets and profileVersion.
- `src/core/demo/Tour.cpp`: the tour's version through the same check.
- `src/app/DemoController.{h,cpp}`: user demonstrations folder, imported demonstrations in the library, `planPackage`/`exportPackage`/`importPackage`, imported paths resolved in their own folder first (also narration audio and tour stops), `definition` records profileVersion, profile format, migration and origin; the reproduction record's datasets from `datasets`.
- `src/app/DemoStudioPanel.{h,cpp}`, `forms/DemoStudioPanel.ui`: Export Package... (asks for authorization when needed), Import Package... (offers replacing), version/migration/origin and datasets shown.
- `src/main/main.cpp`: `--migrate-demo`, `--migrate-demo-output`, `--export-demo`, `--demo-package-output`, `--include-private-data`, `--import-demo`, `--replace-demo`.
- `demos/profiles/*.json`: migrated to format 2 with the tool; Demo R's two recorded full-wave runs stated as computed.
- After merging REQ-CHAT-20261128-044 (authoring and validation before a run): `src/core/demo/DemoValidation.cpp` checks the profile's `datasets` (a file, or a description that cannot be checked), `tests/core/test_demo_authoring.cpp` sets `datasets`; `DemoController::validate` checks an imported demonstration against its own folder.
- After merging REQ-CHAT-20261128-045 (reusable components), as agreed with its author: the component format in the version registry, and a package's `component` role - the components a sequence's `use` steps and `set` annotations name, from the demonstration's, the resources' or the user's components folder (the user's need the authorization), kept in `demos/components/`. Loading an imported package's own components, and `migrateDocument` in `componentFromJson`, are left to REQ-CHAT-20261128-045's author.

## Tests

- `tests/core/test_demo_versioning.cpp` (`DemoVersioning.*`, 6 cases) with `tests/data/demos/profile-v1-demo-g-experimental-correlation.json`.
- `tests/core/test_demo_package.cpp` (`DemoPackage.*`, 6 cases, the components a sequence uses included).
- `tests/app/test_demo_packages.cpp` (`DemoPackagesTest.*`, 2 cases; an imported demonstration runs to completion with its numerical check, and again after Restart from its own folder).
- None depends on wall-clock timing: the app run waits for `runFinished` with a generous bound.

**Test-Run:** 20261204T042302-695928 (t2 PASS after merging master with REQ-CHAT-20261128-044, -045 and REQ-CHAT-20261204-001: core 1828 cases, app/gui 259, app/gui-demos 37, audits, layering)

## Regression impact and documentation

- Every profile reader and writer (`DemoProfile::data` removed); existing demo tests pass (version 1 profiles in tests are read through the migration).
- Documentation: `docs/requirements/automation.md` (RES-DEMO-030), `docs/demos/DEMO_VERSIONING.md`, `docs/demos/DEMO_PACKAGES.md` (new), `DEMO_PROFILE_FORMAT.md`, `DEMO_STUDIO_GAP_REPORT.md`, `DEMO_SYSTEM_ARCHITECTURE.md`, `help/src/ui/demo-studio.md`, `demos/README.md`, `demos/assets/README.md`, `IMPLEMENTATION_STATUS.md`, `DECISIONS.md`, `docs/README.md`, ADR-000310.

## Limitations

- A package is a folder, not an archive (no archive library; nothing installed).
- Help topics are not packaged; a file named only inside a script's code is not found.
- An imported demonstration cannot take the id of one of the application's own.
- Sequences, tours and bookmarks have one format version so far.
- The MCP tools (`python/resonant_api/mcp.py`, held by another request) do not export or import packages: open.

## Traceability

REQ-CHAT-20261128-046 -> RES-DEMO-030 -> WORK-000213 -> evidence (pending)

## Transitions

- 2026-12-04T06:11:27.404230+00:00 created in active by agent-dev-20261204004408-103135
- 2026-12-04T09:46:50.098385+00:00 active -> completed by agent-dev-20261204004408-103135
