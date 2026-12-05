# ADR-000320: Demonstration assets kept with a provenance record, and a generated catalog

**Status:** ACCEPTED
**Date:** 2026-12-04
**Request:** REQ-CHAT-20261128-055 (Prompt 29 step 23, Part XII: demonstration assets and documentation)
**Requirements:** RES-DEMO-010 (`docs/requirements/automation.md`)
**Builds on:** ADR-000215 (Demo Studio), ADR-000280 (video export), ADR-000297 (the demonstration
definition), ADR-000310 (versioned demonstration formats and packages), ADR-000317 (coverage)

## Context

The request asks for an organized structure of demonstration assets -
thumbnails, preview images, screenshots, camera sequences, narration, captions,
exported videos and scientific result summaries - each with identifiable
provenance, and a catalog giving every demonstration's name, scientific
objective, duration, required capabilities, preview image, visualization
techniques, execution instructions and limitations.

Most of these already existed, in different places: narration, captions and
camera steps in the sequences; the help's screenshots captured by the
screenshot manifest; videos, subtitles, thumbnails and result write-ups in run
folders and presentation packages. `demos/assets`, `demos/screenshots` and
`demos/reports` held only READMEs. No demonstration had a preview image, and
`docs/demos/DEMO_CATALOG.md` was written by hand, with numbers nobody could
trace to a run.

## Decision

1. **Keep only what cannot be made from the demonstration's own files.** A
   demonstration's preview, thumbnail and result summary are kept in
   `demos/assets/<id>/`; everything else stays where it is authored or
   written, and is listed, not copied. Videos are never kept in the repository.
2. **A record for every kept file.** `demos/assets/<id>/assets.json`
   (`resonant.demo-assets`, version 1, in the format registry of ADR-000310)
   lists each file with its kind, provenance (captured, derived, computed,
   authored, supplied), how it was made, its size and SHA-256, the recorded run
   (versions, project SHA-256, times) and the command that makes it again. A
   file in the folder without an entry, or one whose SHA-256 differs, is a
   problem.
3. **Captured from a real run.** `resonant --run-demo <id> --demo-assets
   demos/assets` grabs the window after a named step, as a `capture` step does,
   and writes the files only when the run completes. The summary
   (`resonant.demo-results`) is made from the run manifest; it names no machine
   path.
4. **A generated, checked catalog.** `src/core/demo/Assets` builds the
   inventory of the eight kinds for each demonstration and the catalog from the
   profiles, the sequences (calculations as `checkDefinition` reads them,
   visualization techniques as the coverage report reads them) and the asset
   records. `resonant --demo-catalog` writes `docs/demos/DEMO_CATALOG.md`; a core
   test regenerates it and fails when it differs, when a record does not match
   its folder, or when a runnable bundled demonstration has no preview.
5. **Demo Studio** shows the kept thumbnail and where it comes from.

## Consequences

- A new demonstration needs its assets made and the catalog regenerated before
  the core suite passes; a changed profile needs the catalog regenerated.
- The catalog's numbers are a recorded run's, with its date and versions; the
  hand-written "measured in a run" lines are replaced by them.
- About 7 MB of PNG files for twenty demonstrations (each window as its layout sizes it); re-capturing changes them.
- The preview shows the window as the demonstration's layout sizes it.
