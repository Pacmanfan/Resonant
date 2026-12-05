# WORK-000211: Visualization choreography: layer transitions, ensembles, synchronized views, spotlights and comparisons

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-part-v-visualization-choreogra-req-chat-20261128-038.md
**Requirements:** RES-DEMO-026
**Decision:** ADR-000308
**Evidence:** VER-000212

## Scope

Prompt 29 step 6 (PART V, visualization choreography, integrated with Milestone 28): a demonstration
changes the visualization workspace's configuration while it runs.

Audit of the request's items against master (Milestone 28's workspace and `layers` action,
RES-VIS-084..086; REQ-CHAT-20261128-036/037):

- 5.1 layer sequencing. Existed as instant changes through `layers`: adding (`add`), removing
  (`remove`), hiding (`visible`), opacity, colour maps, thresholds, vector and particle density,
  volume settings (`update`), the rendering technique (`technique`), presets. Added: the same
  changes over time (`animate`: continuous settings interpolated and eased, discrete ones switched at
  the end, fades of visibility), never changing a layer's data.
- 5.2 multitechnique demonstrations. Existed: the layer stack draws any combination of colour maps
  (density maps), contours, volumes (clouds), isosurfaces, glyphs (vector fields), streamlines, LIC,
  particles, tensor glyphs and geometry; wavefronts, deformation and energy flow as datasets and
  derivations; presets. Added: `ensemble`, a coordinated combination checked and added together or
  not at all.
- 5.3 synchronized views. Existed: one scene time that every layer follows (`layers time`), probes,
  linked state. Added: `sync`, which sets the time and checks every visible view's frame and data
  source, with readouts; it fails when they disagree.
- 5.4 scientific focus. Existed: separate layers per field (E, H), principal tensor derivations, mode
  shapes, camera focus on field features (RES-DEMO-024), highlight and box annotations
  (RES-DEMO-025). Added: `spotlight` (the phenomenon's layers kept, the others dimmed or faded out,
  animated; switched off again).
- 5.5 visual comparison sequences. Existed: saved states and `transition` (layers at once, camera
  eased), difference datasets. Added: `compare`, from one saved state to another as a dissolve, a
  wipe or a cut, with their names.

## Implementation

- `src/core/demo/VisualizationChoreography.{h,cpp}` (new): `planLayerTween` and `LayerTween::at`,
  `spotlightTargets`, `frameAtOrBefore`, `synchronize` (`SyncReport`), `validateChoreography`,
  `isChoreography`.
- `src/core/demo/Demo.cpp`: the choreography's operations are checked with the sequence;
  `src/core/demo/RunState.cpp`: an animate, spotlight or comparison that takes time waits.
- `src/app/LayerAnimator.{h,cpp}` (new): plays layer transitions through the workspace's
  `updateLayer`, on the wall clock or frame by frame.
- `src/app/DemoController.{h,cpp}`: `beginLayers` (animate, spotlight with its saved stack, sync with
  readouts, compare through the transition overlay, ensemble), `showLayersAgain` for Back, frame
  locks, stops and the frame estimate.
- `src/app/TransitionOverlay.{h,cpp}`: the wipe and the names of compared states.

## Tests

- `tests/core/test_visualization_choreography.cpp` (new, `VisualizationChoreography.*`, 4 cases):
  a transition's interpolated and switched settings, its ends exact, visibility fades, refusals of
  another dataset or quantity; a spotlight's targets; the views' frames, ranges and sources; the
  operations' checks, also through a sequence.
- `tests/app/test_visualization_choreography.cpp` (new, `VisualizationChoreographyTest.*`, 2 cases):
  on a field calculated in the run, an ensemble, a fade checked frame by frame, an instant change, a
  spotlight and its restoration, a wipe between two saved states frame by frame ending in the second
  state, a sync with a readout; refusals (an ensemble with a layer that cannot draw its data adds
  nothing, an animation of another dataset, views that do not show the named source, a comparison
  of unknown states, a spotlight off without one).

**Test-Run:** 20261204T000900-3432392

The t2 run: PASS, every group (core/unit 1778 cases in four shards with `VisualizationChoreography.*`;
app/gui 241 with `VisualizationChoreographyTest.*`, `VisualizationDemo.*` and
`PresentationTimelineTest.*`; app/gui-demos 18; audits, layering).

## Regression impact and documentation

- The workspace's own `layers` operations are unchanged; only the five new operations are handled by
  the engine. Every intermediate layer passes the layer stack's checks.
- Documentation: `docs/requirements/automation.md` (RES-DEMO-026), ADR-000308,
  `docs/demos/VISUALIZATION_CHOREOGRAPHY.md` (new), `docs/visualization/DEMOS.md`,
  `docs/demos/DEMO_SEQUENCE_FORMAT.md`, `docs/demos/DEMO_SYSTEM_ARCHITECTURE.md`,
  `docs/demos/DEMO_STUDIO_GAP_REPORT.md`, `docs/demos/PRESENTATION_SEQUENCES.md`,
  `help/src/ui/visualization-workspace.md`, `IMPLEMENTATION_STATUS.md`, `docs/README.md`,
  `DECISIONS.md`, `docs/decisions/decisions.txt`, `docs/requirements/requirements.txt`.
- Limitations (documented): `sync` covers the workspace's layers and probes, not the analysis,
  accounting or laboratory plots or the presentation controllers' own clocks; colour maps and
  techniques switch (or are carried by a picture dissolve), never morph; a comparison blends window
  pictures.

## Traceability

REQ-CHAT-20261128-038 -> RES-DEMO-026 -> WORK-000211 -> evidence (pending)

## Transitions

- 2026-12-04T05:08:37.136849+00:00 created in active by agent-dev-20261203223232-e586e6
- 2026-12-04T05:26:06.264710+00:00 active -> completed by agent-dev-20261203223232-e586e6
