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

## The demonstrations

Each one's objective, duration, steps, preview and limitations are in the
catalog, `docs/demos/DEMO_CATALOG.md`; its in-app help page is listed in the
Demo Studio help topic (`help/src/ui/demo-studio.md`).

| | Demonstration (`profiles/<id>.json`) | Document |
|---|---|---|
| A-H | the overview, acoustic focusing, passive focusing, mechanical resonance, RF antennas, inverse design, experimental correlation (partial: no antenna model to calibrate), Python automation | `docs/demos/DEMOS_A_TO_H_UPGRADE.md` |
| I | The Electric Bell (`demo-i-electric-bell`) | `docs/demos/ELECTRIC_BELL_DEMO.md` |
| J | The Energy-Focusing Metamaterial (`demo-j-energy-focusing-metamaterial`) | `docs/demos/ENERGY_FOCUSING_METAMATERIAL_DEMO.md` |
| K | Architected Matter (`demo-k-architected-matter`) | `docs/demos/ARCHITECTED_MATTER_DEMO.md` |
| L | From Experiment to Model (`demo-l-experiment-to-model`) | `docs/demos/EXPERIMENT_TO_MODEL_DEMO.md` |
| M | The Energy Ledger (`demo-m-energy-ledger`) | `docs/demos/ENERGY_LEDGER_DEMO.md` |
| N | The Resonant Pendulum (`demo-n-resonant-pendulum`) | `docs/demos/RESONANT_PENDULUM_DEMO.md` |
| O | The Resonant Energy Harvester (`demo-o-energy-harvester`) | `docs/demos/ENERGY_HARVESTER_DEMO.md` |
| P | The Adaptive Resonator (`demo-p-adaptive-resonator`) | `docs/physics/ARS_1_REFERENCE_STUDY.md` (the study it shows) |
| Q | Matter That Reconfigures (`demo-q-matter-that-reconfigures`) | `docs/programmable/PWS_1_REFERENCE_STUDY.md` |
| R | Computing With Waves (`demo-r-computing-with-waves`) | `docs/computing/DEMO_R.md` |
| S | A Material That Changes Its Mind (`demo-s-material-that-changes-its-mind`) | `docs/fpcm/DEMO_S.md` |
| T | The Programmable Physical Computer (`demo-t-programmable-physical-computer`) | `docs/computing/DEMO_T.md` |
| U | A Cooperative Physical Network (`demo-u-cooperative-physical-network`) | `docs/distributed/DEMO_U.md` |
| V | The Living Wave Engine (`demo-v-living-wave-engine`) | `docs/demos/LIVING_WAVE_ENGINE.md` |
| W | The Vibrational Matter Fabricator (`demo-w-vibrational-matter-fabricator`) | `docs/demos/VIBRATIONAL_MATTER_FABRICATOR_DEMO.md` |
| Optics A | Refractive Typography (`demo-optics-a-refractive-typography`) | `docs/optics/WORKSPACE_AND_DEMONSTRATIONS.md` |
| Optics B | Grayscale Image Caustics (`demo-optics-b-grayscale-caustics`) | `docs/optics/WORKSPACE_AND_DEMONSTRATIONS.md` |
| Optics C | Reflective Caustic Sculpture (`demo-optics-c-reflective-caustics`) | `docs/optics/WORKSPACE_AND_DEMONSTRATIONS.md` |
| Optics D | Angularly Multiplexed Images (`demo-optics-d-angular-multiplexing`) | `docs/optics/WORKSPACE_AND_DEMONSTRATIONS.md` |
| Optics E | Chromatic and Multispectral Caustics (`demo-optics-e-chromatic-caustics`) | `docs/optics/WORKSPACE_AND_DEMONSTRATIONS.md` |
| Optics F | Multiple Focal Points and Illumination Patterns (`demo-optics-f-focal-patterns`) | `docs/optics/WORKSPACE_AND_DEMONSTRATIONS.md` |
| Optics G | Three-Dimensional Caustic Formation (`demo-optics-g-volumetric-caustics`) | `docs/optics/WORKSPACE_AND_DEMONSTRATIONS.md` |
| Optics H | Precision Beam Shaping (`demo-optics-h-beam-shaping`) | `docs/optics/WORKSPACE_AND_DEMONSTRATIONS.md` |
| Optics | Sculpting Light: Eight Optical Experiments (`demo-optics-flagship`), the flagship presentation | `docs/optics/WORKSPACE_AND_DEMONSTRATIONS.md` |

## Running them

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
