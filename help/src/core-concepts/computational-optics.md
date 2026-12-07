---
id: concepts.computational-optics
title: Computational Optics (Sculpting Light)
category: Core Concepts
order: 44
status: available
summary: Geometric optics in Resonant - light sources, refractive and reflective elements, a forward ray tracer with an energy ledger, and the inverse design of caustic surfaces whose refracted or reflected light forms a chosen picture, pattern or field; the eight Sculpting Light demonstrations.
keywords: [optics, caustic, inverse design, ray tracing, irradiance, refraction, reflection, optimal transport, dispersion, multispectral, beam shaping, Sculpting Light, PMMA, fused silica, mirror]
related: [ui.optical-engineering, opt.inverse-design, ui.visualization-workspace, ui.demo-studio, concepts.materials]
---

A caustic is the pattern light makes after a curved surface has bent it: the
bright lines at the bottom of a swimming pool, the ring of light behind a glass
of water. Resonant computes the reverse: given a picture, a pattern or a field
of light you want on a screen, it finds the shape of a clear plate (or of a
mirror) whose surface bends ordinary light into exactly that.

Every number is calculated from geometric optics: light as rays that refract
by Snell's law, with the Fresnel losses at each surface, and reflect from
coated mirrors. Wave effects (diffraction and interference) are outside the
model and are stated as such. Every result is a **simulation** of the stated
model; none is a measurement.

## What the engine does

- **Sources.** The sun (a finite disc, with a blackbody spectrum when asked),
  a collimated beam (uniform, or Gaussian as a laser's), a point, an extended
  source or an LED.
- **Elements.** A plate of an optical material (PMMA, polycarbonate, N-BK7,
  fused silica and the project's own) with a computed surface, or a mirror
  with a coating; the materials carry their dispersion.
- **Forward tracing.** Rays are traced through the scene to its targets. The
  irradiance on each target is the power that reached each cell over the
  cell's area, and a ledger states where the rest went (reflected, absorbed,
  missed).
- **Inverse design.** The target is turned into an intensity distribution; an
  optimal-transport map says where each part of the light must go; the
  surface is integrated from that map; forward-validated corrections then
  trace the design and refine it until it reproduces the target.
- **Analysis.** Correlation with the target, structural similarity,
  efficiency, uniformity, edge steepness, the colour fringes at other
  wavelengths, the crosstalk between conditions, each spot's power and size,
  and the sensitivity of the result to a parameter.

## Fidelity

Each run has a fidelity: **preview** (seconds, for exploring), **standard**
and **high** (more rays, finer target cells and more corrections). The run
states which one it used, with its numbers of rays, cells and iterations.

## The workspace

**Panels > Optical Engineering** keeps scenes in the project, edits them,
runs the solver and shows the results in six views. See
[The Optical Engineering workspace](../ui/optical-engineering.md).

## Automation

The same operations are available from Python and to AI assistants through
**OpticsService**: the catalogue of examples and materials, the scenes the
project keeps, forward simulation, inverse design, analysis and sensitivity
as jobs, the results, the six views (`GetOpticsView`) and export. MCP tools
offer them at the read, modify, execute and files levels.

The eight configurations are in `examples/optics/` as the engine's own
documents. `examples/optics/sculpting-light.resonant` is a project that
keeps all eight as scenes, "Sculpting Light A" to "Sculpting Light H": open
it and any of them can be designed at once.

## The Sculpting Light demonstrations

Demo Studio runs eight demonstrations, Optics A to H. Each one configures its
scene, runs the inverse design, validates it by tracing the designed element
again, shows the views and checks its numbers against stated ranges.

| Demonstration | Shows |
|---|---|
| Optics A. Refractive Typography | a PMMA plate that writes the word RESONANT in sunlight |
| Optics B. Grayscale Image Caustics | a continuous-tone portrait in light, and how faithfully its shades are reproduced |
| Optics C. Reflective Caustic Sculpture | a sculpted aluminium mirror reflecting oblique sunlight into a word |
| Optics D. Angularly Multiplexed Images | one mirror, three positions of the sun, three different pictures, and their crosstalk |
| Optics E. Chromatic and Multispectral Caustics | a design at one wavelength traced across the spectrum, in other glasses, and in colour |
| Optics F. Multiple Focal Points and Illumination Patterns | focal points with their own powers, each spot measured |
| Optics G. Three-Dimensional Caustic Formation | light concentrated at points in space, with the energy density in the volume |
| Optics H. Precision Beam Shaping | a Gaussian laser beam turned into a uniform rectangle, with its uniformity and efficiency |
| Sculpting Light: Eight Optical Experiments | the eight in one presentation: each designed in the run and labelled as forward simulation or inverse design, with title cards and a closing montage |

The cinematic presentation in Optics E is a tone-mapped display of the
computed light, not a measurement, and says so.
