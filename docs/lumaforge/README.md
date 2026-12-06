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

LumaForge 0.1.0 is the foundation and the forward simulation:

- the home screen, the example library and the guided design workspace;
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
- the physical object: a direct negative mold or a positive master with its mold box, derived
  from the optic, checked (closed, manifold, no self-intersections, the optical faces traced
  against the design) and exported as STL, OBJ, PLY, 3MF or STEP with a fabrication report;
- projects: new, open, save, save as a folder, duplicate, rename, notes, revisions and recent
  projects; each simulation and each export is kept in the project;
- preferences and this guide.

It does **not yet calculate** an optical design: step 5 says so, and until a design exists the
optic is an unshaped blank (step 6 can make the blank's geometry, labelled as such, to try the
workflow). The design calculation and the analysis come in the next versions (the plan is in
[docs/architecture/LUMAFORGE_ARCHITECTURE.md](../architecture/LUMAFORGE_ARCHITECTURE.md)).
LumaForge never shows a picture in place of a calculation.

## The guide

- [Getting started](GETTING_STARTED.md): your first design, step by step.
- [The guided workflow](GUIDED_WORKFLOW.md): the six steps and what every choice means.
- [Your target](TARGETS.md): kinds of target, the adjustments and what an optic can make.
- [Making the physical object](FABRICATION.md): the two mold workflows, the checks and the export.
- [What LumaForge models](CAPABILITIES.md): the physics, honestly.
- [The project format](PROJECT_FORMAT.md): what a `.lumaforge` file holds.
- [The service interface](API.md): the operations behind every window, for automation.

## Running it

```bash
lumaforge                      # the main window
lumaforge my-design.lumaforge  # open a project
lumaforge --version
lumaforge --smoke-test         # start, check the installation, print LUMAFORGE READY and exit
```

In a development build the executable is `build/debug/src/lumaforge/main/lumaforge`; it finds
the example library (`examples/lumaforge`) and this guide in the source tree.
