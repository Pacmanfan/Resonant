# Demonstrations

Demo Studio's demonstrations (REQ-CHAT-20261126-010, ADR-000215): each one
tells an engineering story with Resonant's real models, step by step, with
the application's own commands. Nothing here is a result: every number a
demonstration shows is calculated when it runs.

| Folder | Holds |
|---|---|
| `profiles/` | one profile per demonstration (`resonant.demo-profile`): story, audience, project, status, expected results, limits |
| `sequences/` | the steps (`resonant.demo-sequence`): application-level actions with parameters, expected state, time limit, failure behaviour, notes |
| `tours/` | tours (`resonant.demo-tour`): several demonstrations walked one after the other |
| `cameras/` | camera bookmarks every demonstration can use (`resonant.camera-bookmarks`): overview, front, side, top, isometric, close-up, field (`docs/demos/CAMERA_CHOREOGRAPHY.md`) |
| `components/` | reusable components (`resonant.demo-component`): camera sequences, visualization presets, presentation sequences, annotation sets, recording profiles, data displays, used by name with parameters (`docs/demos/REUSABLE_COMPONENTS.md`) |
| `audio/` | recorded voice-overs a step names (`demos/audio/<demo>/<step>.wav`); none yet |
| `presenter_notes/` | the presenter's own notes (what the audience hears is each step's `narration`) |
| `assets/` | each demonstration's kept assets in `assets/<id>/`: its preview, thumbnail and the result summary of a recorded run, with `assets.json` saying where each comes from (`docs/demos/DEMO_ASSETS.md`); data a demonstration uses stays with the example projects (see its README) |
| `screenshots/`, `reports/` | where to keep curated captures and write-ups (runs write theirs to the user's data folder) |
| `manifest.json` | every demonstration's project, dependencies, data and expected outputs |
| `coverage.json` | the coverage registry: each major capability, the demonstrations that show it and the steps that count as showing it (`docs/demos/DEMO_COVERAGE_SYSTEM.md`) |

Run one from **Tools > Demo Studio**, or unattended:

    resonant --run-demo demo-b-acoustic-focusing [--presenter] [--window-size 1920x1080] [--demo-output <folder>]

Narrated, as a video, or as a tour:

    resonant --run-demo demo-b-acoustic-focusing --demo-video --demo-output <folder>
    resonant --run-tour standard-tour --demo-video --demo-output <folder>

The standard every demonstration follows (narration, live walk-through, voice,
video, tours): `docs/demos/DEMO_STANDARD.md`.

Share one as a package (its files and an asset manifest with each file's origin,
provenance and licence) and import packages others made:

    resonant --export-demo demo-b-acoustic-focusing --demo-package-output <folder>
    resonant --import-demo <folder>

Formats: `docs/demos/DEMO_PROFILE_FORMAT.md` (profile format 2; older profiles
are read through a migration, `docs/demos/DEMO_VERSIONING.md`),
`docs/demos/DEMO_SEQUENCE_FORMAT.md`, `docs/demos/DEMO_PACKAGES.md`.
Catalog: `docs/demos/DEMO_CATALOG.md`, generated with the demonstrations' assets:

    resonant --run-demo <id> --demo-assets demos/assets [--demo-preview-step <step>]
    resonant --demo-catalog docs/demos/DEMO_CATALOG.md

The eight kinds of asset and their provenance: `docs/demos/DEMO_ASSETS.md`.
How the demonstrations are tested, and their benchmarks (`tools/demo/benchmark_demonstrations.py`):
`docs/demos/DEMO_REGRESSION_TESTING.md`.
