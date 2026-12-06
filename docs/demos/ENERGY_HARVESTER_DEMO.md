# The Resonant Energy Harvester demonstration

*From incident sound to useful electrical power, every part accounted for.*

Demonstration O of Demo Studio (`demo-o-energy-harvester`), its example project
(`examples/conversion/energy-harvester.resonant`) and the steps behind it.
- **Requirements:** `docs/requirements/energy_harvester.md` (RES-REH-045; the
  workspace RES-REH-038, the study RES-REH-043, -044).
- **Decision:** ADR-000276.
- **Request:** REQ-CHAT-20261128-121.
- **The physics:** `docs/physics/ENERGY_HARVESTER.md`.
- **The study:** `docs/physics/REH_1_REFERENCE_STUDY.md`.

The demonstration is **simulation-based**. Every number on the screen is
calculated by the application in the run. No number is written into a caption
or the narration: they say what is shown and where it comes from, and the
workspace shows the numbers. Nothing is measured, and the device is reported as
unvalidated against experiment.

## Start it

- **In the application:** Demo Studio > *O. The Resonant Energy Harvester*.
- **From the command line:** `resonant --run-demo demo-o-energy-harvester` runs
  it unattended. Add `--demo-output <folder>`; `--demo-video` records it
  (`DEMO_STANDARD.md`).
- **By hand:** open the example and the **Energy Harvester** panel. The project
  holds four devices:
  - REH-1;
  - its cantilever flush in the wall (`reh-1-face`);
  - the same cantilever closing a quarter-wave channel (`reh-1-channel`);
  - REH-1 with a graded substrate (`reh-1-graded`).

## What it shows

| Scene | Shown | From |
|---|---|---|
| 1. The energy source | the incident level, intensity and wavelength, the available power of a compact aperture | `describeHarvester` (section 2) |
| 2. The conventional resonator | the coupled device's power peaks and natural frequencies; the pressure, particle velocity and intensity in front of the wall; in the viewport, side-on, the pressure in front of the wall and the cutaway behind it (the solid wall, neck, cavity and cantilever hidden) | `harvesterFrequencyResponse`, `harvesterScene` in the engineering style |
| 3. Engineered propagation | the pressure, its concentration and the power passed on along the quarter-wave channel, the channel's cutaway and its pressure in the viewport; the channel, the resonator and the bare face compared, each gain factored | `structureStations`, `compareHarvesterDesigns` |
| 4. Architected matter | the graded substrate's sublayers, close on the cantilever's section in the viewport; their moduli through the thickness, strain and stress in the material-science style; the comparison with the homogeneous substrate | `HarvesterMaterials`, the scene, the comparison |
| 5. Mechanical resonance | the coupled natural frequencies; the beam's mode shape and its deflection in the cinematic style; in the viewport its displacement as arrows, magnified by the factor the panel states, at the instant it is largest | `harvesterNaturalFrequencies`, the scene |
| 6. Electromechanical conversion | every domain's value at a quarter period of the steady state | `harvesterInstant` |
| 7. The electrical load | the load's power against the resistor, the refined optimum and its validity | `harvesterLoadSweep` |
| 8. Follow the energy | the chain's stages and joins with their balances; the conservation diagnostics | the steady state's chain, `harvesterDiagnostics` |
| 9. Optimization | the baseline kept as a revision; the template problem; the engine's run; the best candidate applied; the comparison with the baseline | the Optimization panel, `compareHarvesterDesigns` |
| 10. Conclusion | the reference study (report, CSV and JSON in the run folder); the status against experiment | `runHarvesterStudy`, `harvesterValidationStatus` |

A step fails when:
- its result is not verified (a steady state's chain);
- a conservation check fails;
- a device or a revision is missing;
- the scene or the comparison does not run.

## Steps for authors

The workspace is driven by two actions:
- **`show`** with `panel: energy-harvester`: `device`, `section` (a title or a
  part of one), `style`, `phase` (degrees); `keepRevision` (a label) keeps the
  device as a revision, and `optimizationTemplate: true` adds the problem
  `harvester-load-and-tuning` to the Optimization panel, and `dataset` draws
  a dataset of the computed scene in the viewport. These calculate nothing,
  so they are not `run` steps.
- **`run`** with `what`:

| `what` | Parameters | Does |
|---|---|---|
| `harvester.analysis` | `device`, `analysis` (harmonic, frequency-response, band, transient, load-sweep, natural-frequencies), `frequencyHz`, `startHz`, `endHz`, `points` | runs it in section 5 and shows section 6 |
| `harvester.scene` | `device`, `style`, `show` (a dataset id or a list of them) | computes the scene and the instant; draws each dataset of `show` in the viewport (Show in Viewport) |
| `harvester.compare` | `device`, `designs` (ids of devices or revisions) | the comparison of section 9 |
| `harvester.check` | `device` | the conservation diagnostics of section 8 |
| `harvester.study` | `device` or `revision`, the study's options | runs the reference study and writes its files into the run folder |

The step's result names the device, its revision, the fidelity and the
settings.

A narrated step's line plays while the step runs, and the unnarrated steps after
it run once the line has ended. So a scene's camera cut, and the steps that hide
the solids in front of it, come before its narrated `harvester.scene` step, and
nothing changes the view between that step and the scene's capture
(`DemoCamera.DemonstrationOSetsEachScenesViewBeforeItsLine`, RES-REH-045).

## Limitations

- **The design.** REH-1 is illustrative, with handbook constants.
- **The models.** The incident wave is prescribed and the models are
  reduced-order: the lumped collector, the cantilever's first mode, linear
  piezoelectricity.
- **The structures.** The channel is a plane-wave two-port, and the graded
  substrate is homogenized by sublayers.
- **The optimization.** It runs under the same reduced-order model, which is
  also where it stays valid.
