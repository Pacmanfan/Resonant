# Visualization choreography

**Requirement:** RES-DEMO-026. **Decision:** ADR-000308. **Request:**
REQ-CHAT-20261128-038 (Prompt 29 step 6, integrated with Milestone 28's
visualization). **Sources:** `src/core/demo/VisualizationChoreography`
(layer transitions, spotlights, the views' check, the operations' checks),
`src/app/LayerAnimator` (playing them), `DemoController` (the `layers`
step), `TransitionOverlay` (comparisons). **Tests:**
`tests/core/test_visualization_choreography.cpp`,
`tests/app/test_visualization_choreography.cpp`.

A demonstration drives the visualization workspace (`docs/visualization/DEMOS.md`)
with the `layers` step. The workspace's own operations change it at once: `import`,
`add`, `update`, `technique`, `visible`, `move`, `remove`, `clear`, `preset`,
`time`, `probe`, `save-state`, `restore-state`, `transition` and `screenshot`.
Five operations choreograph it over time. They change how data are shown,
never the data.

## `animate`: a layer's display over time

`{"op": "animate", "layer": "pressure", "set": {"opacity": 0.3, "scale": {"maximum": 40}}, "seconds": 2, "easing": "smooth"}`

`set` takes the fields of a `resonant.vis-layers` layer. A nested object
(such as `scale`) keeps whatever it does not name. The target is checked by
the layer stack, like `update`.

| Interpolated (eased) | Switched at the end |
|---|---|
| opacity; the colour range when both ends are fixed; the thresholds `below` and `above` when both ends have them; the scale's opacity; the glyph size (geometrically); the density, as a whole sampling stride (geometrically); contour and isosurface levels when their number is the same; the phase of an instantaneous view of a harmonic field; a fixed time | the colour map, the scaling, bands, the technique, the rendering quality, a range that becomes automatic, a threshold that appears or goes, a different number of levels |

A layer being hidden fades to transparent and is then hidden. A layer being
shown is shown at once, transparent, and fades in. To carry a colour-map or
technique change smoothly, give the step a scene dissolve (RES-DEMO-025): the
picture is blended and the data are not. Setting `dataset`, `quantity` or
`id` is refused, because another dataset or quantity is another layer: add
it and fade between the two.

## `ensemble`: multitechnique demonstrations

`{"op": "ensemble", "replace": true, "layers": [ {...}, {...} ]}` adds a
coordinated combination of layers together. Every layer is checked against
its data first, and if one cannot be drawn (with the reason), none is added.
The techniques combine freely:

| Technique asked for | How the workspace draws it |
|---|---|
| volumetric clouds | `volume` (3D scalar data) |
| density maps | `color-map` (or `filled-contours`) |
| particle systems | `particles` |
| vector fields | `glyphs` |
| streamlines | `streamlines` |
| LIC | `lic` |
| isosurfaces | `isosurface` |
| cross-sections | `color-map` of a plane of the data |
| tensor glyphs | `tensor-glyphs` (with the `principal` derivation for a principal direction) |
| wavefronts | `contours` of the `instantaneous` derivation at level 0 |
| deformation | the structure's deformation datasets (RES-VIS-048) |
| energy flow | `streamlines` or `glyphs` of the intensity or Poynting vector datasets (RES-VIS-061) |

## `sync`: synchronized views

`{"op": "sync", "time": 0.0021, "source": "full-wave run", "allShared": false, "readouts": [[0, 0, 0.05]]}`

This sets the one scene time every layer follows, then checks the views.
Each visible layer shows the frame at or before the time, from its dataset.
The datasets must state the same source result, or the one named. The step
fails with the reason when:

- a series has no frame at that time (it would show an older frame as if it
  were that time);
- a view shows another source;
- with `allShared`, a layer is fixed at its own time.

Readouts are probes at points: each one records the value, unit, source and
time of every dataset shown there. The step's result lists every view: its
dataset, technique, source, the frame shown and that frame's time.

## `spotlight`: scientific focus

`{"op": "spotlight", "layers": ["E"], "dim": 0.15, "seconds": 1.5}` keeps
the layers that show the phenomenon and shows them. Every other visible layer
is dimmed to `dim` times its opacity; at 0 it fades out and is hidden.
`{"op": "spotlight", "off": true, "seconds": 1}` restores what the first
spotlight found. Examples:

- isolate an acoustic pressure field: keep its layer, dim 0;
- display the E-field and hide the others: keep `E`, dim 0;
- reveal the H-field: `animate` its layer `visible: true`;
- a resonance mode: the mechanics mode shape (`show`), animated;
- a region of concentrated energy: a camera focus on the field above a level
  (RES-DEMO-024) with a highlight annotation (RES-DEMO-025);
- a tensor field's principal direction: tensor glyphs of the `principal`
  derivation;
- a material interface: a box or highlight annotation on the object;
- a thermal gradient: the thermal field's layer kept.

## `compare`: visual comparison sequences

`{"op": "compare", "from": "uniform", "to": "focused", "mode": "wipe", "seconds": 3, "labels": ["Uniform", "Focused"]}`

The window goes from one saved state (`save-state`: layers, camera, time,
probes) to another:

- `dissolve`: the first picture fades into the second;
- `wipe`: the second state is revealed from the left behind a moving edge;
- `cut`: at once.

Each name is shown over its own picture. Only the pictures are blended: the
second state is restored before the transition, and at the end it is exactly
what is shown. Use it for before and after, input and output, uniform and
optimized, bare and coated, uncalibrated and calibrated, simulation and
measurement, or original and modified material architectures. Each pair is
two saved states of results the run computed or loaded, with their
provenance as their datasets state it.

## Timing and records

`animate`, `spotlight` and `compare` take `seconds` (0: at once) and an
`easing`. On the frame clock they move by one frame's time per frame. The
step waits for them and then ends. Its result records what was interpolated
and what switched, the layers kept and dimmed, the views and readouts of a
`sync`, and the states compared. Back shows where an operation ended,
without moving.

## Limitations

- The views checked by `sync` are the workspace's layers and probes. The
  analysis panels' plots, the accounting and laboratory panels, and the wave
  experiment's or bell's presentations keep their own clocks. Playing time
  or phase through several views at once (the workspace, the structure, the
  acoustic field view and a graph) is the `playback` step
  (`SCIENTIFIC_ANIMATION.md`, RES-DEMO-027).
- What cannot be interpolated switches at the end; a smooth change of colour
  map or technique is a picture dissolve, not a blend of colour maps.
- `compare` blends pictures of the window, so both states are shown at the
  window's size.
