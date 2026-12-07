# LumaForge

**Shape Light. Create Form.**

LumaForge is a standalone application for designing optical objects that turn light into
words, patterns and images. You say what the light should create; LumaForge calculates the
optical object from the physics of light, shows you what that object really does, and prepares
it for making.

It is built on the RESONANT core: its optical engine (rays, materials, sources, surfaces), its
geometry and fabrication tools and its project infrastructure. It is its own program, with its
own window, projects, examples and settings, and it starts without the RESONANT application.

## This version

LumaForge 0.1.0 designs, simulates and prepares for making:

- the home screen, the guided design workspace and the example library: eight finished designs,
  each made by LumaForge from a recipe, opened as your own copy on its result, and checked by
  the tests against its versioned metrics ([The example library](EXAMPLES.md));
- the six design steps with their presets, explanations and Advanced sections;
- targets from text, patterns, PNG, JPEG, BMP and SVG pictures or custom definitions, read or
  drawn by the optical engine, adjusted by recorded steps (crop, rotate, mirror, aspect,
  resolution, invert, brightness, contrast, gamma, threshold, grey conversion), black and
  white or shades of gray, shown processed, and checked against what a passive optic can do
  with your light and distance ([Your target](TARGETS.md));
- the lights as the optical engine's sources, their simple settings in the step and the rest
  in the Advanced section;
- the forward simulation: your light traced through the optic to the projection surface by the
  optical engine, in the background, shown as seen or as an irradiance heatmap, with where the
  light goes and a 3D view of the setup and the simulated rays;
- the design calculation: a check of what can be calculated before it starts, then the optic's
  surface calculated from your target by the optical engine's inverse design (one shaped face
  of a clear plate in parallel light, or a shaped mirror), with progress and each round's
  preliminary result, checked by an independent forward simulation and analysed: similarity,
  structure, contrast, edges or regional errors, coverage, uniformity, placement, the light in
  the image, the energy ledger, and how the image changes when the light or the distance does
  ([Calculating the design](DESIGN.md));
- the physical object: a direct negative mold or a positive master with its mold box, derived
  from the optic, checked (closed, manifold, no self-intersections, the optical faces traced
  against the design) and exported as STL, OBJ, PLY, 3MF or STEP with a fabrication report;
- one optic for several lights: a second sun angle with its own picture, designed together by
  the optical engine's multi-condition design and checked under each light
  ([Advanced functions](ADVANCED.md));
- the experiment workspace (numerical experiments): sweeps of the designed optic (distance, sun angle, laser colour,
  material) with the pictures side by side, the robustness analysis, the colour analysis and
  the light models with a diffraction estimate ([Advanced functions](ADVANCED.md));
- a material of your own (refractive index and absorption) and further lights in a scene;
- projects: new, open, save, save as a folder, duplicate, rename, notes, revisions and recent
  projects; each simulation, each export and each kept study is kept in the project;
- diffractive surfaces: a grating, a beam splitter, a flat zone-plate lens, a vortex plate, a
  beam shaper found by inverse design, a computer-generated hologram that draws a picture or a
  message (phase only, complex or amplitude only; in a lens's focal plane or at a distance), one
  surface showing two pictures under two conditions (two angles, two wavelengths or two
  planes), colour made by a grating or a thin film, or
  a structure of your own, designed in eight guided steps from the goal to the fabrication geometry, calculated by
  the optical engine's wave optics against scalar theory, assessed against fabrication process
  templates with the relief simulated as the process would make it, and written as a height
  map, level masks or a solid ([Designing a diffractive surface](DIFFRACTIVE_DESIGNER.md)); the
  element in detail in the Advanced Workspace: every parameter, its phase and frequencies, a
  propagation with your own numerical settings and the engine's checks, the focal region, the
  material's dispersion, the fabrication limits with where the process changes the relief, the
  relief in 3D, the inverse design's iterations and the measured figures
  ([The Advanced Workspace](ADVANCED_WORKSPACE.md));
- the Laboratory: experiments created from a design with its forward simulation's prediction,
  the part made, measurement files (camera images, grids, spectra) imported with their
  provenance and analysed against the prediction (orders and period, beam profile, focus,
  reconstruction and error map), every change a revision, compared side by side and reported;
  calibration runs of a machine analysed into its calibration's next revision
  ([The Laboratory](LABORATORY.md));
- fabrication engineering: a diffractive design judged on a process, a machine and a material
  (every limit nominal, demonstrated or unknown, never assumed), fabrication-aware variants, the
  copy a replication chain makes of the master, a job prepared, preflighted and exported for
  review (never run on a machine), and calibration records that make limits demonstrated
  ([Fabrication engineering](FABRICATION_ENGINEERING.md));
- Hybrid Optical Assemblies: lenses and a diffractive plate on one axis, simulated by the
  engine's rays and waves coupled, each order's spot checked against the grating equation
  ([Hybrid optical assemblies](HYBRID.md));
- the Optical Playground: gratings and zone plates under any light, recomputed by the engine as
  you change them, in wave, geometric or hybrid optics, in a laser's or a partially coherent
  light ([The Optical Playground](PLAYGROUND.md));
- the Demo Studio: demonstrations of computational optical design computed by the optical
  engine's wave optics and checked against analytical references - a grating fanning white light
  into colours, a beam split into equal beams, a flat zone-plate lens and its focus, a hidden
  message and a holographic portrait reconstructed from their holograms, a vortex beam, a
  beam sculpted into a shape, two pictures from one surface and colour from structure
  ([The Demo Studio](DEMO_STUDIO.md));
- automation: every operation through RESONANT's automation server, from Python or any client,
  with or without the window (`lumaforge --serve`, [The service interface](API.md));
- preferences and this guide, also in the Linux package (`./lumaforge`).

It designs one shaped surface aimed at a flat surface; refractive designs need parallel light
(sunlight, a laser or a collimated beam), mirrors also work with a lamp. Designs for several
lights are made by sharing the optic's aperture (each light's picture is formed by its own
band). Designs for curved projection surfaces and optics of two shaped faces come in the next
versions (the plan is in
[docs/architecture/LUMAFORGE_ARCHITECTURE.md](../architecture/LUMAFORGE_ARCHITECTURE.md)).
LumaForge never shows a picture in place of a calculation.

