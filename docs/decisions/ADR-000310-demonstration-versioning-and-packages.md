# ADR-000310: Demonstration versioning with a migration chain, and demonstration packages as checked folders

**Status:** ACCEPTED
**Date:** 2026-12-04
**Request:** REQ-CHAT-20261128-046 (Prompt 29, step 14: 9.4 versioning, 9.5 import and export)
**Requirements:** RES-DEMO-030 (`docs/requirements/automation.md`)
**Builds on:** ADR-000215 (Demo Studio), ADR-000280 (the presentation package),
ADR-000296 (one owner of the engine), ADR-000297 (the demonstration definition)

## Context

The demonstration formats were version 1, strictly: a file of another version
was refused and there was no migration (`docs/demos/DEMO_STUDIO_GAP_REPORT.md`).
Fields were added to version 1 as optional ones, which works only for additions.
A profile named its datasets as free texts (`"examples/x.s2p (SYNTHETIC)"`), so a
program could not tell a dataset's origin or the terms it may be passed on under.
A demonstration could not leave the installation it was written in: the
presentation package (ADR-000280) carries a recording, not the demonstration.

The request asks for versioned profiles, compatibility with older ones, migration
procedures, and packages that carry a demonstration's definition, configuration,
geometry, material references, datasets, visualization presets, camera paths,
narration, documentation and an asset manifest, respecting licensing and
provenance and never including the user's private data without authorization.

## Decision

1. **One registry of formats, one migration chain.** `src/core/demo/Versioning`
   lists every demonstration format with its current version, the oldest it
   reads and its history. `migrateDocument` brings a document to the current
   version one step at a time; each step is a function from version n to n + 1
   that keeps the keys' order. Profile, sequence, tour and package readers go
   through it, so an older file is read as the current one and a newer one is
   refused with "written by a newer Resonant". Migration happens in memory;
   files change only through `resonant --migrate-demo`, which writes the
   migrated text with the original's indentation and escaping.
2. **Profile format version 2** is the first real change: `profileVersion` (the
   demonstration's own revision) and `datasets` (file or description, origin,
   source, licence, redistributable) in place of the texts of `data`. The
   migration reads a trailing "(SYNTHETIC)", "(measured)", "(computed)" or
   "(supplied)" as the origin and leaves "unstated" with a warning for the
   author otherwise. The bundled profiles were migrated with the tool; Demo R's
   two recorded full-wave runs were then stated as computed. Demonstration G's
   version 1 profile is kept in `tests/data/demos/` as the compatibility fixture.
3. **A package is a folder with an asset manifest.** `src/core/demo/Package`
   plans a package from a loaded demonstration (the profile and sequence written
   in the current format; every file the profile, its steps and its projects
   name; the camera bookmarks its camera steps name), then writes it. Paths keep
   the resource layout, so the definition needs no rewriting; a file from
   outside the resources goes under `user/` and the references to it are
   rewritten. `package.json` lists every file with role, origin, provenance,
   licence, size and SHA-256. No archive format is added: Resonant has no
   archive library, and a folder is what the presentation package already is.
4. **Licensing and provenance by origin.** Files from the resources are passed
   on under Resonant's licence (the MIT License when this was decided; the GNU
   LGPL, version 3, since 2026-12-07, REQ-CHAT-20261207-001). The user's own files and datasets marked
   not redistributable need an explicit authorization (who, on which terms),
   which is recorded; without it they are listed under `excluded` by package
   path, role and reason, never by their location on the machine.
5. **Import is check, copy what is listed, load.** A package is refused when a
   listed path leaves it, a file is a link, missing or changed, or the
   demonstration does not load alone. Only listed files are copied into
   `<user data>/demonstrations/<id>`; DemoController adds those folders to the
   library (origin imported) and resolves an imported demonstration's paths in
   its folder first, then in the resources. A package never takes the id of one
   of the application's own demonstrations.

## Consequences

- A format change now has a procedure (`docs/demos/DEMO_VERSIONING.md`): raise
  the version, add the step, write the history, keep a fixture, migrate the
  bundled files with the tool.
- Profiles written by other tracks in version 1 keep loading; Demo Studio shows
  them as migrated, with what to check.
- `DemoProfile::data` is gone; `datasets` replaces it in code as in files.
- The package is not an archive; users compress the folder themselves.
- Re-exporting an imported demonstration keeps what its package said about each
  file; the original exporter's own files still need the new exporter's
  authorization.
