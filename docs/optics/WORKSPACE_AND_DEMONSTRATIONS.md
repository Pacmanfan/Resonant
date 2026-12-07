# The Optical Engineering workspace and the Sculpting Light demonstrations

Phase 5 of Sculpting Light (REQ-CHAT-20261206-007): the application's workspace for the optical
engine, and Demo Studio's eight demonstrations Optics A–H. Requirements: RES-COPT-033 (the
workspace) and RES-COPT-008 (the demonstrations). Architecture:
`docs/architecture/COMPUTATIONAL_OPTICS_ARCHITECTURE.md` §5. The user's page is the help topic
`ui.optical-engineering`; the concepts are in `concepts.computational-optics`.

## Layers

```text
OpticsPanel (app, forms/OpticsPanel.ui)      tabs, buttons, job polling, heat map / picture
    |
OpticsController (app)                       asks OpticsService; puts a view's layers into the viewport
    |
OpticsService (services/OpticsServices.cpp)  scenes, evaluate, start, result, export, view
    |
coupling/OpticsOperations                    the one funnel to the engine (src/core/optics)
coupling/OpticsVisualization                 the six views of a kept run, as visualization datasets
```

The panel computes no optics. Every number it shows is in a service answer: a result's report, its
analysis, or a view's quantities. Every change to a kept scene is one undoable step of the project
(`setScene`, `setScenePart`, `deleteScene`), validated by the engine first.

## The workspace

**Panels > Optical Engineering** is a dock, tabified with the field-programmable materials panel.
The scene combo at the top selects which kept scene the tabs work on.

| Tab | What it does | Service calls |
|---|---|---|
| Configuration | keeps one of the eight configurations under a name; restores it; deletes a scene | `setScene` (`example`), `deleteScene` |
| Scene | the document's members as the engine's JSON, edited and applied one at a time; the optical materials | `scene`, `setScenePart`, `catalog` |
| Target | a distribution from text, an image, an SVG file, a geometric pattern or a grid of spots, with gamma, floor, background, blur and inversion; the named targets, conditions and spatial targets | `setScenePart` (`distribution`, `selected`, `targets`, `conditions`, `parts`) |
| Design | the design's parameters by name (element size and thickness, material, source kind, power, wavelength and angle, target distance, tilt and size, fidelity, rays, nodes, target cells, iterations, corrections) | `setScene` with the edited document |
| Solver | design, forward validation, analysis and sensitivity as jobs with progress, phase and cancel; convergence per iteration; the latest metrics | `start`, `JobManager`, `result` |
| View | the six views in the viewport, a heat map or picture beside them, the view's quantities and notes; export | `view`, `exportResult` |

### Restoring a configuration