## The guide

- [Getting started](GETTING_STARTED.md): your first design, step by step.
- [The guided workflow](GUIDED_WORKFLOW.md): the six steps and what every choice means.
- [Your target](TARGETS.md): kinds of target, the adjustments and what an optic can make.
- [Choosing the light](LIGHTS.md): each light in the calculation and what it means for a design.
- [Where the light goes](PROJECTION.md): the projection surfaces, the geometry, distance and size.
- [Materials](MATERIALS.md): the clear materials and metals, their data and what they change.
- [Calculating the design](DESIGN.md): the check before, the calculation, the measures and their meaning.
- [Making the physical object](FABRICATION.md): the two mold workflows, the checks and the export.
- [The example library](EXAMPLES.md): the finished examples, how they are made and tested.
- [Advanced functions](ADVANCED.md): several lights, your own material, the experiment workspace, robustness, colour and the light models.
- [Designing a diffractive surface](DIFFRACTIVE_DESIGNER.md): the eight steps from the goal to the fabrication geometry, the model and its limits.
- [The Advanced Workspace](ADVANCED_WORKSPACE.md): the diffractive element in detail, propagation with your own numerical settings, the focal region, the material, the fabrication limits and the inverse design's settings.
- [Hybrid optical assemblies](HYBRID.md): lenses and a diffractive plate, the two couplings of rays and waves, and their limits.
- [Fabrication engineering](FABRICATION_ENGINEERING.md): devices, materials, feasibility, replication, jobs and calibration.
- [The Laboratory](LABORATORY.md): experiments made and measured, their analysis against the prediction, and calibration runs.
- [The Optical Playground](PLAYGROUND.md): the bench, its presets and light models.
- [The Demo Studio](DEMO_STUDIO.md): the demonstrations of diffractive optics, their criteria, views and limitations.
- [How LumaForge calculates](SCIENCE.md): the optics, the methods, what is physics, approximation or assumption, what is not implemented, and the references.
- [What LumaForge models](CAPABILITIES.md): the physics, honestly.
- [The project format](PROJECT_FORMAT.md): what a `.lumaforge` file holds.
- [The service interface](API.md): the operations behind every window, and the automation transport.

## Running it

```bash
lumaforge                      # the main window
lumaforge my-design.lumaforge  # open a project
lumaforge --version
lumaforge --smoke-test         # start, check the installation, print LUMAFORGE READY and exit
lumaforge --build-examples examples/lumaforge [--example <id>]  # make the finished examples again
lumaforge --run-demo flat-lens  # no window: compute a Demo Studio demonstration (DEMO_STUDIO.md)
lumaforge --serve              # no window: serve the automation API (API.md)
lumaforge --automation         # the window, also serving its project to automation clients
```

In a development build the executable is `build/debug/src/lumaforge/main/lumaforge`; it finds
the example library (`examples/lumaforge`) and this guide in the source tree. In the Linux
package it is `./lumaforge` beside `./resonant`, with its examples and this guide in
`share/lumaforge/`; it starts on its own and never starts Resonant.
