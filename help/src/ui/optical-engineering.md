---
id: ui.optical-engineering
title: The Optical Engineering Workspace
category: User Interface Reference
order: 135
status: available
summary: The Optical Engineering panel - keep the Sculpting Light configurations as scenes, edit the scene, the target and the design's parameters, run designs, forward validations, analyses and sensitivity sweeps as jobs, and show the results in six views.
keywords: [optics, Optical Engineering, scene, target, design, solver, convergence, heat map, irradiance, ray paths, volumetric, presentation, caustic]
related: [concepts.computational-optics, ui.visualization-workspace, ui.demo-studio]
---

**Panels > Optical Engineering** is where optical scenes are designed and
studied. It computes no optics itself: every action goes through the same
service as the automation interface, every change is one undoable step of the
project, and every number it shows was calculated by the optical engine. See
[Computational optics](../core-concepts/computational-optics.md) for what the
engine models.

The scene the panel works on is chosen at the top. The six tabs:

## Configuration

Choose one of the eight Sculpting Light configurations and **Keep** it in the
project under a name. **Restore** puts the configuration's original document
back under that name, after any edit; **Delete** removes the scene.

## Scene

The scene's members (its sources, the element or elements, the media and
materials, the target and its settings) are listed. Select one to see it as
the engine's own JSON, edit it and **Apply**: the change is kept only when the
engine accepts it, and otherwise the panel says why. The optical materials a
scene can name are listed below.

## Target

Make the picture or pattern the light should form: from **text**, an
**image** or **SVG** file, a geometric **pattern** (a disc, a ring, a square,
a checkerboard, gradients or a Gaussian glow) or a **grid of spots**; any
other distribution is edited as the engine's definition in the Scene tab. Set its
intensity processing (gamma, floor, background, blur, inversion) and
**Apply**. A design with several conditions (Optics D) or spatial targets
(Optics G) lists them, and each one can be edited.

## Design

The design's parameters by name: the element's size and thickness, its
optical material, the source (kind, power, wavelength and angle of
incidence), the target's distance, tilt and size, and the sampling (fidelity,
rays, surface nodes, target cells, iterations and corrections). **Apply**
keeps them; **Reset** shows the scene's values again.

## Solver

Run an inverse **Design**, a **Forward validation** of the latest design (or
of the scene as it is, before any design), an **Analysis** or a
**Sensitivity** sweep of one parameter over a list of values. Each runs as a
job, with its progress and phase; **Cancel** stops it, and the panel says
that it was cancelled. A design's convergence is plotted per iteration from
its report, and the latest result's metrics are listed.

## View

Show the latest result in one of six modes, in the main viewport:

- **Engineering**: the layout to scale, the targets coloured by irradiance.
- **Ray paths**: the traced rays, coloured by wavelength or power.
- **Surface geometry**: the designed heights, exaggerated by a stated factor.
- **Irradiance heat map**: the light on the target, seen from the side it
  arrives from, and in two dimensions with axes in millimetres.
- **Volumetric**: the energy density in the scene's volumes.
- **Cinematic presentation**: the light on the screen in the colour of the
  source's spectrum, exposed and tone-mapped. It is a display, not a
  measurement.

A design can be shown at its final trace or its initial one, a
multi-condition design under one of its conditions and a chromatic study at
its base case or a variant. **Export** writes the result.

## Demonstrations

Demo Studio's Optics A to H work in this panel: each step uses its buttons, so
what a demonstration does can be repeated here by hand.
