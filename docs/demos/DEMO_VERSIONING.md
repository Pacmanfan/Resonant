# Demonstration versions and migration

Every demonstration file says which format it is and which version of it
(`format`, `version`). Resonant reads every version from the oldest it supports
to the one it writes, and refuses the rest with the reason
(RES-DEMO-030, ADR-000310). The registry and the migrations are in
`src/core/demo/Versioning`.

## The formats

| Format | Current | Oldest read | History |
|---|---|---|---|
| `resonant.demo-profile` | 2 | 1 | 1 (2026-11-27): the first profile, datasets as texts in `data`; the definition's fields were added to it as optional ones. 2 (2026-12-04): `profileVersion`, and `datasets` in place of `data` |
| `resonant.demo-sequence` | 1 | 1 | 1 (2026-11-27): steps; narration, sounds, notes, annotations, paces and transitions were added as optional fields |
| `resonant.demo-tour` | 1 | 1 | 1 (2026-11-29) |
| `resonant.camera-bookmarks` | 1 | 1 | 1 (2026-12-03) |
| `resonant.demo-package` | 1 | 1 | 1 (2026-12-04): `DEMO_PACKAGES.md` |
| `resonant.demo-run` | 1 | 1 | 1 (2026-11-27): written by a run, read by `--compare-demo-runs` |
| `resonant.demo-component` | 1 | 1 | 1 (2026-12-04): a reusable component (`REUSABLE_COMPONENTS.md`); every component file is read through the migrations |
| `resonant.demo-coverage` | 1 | 1 | 1 (2026-12-04): the coverage registry (`DEMO_COVERAGE_SYSTEM.md`) |
| `resonant.demo-assets` | 1 | 1 | 1 (2026-12-04): a demonstration's kept assets with their provenance (`DEMO_ASSETS.md`) |
| `resonant.demo-results` | 1 | 1 | 1 (2026-12-04): the scientific result summary of a recorded run (`DEMO_ASSETS.md`) |

`DemoVersioning.EveryDemonstrationFormatHasAVersionAndAHistory` checks that the
registry has one history entry per version.

## Two versions: the format's and the demonstration's

- `version` is the version of the **format**: which fields exist and what they
  mean. It changes only when Resonant changes.
- `profileVersion` (profile) and `sequenceVersion` (sequence) are the
  **demonstration's own** revisions. Raise them when the demonstration changes
  (a new step, another project, a corrected number). The run manifest's
  `definition` records `profileVersion`, the format the profile was written in
  (`profileFormat.written`), what reading it changed (`migration`) and where it
  comes from (`origin`: bundled or imported). A package records both.

## Reading an older file

An older file is read through the migrations, one version step at a time, in
memory: the file on disk is not changed. What changed is kept with the profile
(`DemoProfile::migration`) and Demo Studio shows it under the profile's version
("written in profile format 1 and read through the migration to format 2"),
with anything the author should check.

Profile format 1 to 2:

- `profileVersion` is added as `"1"`.
- Each text of `data` becomes an entry of `datasets`. A trailing
  `(SYNTHETIC)`, `(measured)`, `(computed)` or `(supplied)` (any case) becomes
  the `origin`; a text that is one path becomes `file`, anything else
  `description`. A text without such a label gets the origin `unstated`, and
  the migration asks the author to state it.

A file is refused with the reason when it is:

- of a version newer than the current one: "written by a newer Resonant; this
  one reads versions 1 to 2 (open it with a newer Resonant)";
- older than the oldest supported version, or without a whole-number version;
- of another format than expected.

## Writing a migrated file

    resonant --migrate-demo demos/profiles/my-demo.json
    resonant --migrate-demo demos/profiles/my-demo.json --migrate-demo-output demos/profiles/my-demo.json

The first prints the changes and what to check; the second also writes the file
(here in place). The migrated file keeps its key order, its indentation, its last
line end and whether it escapes non-ASCII characters, so it differs from the
original only where the migration changed it. A current file is left alone.
No main window opens; the command exits 1 when the file cannot be read.

## When a format changes (the procedure)

1. Raise the format's `current` version in `demonstrationSchemas()` and add its
   history entry (date, request, what changed).
2. Write the migration step from the old version to the new one in
   `Versioning.cpp` and add it to `migrationSteps()`. A step works on the
   ordered document, keeps every key it does not change in its place, records
   each change in `MigrationRecord::changes`, and puts what the author must
   decide in `warnings`. It never invents a value it cannot derive (an origin
   it cannot read stays `unstated`).
3. Teach the reader (`profileFromJson`, `sequenceFromJson`, ...) the new
   version, and `toJson` to write it.
4. Keep a real file of the old version under `tests/data/demos/` and test that
   it is read and what the migration made of it (the profile's fixture is
   Demonstration G's version 1 profile).
5. Migrate the bundled files with `--migrate-demo ... --migrate-demo-output`,
   then state by hand what the migration could not know (Demo R's recorded
   full-wave runs were stated as computed this way).
6. Update the format's documentation (`DEMO_PROFILE_FORMAT.md`,
   `DEMO_SEQUENCE_FORMAT.md`, `DEMO_PACKAGES.md`) and this table.

Additions that older readers can ignore may stay within a version, as the
definition's fields did in profile format 1; a change of meaning, a renamed or
removed field, or a new required field needs a new version.

## Verification

`tests/core/test_demo_versioning.cpp` (`DemoVersioning.*`): the registry, the
version 1 fixture read and written again as version 2, origins the old text did
not state, newer and unsupported versions refused, a migrated file's layout, and
every bundled profile current with its datasets' origins stated.
`tests/app/test_demo_packages.cpp`: Demo Studio shows a migrated profile and
what to check.
