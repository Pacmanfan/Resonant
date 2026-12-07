# Demonstration packages

A demonstration package carries one demonstration to another Resonant
installation: everything it needs to run, and an asset manifest that says for
each file what it is, where it comes from and under which terms it may be passed
on (RES-DEMO-030, ADR-000310; `src/core/demo/Package`). It is a folder, as the
presentation package of a recording is (`VIDEO_PRODUCTION_GUIDE.md`); compress
it with any tool to send it.

A demonstration package is not the presentation package: that one holds a
finished recording (video, subtitles, results), this one the demonstration
itself.

## Export

- Demo Studio: select the demonstration, **Export Package...**, choose where;
  the package is written into `<folder>/<id>-package`.
- Command line: `resonant --export-demo <id> --demo-package-output <folder>`
  (a new or empty folder). No main window opens.

What it holds, in the layout of Resonant's resources, so the definition's paths
stay valid:

| Part | Where |
|---|---|
| Definition | `demos/profiles/<id>.json` (in the current profile format, migrated when it was older) and its sequence |
| Configuration | the projects the profile and its `open-project` steps open; they hold the geometry and the material references (listed in `package.json` under `contents`) |
| Datasets | the profile's `datasets`, the files its steps name (experiment data, laboratory files) and the files its projects name (relative to the project) |
| Visualization presets | the profile's initial `visualization` and the sequence's `visualization` and `layers` steps (in the definition) |
| Camera paths | the sequence's camera steps and own bookmarks (in the definition), and `demos/cameras/bookmarks.json` with the bundled bookmarks its camera steps name |
| Narration | the narration texts (in the sequence), recorded voice-overs and supplied sounds |
| Reusable components | the components its `use` steps and `set` annotations name (`REUSABLE_COMPONENTS.md`), in `demos/components/`: the demonstration's own, Resonant's, or the user's (which need the authorization) |
| Documentation | the presenter notes, the help's screenshots the profile names, and `README.md` (what it is, what it holds, what was left out, its terms, how to import it) |
| Asset manifest | `package.json` |

Python scripts and workflow files a step names are included the same way.

### The asset manifest

`package.json` (`resonant.demo-package`, version 1):

- `demonstration`: id, name, `profileVersion`, the sequence's id and version,
  the profile format it is packaged in and the one it was written in, and its
  origin (bundled or imported);
- `created`, `application`;
- `contents`: the parts above, with the projects' scene objects and materials
  (id, name and the provenance of their values);
- `assets`: every file in the package with `path`, `role` (definition,
  sequence, configuration, dataset, narration, sound, camera, component,
  documentation, script, workflow, file), `origin` (resources, user, package), `provenance`
  (measured, synthetic, computed, supplied, unstated for data; application for
  Resonant's own files), `licence`, `redistributable`, `referencedBy`, `bytes`
  and `sha256`;
- `excluded`: every file named but left out, with the same fields and a
  `reason`;
- `licensing`, `limitations` (the profile's), `authorization` (when the user's
  own files were included) and `migration` (when the profile was older).

## Licensing and provenance

- Files from Resonant's resources are passed on under Resonant's licence, the
  GNU Lesser General Public License, version 3 (the MIT License in packages
  written before 2026-12-07; a package states the licence it was written under).
- A dataset keeps what its profile states: origin, source, licence. A data file
  the profile does not declare keeps the origin its own header states
  (`# provenance: synthetic`), else `unstated`. Synthetic data is never
  presented as a measurement.
- **The user's own files** (anything outside Resonant's resources) and
  **datasets marked `"redistributable": false`** are left out unless the user
  explicitly authorizes them. Demo Studio lists them and asks; on the command
  line, `--include-private-data "<who authorized it, on which terms>"`. The
  statement is recorded in `package.json` (`authorization`).
- A file left out is listed under `excluded` by its package path, role and
  reason. Its location on the user's machine is never written: a file from
  outside the resources gets the package path `user/<name>`, and the
  definition names it there, so a recipient who has the file knows where to
  put it.

## Import

- Demo Studio: **Import Package...**, choose the package's folder.
- Command line: `resonant --import-demo <folder>` (`--replace-demo` to replace
  an earlier import).

The package is checked before anything is copied, and refused with the reason
when:

- `package.json` is missing, not a demonstration package, or of a newer version;
- a listed path is absolute, contains `..` or otherwise leaves the package;
- a listed file is missing, is a symbolic link, or its size or SHA-256 differs
  from the manifest's;
- the demonstration does not load from it through the migrations, or the
  package holds another demonstration beside it;
- a reusable component it carries does not read through the migrations (for
  example, one written by a newer Resonant);
- its id is one of the application's own demonstrations (a package never
  replaces one), or it was imported before and replacing was not asked for.

Only the files the manifest lists are copied, into the user's demonstrations
folder (`demonstrations/<id>` in the user's data folder); a file the manifest
does not list is reported and not copied. Files the exporter left out are
reported too: a step that needs one fails until it is supplied at its path.

Demo Studio lists an imported demonstration with the application's own and says
"imported from a demonstration package" under its version. Its own reusable
components (`demos/components/` in its folder) are loaded with it, after the
bundled and the user's, and its uses resolve to them, for it alone
(`REUSABLE_COMPONENTS.md`). When it runs, its
paths resolve in its own folder first, then in Resonant's resources; the run
manifest's `definition.origin` is `imported`. Exporting an imported
demonstration again keeps what its package said about each file; files that were
the original author's own still need the new exporter's authorization.

## Limitations

- A package is a folder, not an archive.
- The help's topics a demonstration opens (`help` steps) are not packaged: they
  are part of every Resonant installation.
- A file a project names is found when the name resolves next to the project;
  a file named only inside a script's code is not found.
- An imported demonstration cannot take the id of one of the application's own;
  to share a changed version of a bundled demonstration, give it its own id.

## Verification

`tests/core/test_demo_package.cpp` (`DemoPackage.*`): Demonstration L exported
with its definition, project, synthetic datasets, notes and README, every file
with its SHA-256 and licence; Demonstration G checked, imported and loaded as the
same demonstration, refused under an id the application has; tampered files,
paths leaving the package, links, unlisted files and newer manifests; the user's
own measurement and a dataset not to be redistributed left out without the
authorization and included with it; an older profile packaged in the current
format. `tests/app/test_demo_packages.cpp` (`DemoPackagesTest.*`): Demo Studio
exports demonstration D, refuses to import it over the application's own, and
imports a shared copy that runs to completion from its package with its
numerical check.
