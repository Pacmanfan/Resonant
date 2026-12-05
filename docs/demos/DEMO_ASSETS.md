# Demonstration assets and the catalog

**Requirement:** RES-DEMO-010. **Decision:** ADR-000320. **Request:**
REQ-CHAT-20261128-055 (Prompt 29 step 23, Part XII). **Sources:**
`src/core/demo/Assets` (the asset record, the result summary, the inventory and
the catalog), `src/app/DemoAssetCapture` (the preview captured from a run),
`resonant --demo-assets`, `resonant --demo-catalog`. **Catalog:**
`DEMO_CATALOG.md` (generated). **Tests:** `tests/core/test_demo_assets.cpp`,
`tests/app/test_demo_assets.cpp`.

Every demonstration has assets of eight kinds. Each has a place and an origin
that can be named; nothing in a demonstration's asset folder is there without
an entry that says how it was made.

## The eight kinds

| Kind | Where it is | Where it comes from |
|---|---|---|
| Thumbnail | `demos/assets/<id>/thumbnail.png` (320 pixels wide) | derived: the preview, scaled |
| Preview image | `demos/assets/<id>/preview.png` (at most 960 pixels wide) | captured: the main window after a named step of a recorded run, without the narration and the callouts (as a `capture` step takes a screenshot) |
| Screenshots | the help's screenshots the profile names (`help/src/images/screenshots/`); the `capture` steps' images in each run folder | captured from the application: by the screenshot manifest (`help/screenshots/manifest.json`), or by the run that writes them, with their size in its run manifest |
| Camera sequences | the sequence's `camera` steps, the bookmarks they name (`demos/cameras/bookmarks.json`), the sequence's own bookmarks, camera components (`use` steps) | authored; every run records the camera's poses in its reproduction record (`CAMERA_CHOREOGRAPHY.md`) |
| Narration | each step's `narration` in the sequence; recorded voice-overs it names (`audio`) | authored, with the provenance of each statement (computed, idealized, synthetic, measured, explanatory); a recorded voice-over is supplied material; otherwise a synthesizer speaks it when one is installed, and each run manifest states which voice was used |
| Captions | each step's `caption` and its provenance; `narration.srt` written with a narrated video | authored; the subtitles are computed by the run on the video's clock (RES-DEMO-017) |
| Exported videos | never kept in the repository: `--demo-video` writes `<id>.mp4` into the run folder; a presentation package copies it with its manifests (`VIDEO_PRODUCTION_GUIDE.md`) | computed by the recorded run: the run manifest holds the video's check, the reproduction record and the diagnostics |
| Scientific result summary | `demos/assets/<id>/results.json` from the recorded run; every run writes its own `run-manifest.json` (and `results.md` in a presentation package) | computed: the verification results, the numbers the calculating steps recorded, the exports with their SHA-256 |

Videos stay out of the repository on purpose: they are large and made again
from a command. Demonstration packages (`DEMO_PACKAGES.md`) carry a
demonstration's definition and datasets with their own asset manifest; the
kept preview, thumbnail and summary are not part of a package.

## The asset record: `demos/assets/<id>/assets.json`

`resonant.demo-assets`, version 1 (`DEMO_VERSIONING.md`):

| Field | Meaning |
|---|---|
| `demonstration` | the profile id |
| `preview.step` | the step after which the preview was captured |
| `run` | the recorded run: `profile`, `profileVersion`, `sequence`, `sequenceVersion`, `applicationVersion`, `project` and `projectSha256` (the project open at the end), `startedUtc`, `finishedUtc`, `status`, `mode`, `window` (the captured window's size) |
| `command` | the command that makes the assets again |
| `files` | each kept file: `file` (a plain name in the folder), `kind`, `provenance` (captured, derived, computed, authored, supplied), `source` (how it was made, in words), `derivedFrom` (a derived file's original), `sha256`, `bytes`, `width` and `height` |

A record is refused when a file is not a plain name, a kind or provenance is
unknown, a file does not say how it was made, a derived file names no earlier
file, a SHA-256 is missing, a file is listed twice, or a captured or computed
file names no run. The folder is checked against its record: a file missing,
of another size or SHA-256, or present but not listed is reported.

The summary, `results.json` (`resonant.demo-results`, version 1), holds the
run's identity, a statement of its provenance, the profile's datasets with
their origin, each verification criterion's value, unit and verdict, the
numbers each calculating step recorded (its top-level numbers and lists of up
to sixteen numbers, with its caption's provenance, and its status or summary
text), the exported files with their SHA-256 and the screenshots it wrote. No
machine path is written: files are named by their plain names.

## Making them

    resonant --run-demo <id> --demo-assets demos/assets [--demo-preview-step <step>]

runs the demonstration unattended (as `--run-demo` always does: from a clean
application state, the narration shown, not spoken) and, when it completes,
writes `demos/assets/<id>/`. Without `--demo-preview-step` the step the
existing record names is used, else the last step. A failed or stopped run
writes nothing, and the command exits 1. Run it from the source tree under a
display (`xvfb-run -a -s "-screen 0 1600x1000x24"` on a machine without one).

Raise the demonstration's `profileVersion` when it changes; the catalog then
says that its preview was captured from an earlier version until the assets
are made again.

## The catalog

    resonant --demo-catalog docs/demos/DEMO_CATALOG.md

writes the catalog (no main window opens) and exits 1 when an asset record
does not match its folder. For every demonstration: its name, status, domain,
the preview image (the thumbnail, linked to the preview), its description and

- **scientific objective** (the profile's `objective`; a profile without one
  shows its problem, marked as such);
- **duration** (minutes, steps, the unattended time budget);
- **required capabilities** (the calculations its sequence runs, read from its
  steps as `checkDefinition` reads them; the declared physics; `requires`; the
  project and workspace);
- **preview image**;
- **visualization techniques** (read from its sequence's steps, as the
  coverage report reads them);
- **execution** (Demo Studio, presenter mode, the unattended and the video
  commands, the tours it is a stop of);
- **limitations** (the profile's limitations and what a partial one lacks);
- the problem, the calculation, the assumptions, the data and the checks;
- the **recorded run** (its date, versions, status, verification results and
  exports) and the **assets** of all eight kinds with their provenance;
- the steps.

Demo Studio shows the thumbnail with where it comes from above the selected
demonstration's description.

## Keeping it current

- A new demonstration: make its assets, then the catalog. The test
  `DemoAssets.EveryBundledDemonstrationHasAPreviewAThumbnailAndASummaryFromARecordedRun`
  fails for a runnable bundled demonstration without them.
- A changed profile or sequence: regenerate the catalog
  (`DemoAssets.TheBundledCatalogIsCurrent` fails otherwise); make the assets
  again when the picture or the results change.
- Never edit a kept file by hand: its SHA-256 no longer matches its record.

## Limitations

- The preview is one window grab after one step; the window is the size the
  demonstration's layout gives it, so some previews are taller than wide.
- The recorded run's numbers are those of the run named in the summary; a
  later change of a model is not reflected until the assets are made again
  (the date, application and profile versions say which run it was).
- The help's screenshots stay where the help keeps them; they are listed, not
  copied.