A scene kept from an example remembers its origin (`origin`, the example's id). When an edited
document is kept under a name the project already keeps, the service keeps that origin
(`OpticsService::setScene`). **Restore** can therefore keep the example's original document again
after any number of edits, as one undoable step.

A scene kept from an example finds the example's files (a picture, a drawing) in this
installation's `examples/optics` when the folder it was kept with does not exist or is not named:
a project kept on another machine, or the bundled example project, still runs.

### The example project

`examples/optics/sculpting-light.resonant` keeps the eight configurations as the scenes
"Sculpting Light A" to "Sculpting Light H", each with the target its demonstration uses (B the
portrait, C the word, F the focal points, H the uniform rectangle). Opening it gives the workspace
a scene to run at once.

### Jobs and results

A run is started with `OpticsService::start` and polled every 150 ms. When it ends, its last result
becomes the panel's current result. A design's result is also kept as the current design:

- **Forward validation** traces the design's designed scene. For a multi-condition design, it
  traces the scene of the chosen condition.
- **Analysis** and **Sensitivity** read the current design, so they still work after a forward
  validation has replaced the current result.

Before any design, forward validation traces the scene as it is: that is the "before" of each
demonstration.

The convergence plot shows the design report's score, correlation and efficiency per corrected
iteration, with the best iteration marked. Without corrections it shows the transport solver's
error per iteration. The metrics list collects every number of the report, the analysis and the
sensitivity (to a depth of five, at most 240). An array of objects with an `id` is listed by id,
for example `conditions.middle.metrics.ncc`.

### The six views

`coupling/OpticsVisualization` builds each view from the run's own scene, trace and design. The
controller adds its layers to the viewport and frames its bounds.

| View | In the viewport | Beside it |
|---|---|---|
| engineering | the layout to scale, the targets coloured by irradiance | the ledger |
| rays | a sample of the traced rays, by wavelength or power | — |
| surface | the designed heights, exaggerated by a stated factor | sag, exaggeration |
| irradiance | the targets' irradiance | a heat map in the target's frame (mm) |
| volume | the energy density in the run's volumes | peak density and energy |
| presentation | — | the tone-mapped picture (a display, not a measurement) |

How the views are drawn:

- **The irradiance view** faces its target from the side the light arrives from (`cameraFrom`, the
  target's normal), with the target's up as the screen's up. A word designed on the target
  therefore reads as designed, not mirrored.
- **The other views** (engineering, rays, volume, presentation) look at the scene obliquely from
  the same side: 60° off the first target's normal and turned 30° aside, on the side that keeps
  the target's up towards the top of the picture. The element, the light and the screen are all in
  sight, and what forms on the screen reads as designed there too (REQ-CHAT-20261206-009). The
  surface view keeps the general oblique view of the element.
- **The volume view** is framed on the volumes, not the whole layout. Its colour scale ends at the
  99th percentile of the lit voxels' energy density, which the view's notes state. Where the
  light concentrates is drawn bright; a scale ending at the single densest voxel left the rest a
  faint haze (REQ-CHAT-20261206-009).
- **Narrow viewports.** In a viewport narrower than it is tall, the eye moves back until the target
  fits across as well.
- **The heat map's cells.** The heat map is cell-centred: each value holds over its whole cell
  (`Interpolation::Nearest`), so the map is drawn everywhere on the target.
- **Which trace is shown.** A design is shown at its final trace, or at its initial trace on
  request. A multi-condition design is shown under one condition, and a chromatic study at a
  case. The summary says what it shows by id: `shows` holds `case`, `condition` and `variant`.

The same views travel through the automation interface as `GetOpticsView`
(`docs/optics/API_AND_AUTOMATION.md`).

## Demo Studio

### Run kinds

Five run kinds drive the workspace's own buttons (`OpticsPanel::runDemoStep`). Each is dispatched
by `DemoController`, which waits for the panel's `runFinished`.

| Run | Parameters | Does |
|---|---|---|
| `optics.scene` | `example`, `name`, `selected`, `parameters`, `part` + `value` | keeps a configuration, selects a target, sets parameters or a member |
| `optics.design` | `scene`, `fidelity` | an inverse design as a job |
| `optics.forward` | `of`: `scene` (before) or the design (default) | a forward validation as a job |
| `optics.analysis` | `operation` (`analysis`, `sensitivity`), `parameter`, `values` | an analysis of the current design |
| `optics.view` | `view`, `case`, `condition`, `variant`, `exposure`, `exaggeration`, `scene` | shows a view; with `scene`, of that scene's latest design in this session (refused when it has none) |

Each run kind also accepts an optional `tab`: the panel shows that tab while the step runs.

What a step leaves to check (`stepOutcome`):

- the scene's name, origin and parameters;
- the result's id, its design's id, the operation and the metrics;
- the view's quantities and datasets, and its picture's size.

A profile's `verification` entries point into it, for example
`/metrics/improvement.ncc/1`. The capability `computational-optics` in
`demos/coverage.json` counts these run kinds as evidence.

### The eight demonstrations

Each one is defined in three places:

- a profile in `demos/profiles/`, with format version 2;
- a sequence in `demos/sequences/`;
- presenter notes in `demos/presenter_notes/`.

Each one keeps its preview, thumbnail and result summary in `demos/assets/<id>/`. All of them run
at preview fidelity, so they finish in seconds.

Every demonstration follows the same pattern:

1. It opens `examples/optics/sculpting-light.resonant` and keeps its configuration again from
   the example as "Sculpting Light X", so a scene edited before the run does not change it.
2. It shows the scene, the target and the parameters.
3. Most of them then trace the scene before any design.
4. It designs, then shows the views.
5. It validates the design by tracing it again.
6. Most of them analyse the design, and all of them end with the presentation.

| Demonstration | Steps | Checks (step `design`) |
|---|---|---|
| Optics A. Refractive Typography | 19 | correlation with the word ≥ 0.8; the flat plate's ≤ 0.5 |
| Optics B. Grayscale Image Caustics | 18 | correlation with the portrait ≥ 0.8; structural similarity ≥ 0.3 |
| Optics C. Reflective Caustic Sculpture | 19 | correlation of the reflected picture with the word ≥ 0.8 |
| Optics D. Angularly Multiplexed Images | 16 | correlation under the middle position ≥ 0.6, under the earlier and later ≥ 0.4 |
| Optics E. Chromatic and Multispectral Caustics | 17 | correlation at the design wavelength ≥ 0.8, in white light ≥ 0.7; lateral colour in fused silica ≤ 2 mm, in polycarbonate ≥ 2 mm |
| Optics F. Multiple Focal Points and Illumination Patterns | 18 | correlation with the spots ≥ 0.8; share of the light in the spots ≥ 0.2 |
| Optics G. Three-Dimensional Caustic Formation | 16 | middle focus: ≥ 0.6 of its share near it, concentration 10–1000; nearer plane's correlation ≥ 0.6 |
| Optics H. Precision Beam Shaping | 18 | correlation with the rectangle ≥ 0.9, the unmodified beam's ≤ 0.8; uniformity ≥ 0.9 (before ≤ 0.5); efficiency ≥ 0.8 |

### The flagship presentation

`demo-optics-flagship`, "Sculpting Light: Eight Optical Experiments" (REQ-CHAT-20261206-009,
RES-COPT-035), presents the eight in one sequence of 60 steps, for an audience:

1. **Opening.** Configuration A is kept and designed. The engineering view fades in and turns
   slowly, then the word on the screen appears under the title card "SCULPTING LIGHT", "Eight
   Computational Optics Experiments".
2. **The eight experiments** in turn. Each is headed by its number and name, and each view is
   labelled as a forward simulation or an inverse design. Every design's irradiance is shown
   beside the target it was made for.
3. **Closing.** A montage of the eight designs, each shown again with `optics.view` and
   `scene`, with a few words each and dissolves. Then the title card "RESONANT", "Engineering the Geometry
   of Light", with the note that every result shown is a simulation of an idealized scene.

The titles and labels are annotations over the computed views (RES-DEMO-025, the `title` kind).
No word or picture is drawn onto a screen. The profile checks the eight designs with the criteria
above (22 checks, at the steps `a-design` and `e2-design` to `e8-design`).

The session keeps each kept scene's latest design in full, beside the latest six runs. Without
that, the montage could not show the first designs again after the later ones.

The video is recorded with `tools/demo/record_videos.py --only demo-optics-flagship`
(`docs/demos/DEMO_VIDEOS.md`).

Each demonstration can be run again, because each run keeps its configuration again from the
example. It can be restored, through **Restore** or `optics.scene`, and it runs on its own.

On this machine, one run of each takes 4 to 10 s; E takes about 23 s, because it traces the
spectrum.

The previews are kept from these steps:

| Demonstration | Preview step | The view shown |
|---|---|---|
| A, B, C, D, F, H | an irradiance view | the word, portrait or pattern, read from the light's side |
| E | `view-2-presentation` | the presentation in white light |
| G | `view-1-volume` | the energy in the volume |

Sculpting Light A is an optional stop of the standard tour.

To run one, and to keep its assets again:

```bash
resonant --run-demo demo-optics-a-refractive-typography --demo-output <folder>
resonant --run-demo demo-optics-a-refractive-typography --demo-assets demos/assets --demo-preview-step view-4-irradiance
```

## Limits

- **Fidelity.** The demonstrations run at preview fidelity, so their numbers are coarser than a
  standard or high run of the same scene. The ranges they check hold at preview fidelity.
- **Volumetric view.** It shows the energy density as a volume rendering. At preview fidelity, the
  concentration is visible but faint.
- **The presentation.** It is a tone-mapped display of the computed irradiance (exposure, a soft
  shoulder, bloom). It is not a photograph, and the application says so with it.
- **Long runs.** A design that runs for minutes (high fidelity, or E at standard) is better run as
  a job from the Solver tab than from a demonstration.

## Verification

- `tests/core/test_optics_visualization.cpp`:
  - `OpticsVisualization.*` checks the six views against the run's own numbers: the heat map's
    power, the camera facing the target and the cell-centred map, the cases, conditions,
    variants and spatial parts;
  - `OpticsService.ASceneReplacedByAnEditedDocumentKeepsItsOrigin` checks restoring;
  - `OpticsService.ASceneKeptFromAnExampleFindsItsFilesInThisInstallation` checks a scene kept
    with another machine's folder, or none.
- `tests/app/test_optics_panel.cpp` (`OpticsPanelTest.*`, under a virtual display) checks:
  - the example project's eight scenes, and configurations kept, edited and restored as undoable
    steps;
  - a design job, and every view showing its result, with a drawn heat map;
  - a multi-condition design's conditions;
  - a cancelled run.
- `DemoStudioTest.*` (the `gui-demos` group) runs every bundled demonstration end to end,
  including Optics A–H, with their checks.
- `python/tests/test_optics_api.py` checks the views through `GetOpticsView` and the MCP tool's
  level.
