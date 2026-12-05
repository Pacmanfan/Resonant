---
id: ui.visualization-workspace
title: The visualization workspace
category: User Interface Reference
order: 75
status: available
summary: Layers of visualization techniques over the calculated results - colour maps, contours, volumes, isosurfaces, glyphs, streamlines, particles, tensor glyphs - with colour maps, transfer functions, probes, time, slices, comparison and presets, in one dock.
keywords: [visualization, layers, colour map, transfer function, volume, isosurface, glyphs, streamlines, probe, timeline, slice, compare, preset, state, choreography, spotlight, fade, wipe]
related: [ui.visualization, ui.viewport, ui.demo-studio, sim.comparison]
---

The **Visualization** dock (**Panels > Visualization**) shows the calculated
results in the viewport as a stack of layers. Each layer is one technique
applied to one dataset: a colour map of a pressure plane, contour lines over
it, the field's glyphs, an isosurface of an energy density. Several layers can
show the same result; none of them changes it, and every layer says what it
shows.

The dock is closed until you open it, so the rest of the window stays as it
was. It has expandable sections; only the controls that apply to the selected
layer are shown.

![The Visualization dock and a linear array's field as a colour map of the pressure magnitude with contour lines over it](../images/screenshots/visualization-workspace.png)

## Layers

The list holds the layers, the lowest first. Tick a layer to show it, untick
to hide it. To add one, choose the dataset and, if you want, the technique;
**Automatic** picks one that fits (a colour map for a scalar on a plane, a
volume for a scalar in a box, glyphs for a vector field, tensor glyphs for a
symmetric tensor). Complex results (harmonic phasors) start as their
magnitude. **Up** and **Down** change the order; **Remove** removes the layer,
not the dataset.

The datasets are the results the application holds - the displayed acoustic
field, a full-wave run's snapshots, peak, harmonic field and materials, the
electromagnetic E and H fields - and the datasets made from them (slices,
differences).

## Layer

The selected layer's **technique** and **quantity** (the dataset itself, its
magnitude, a part, its phase, a component, the von Mises stress, a principal
value, a level in dB). A technique that does not fit the data is not applied,
and the reason is shown below the controls (a volume needs a three-dimensional
grid, glyphs a vector field, an isosurface values read linearly between the
samples: a peak pressure or an exposure, which is kept per cell, is shown as a
volume instead).

The colour map: the map (each one says what it is for in its tooltip), the
scaling (linear, logarithmic, symmetric about zero), an automatic or fixed
range, discrete bands, a threshold below which nothing is drawn, and the
opacity. Volumes also have a **transfer function** (an appearance - soft
cloud, dense smoke, fine mist, luminous energy, transparent density, high
contrast, multilayer - always on the data's own range). Glyph techniques have
the glyph scale (metres of glyph per unit of the quantity; automatic makes the
largest glyph as long as their spacing) and the density (every n-th sample).
**Time** chooses whether the layer follows the scene's time or stays at its
own; **Quality** sets draft, normal or high.

![Phase by hue and magnitude by brightness (logarithmic, 1 to 300 Pa) of a linear array's field](../images/screenshots/visualization-phase.png)

## Probe

Type a position and press **Read**: every dataset a visible layer shows is
read there, by its own interpolation, with its unit and its source. A dataset
without a value there says why (outside the data, a masked sample).

## Time

When a dataset changes in time, the slider runs over its recorded instants.
**Step** and **Step back** go to the next or previous recorded instant;
**Play** advances at the stated speed (simulated seconds per second);
**Loop** starts again at the end. Every layer that follows the scene's time
shows the frame at or before it.

## Slice, Camera, Compare

**Slice** adds a plane through a volume dataset as a new colour-mapped layer:
the dataset read on the plane by its interpolation. **Camera** has the
standard views. **Compare** shows A - B as a new dataset and layer (B read on
A's samples, in A's unit; two time series instant by instant), on a diverging
map symmetric about zero.

![A 3D full-wave pulse: the panel's slices and, around them, the stack's volume of the same snapshots through a transfer function](../images/screenshots/visualization-volume.png)

## Presets and states

A **preset** builds the layers of a personality - engineering, cinematic,
analytical, material science - for the datasets shown, and lists what it could
not show. A **state** saves the layers, the camera, the time and the probes
under a name; **Restore state** brings them back. **Export state...** writes the
selected state to a file (a `resonant.vis-configuration` document) and **Import
state...** reads one back, so a view can be reproduced in another session: a
dataset that is another run of the same simulation is shown and the panel says
so; one that is missing, or comes from another solver, refuses the restore with
the list. The Demo Studio uses the same states (its `layers` action).

## In a demonstration

A demonstration can change what this workspace shows while it runs. It can:

- fade a layer in or out, or move its opacity, colour range, thresholds,
  density or levels smoothly to new values;
- add several layers together as one scene;
- set one simulation time and check that every view shows that time from
  the same run, with readings at chosen points;
- put a spotlight on one field and dim the others, then bring them back;
- wipe or dissolve from one saved state to another (before and after,
  uniform and optimized, simulation and measurement), with their names.

Only how the data are shown changes; a colour map or a technique switches,
it is never blended into colours that belong to neither.

## Diagnostics

The number of datasets and layers, how many are drawn, the last frame's GPU
time, why any layer is not drawn, and what a layer leaves out to stay within
the view's budget: streamlines over a large field are seeded more sparsely
(at most 1 000 lines) and cut at their share of 200 000 points, so the view
stays responsive whatever the field's size, and the diagnostics say so.
