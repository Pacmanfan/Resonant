# WORK-000236: Reusable components after versioning and packages: a package's own components and the migration of component files

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-12-04-reusable-demonstration-compone-req-chat-20261204-005.md
**Requirements:** RES-DEMO-029, RES-DEMO-030
**Evidence:** VER-000236
**Test-Suites:** core, app

## Scope

Two follow-ups of REQ-CHAT-20261128-045 (reusable components) that needed REQ-CHAT-20261128-046
(versioning and packages):
1. an imported demonstration package's own components (<package>/demos/components) are loaded with it,
   after the user's and the bundled ones, and its uses resolve to them;
2. componentFromJson runs the versioning migration (migrateDocument).

Audit: the export side existed (Package.cpp planPackage packages every component a sequence's `use`
steps and `set` annotations name into demos/components/, the user's own with the authorization; test
`DemoPackage.TheReusableComponentsASequenceUsesArePackaged`). Import copied those files into the
imported demonstration's folder, but nothing loaded them: the controller's library held only the bundled
and the user's components, so an imported demonstration that used its author's own component failed with
"no component". componentFromJson compared the version with 1 by hand instead of reading through the
versioning chain.

## Implementation

- `src/core/demo/DemoComponents.h/.cpp`: `componentFromJson` reads through `migrateDocument` (the
  versioning chain of RES-DEMO-030): refusals now carry the registry's reasons ("written by a newer
  Resonant", "has no version", the oldest supported); the component keeps its `MigrationRecord`.
  `packageComponentFolder` and `componentLibraryFor(demo, base)`: for a demonstration imported as a package,
  the base library (bundled, then the user's) with the package's own components loaded after it (origin
  "package"), for that demonstration only; a broken package component is reported with the demonstration.
- `src/core/demo/Package.cpp`: `checkPackage` refuses a package whose component does not read (through the
  migrations), so an import never brings a component its demonstration cannot use.
- `src/app/DemoController.h/.cpp`: the package libraries are built with the component library (after
  every library load), `componentsOf(demoId)` gives a demonstration's library, and a run, the check before
  it and the authoring workspace use it. `src/app/PresentationEditor.cpp`: the timeline, the expansion and
  the Component list use the edited demonstration's library (refreshed when a sequence is loaded).
- Requirements: RES-DEMO-029 and RES-DEMO-030 extended (`docs/requirements/automation.md`, row in
  `requirements.txt`). No ADR: no architectural change (the component library and the package format
  are unchanged; the package already carried the components).
- Documentation: `docs/demos/REUSABLE_COMPONENTS.md` (the file read through the migrations, "In a
  demonstration package", limitations), `docs/demos/DEMO_PACKAGES.md` (import), `docs/demos/DEMO_VERSIONING.md`,
  `help/src/ui/demo-studio.md`, `IMPLEMENTATION_STATUS.md`.

## Tests

- `DemoComponents.AComponentFileIsReadThroughTheVersioningMigrations` (`tests/core/test_demo_components.cpp`):
  the registry's component format; a current file read with an unmigrated record; a newer, an older, a
  text and a missing version each refused with exactly migrateDocument's message; a folder reports the
  newer file by name and loads the rest.
- `DemoPackage.AnImportedPackagesOwnComponentsLoadWithItAndItsUsesResolveToThem`
  (`tests/core/test_demo_package.cpp`): demonstration D with a camera turn of its author's own, exported
  with the authorization, imported; the bundled components alone refuse the use, the package's library
  resolves it (origin package, steps spin.frame and spin.turn, the subject filled in); a bundled
  demonstration keeps the base library; a package's own orbit-reveal replaces the bundled one for it only;
  a broken package component is reported with the demonstration; a package whose component was written by
  a newer Resonant is refused at import.
- `DemoPackagesTest.AnImportedDemonstrationRunsWithTheComponentItsPackageBrought`
  (`tests/app/test_demo_packages.cpp`): in the application, the imported demonstration's component is in
  its library only, the check finds no component problem, the run completes with the use resolved to the
  package's component and its manifest records origin package; the same use in a sequence of no package
  does not start. (The turn frames the scene: demonstration D ends on its forced-response project, where the
  beam the core test names is not shown.)

- The bundled-component, demonstration validation, versioning, coverage and catalog tests pass unchanged; t2
  PASS (core 1896 cases, GUI 270, demos 39).

**Test-Run:** 20261204T103723-2770296

## Regression impact and documentation

- Every reader of component files (the bundled and the user's folders, the import check) now goes
  through the versioning registry; the bundled components are version 1, the current, and still load
  (`DemoComponents.EveryBundledComponentIsValidAndEveryKindHasOne`).
- Stated limitations: the component format has one version, so no older component file exists to migrate
  yet; a package's recording-profile components are not offered among the recording profiles.

## Traceability

REQ-CHAT-20261204-005 -> RES-DEMO-029, RES-DEMO-030 -> WORK-000236 -> evidence (pending)

## Transitions

- 2026-12-04T15:32:23.739082+00:00 created in active by agent-dev-20261204063400-32c6a6
- 2026-12-04T15:57:16.490600+00:00 active -> completed by agent-dev-20261204063400-32c6a6
