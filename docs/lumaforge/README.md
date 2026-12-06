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
- the lights as the optical engine's sources, with their parameters in the Advanced section;
- the forward simulation: your light traced through the optic to the projection surface by the
  optical engine, in the background, shown as seen or as an irradiance heatmap, with where the
  light goes and a 3D view of the setup and the simulated rays;
- projects: new, open, save, save as a folder, duplicate, rename, notes, revisions and recent
  projects; each simulation is kept in the project;
- preferences and this guide.

It does **not yet calculate** an optical design or generate physical geometry: steps 5 and 6
say so, and until a design exists the optic is an unshaped blank. The design calculation, the
analysis and the export come in the next versions (the plan is in
[docs/architecture/LUMAFORGE_ARCHITECTURE.md](../architecture/LUMAFORGE_ARCHITECTURE.md)).
LumaForge never shows a picture in place of a calculation.

## The guide

- [Getting started](GETTING_STARTED.md): your first design, step by step.
- [The guided workflow](GUIDED_WORKFLOW.md): the six steps and what every choice means.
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
