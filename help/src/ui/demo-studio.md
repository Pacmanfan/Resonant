---
id: ui.demo-studio
title: Demo Studio and presenter mode
category: User Interface Reference
order: 120
status: available
summary: Repeatable, narrated demonstrations of Resonant's capabilities walked step by step with the application's own commands, recorded as voiced videos, toured one after the other, with a manifest of every run.
keywords: [demo, demonstration, presenter, presentation, recording, video, manifest, narration, voice, walk-through, tour, back, next, camera, orbit, bookmark, fly-through, keyframe, timeline, pace, transition, annotation, package, export, import, version, migration]
related: [py.workflows, ui.help-window, ui.main-window, py.console]
---

**Tools > Demo Studio** opens a panel of demonstrations. Each one tells an
engineering story with Resonant's real models: it opens a fixed example project,
configures it, runs the simulations through the same panels you use, waits for
them to finish, shows the result and explains it. Nothing in a demonstration is
pre-recorded: every number is calculated when it runs.

![A demonstration and its steps](../images/screenshots/demo-studio.png)

## The demonstrations

Thirty-two demonstrations come with Resonant: A to W; the eight Sculpting Light
demonstrations, Optics A to H, which compute surfaces that shape light; and the
flagship presentation of the eight in one sequence.
The last column names the page that explains what each one shows.

| Demonstration | Shows | Read more |
|---|---|---|
| A. Resonant overview | one real project: the scene, the 3D viewport, a calculated field, and where mechanics and electromagnetics live | [Introduction](../getting-started/introduction.md) |
| B. Acoustic focusing | a 16-element array in phase, then focused by phase on a target: the same hardware, a different field | [Focusing](../acoustics/focusing.md) |
| C. Passive acoustic focusing | a parabolic reflector gathering a distant source's sound into its focus (Kirchhoff reflector model) | [Reflectors](../acoustics/reflectors.md) |
| D. Mechanical resonance | a cantilever's natural frequencies and mode shapes, then its forced response near the first resonance | [Modal analysis](../mechanics/modal.md) |
| E. RF antenna engineering | a dipole's impedance and 3D pattern, then an 8 x 8 phased array steered to another direction | [Antennas](../electromagnetics/antennas.md) |
| F. Inverse design | the Optimization Studio searching an array's phases for the strongest focus and promoting the best candidate | [The Optimization Studio](../optimization/studio.md) |
| G. Experimental correlation (partial) | a synthetic reflection measurement imported from a Touchstone file, compared with the model at its data sheet's values and at the values it was made with, calibrated and validated | [The Laboratory](../experiments/laboratory.md) |
| H. Python automation | the console changing the project, running a simulation, exporting the result, all as one undoable step | [The Python console](../python/console.md) |
| I. The Electric Bell | a struck hand bell: its modes, the strike, its sound, a Helmholtz resonator, a piezoelectric cantilever and the energy in a load | [The Electric Bell](electric-bell.md) |
| J. The Energy-Focusing Metamaterial | a slab of graded aluminium rods focusing a sound wave by its inner structure, against a uniform slab | [Demonstration J](energy-focusing-demo.md) |
| K. Architected Matter | a sandwich panel with a graded lattice core, from its geometry into its layers and cells, analysed, made and calibrated | [Demonstration K](architected-matter-demo.md) |
| L. From Experiment to Model | the laboratory's workflow on a heated sheet: import, compare, calibrate, validate, apply, report | [Demonstration L](experiment-to-model-demo.md) |
| M. The Energy Ledger | where every joule goes in a microwave-heated layer: input, storage, flow, conversion, dissipation | [Demonstration M](energy-ledger-demo.md) |
| N. The Resonant Pendulum | two pendulums coupled through a twisting rod: the modes, the beat, the energy passing between them | [Demonstration N](resonant-pendulum-demo.md) |
| O. The Resonant Energy Harvester | incident sound turned into electrical power: resonators, an engineered channel and substrate, piezoelectric conversion | [Demonstration O](energy-harvester-demo.md) |
| P. The Adaptive Resonator | a resonator that follows its environment: nonlinearity, tracking, retuning and its energy cost | [Adaptive resonant systems](../core-concepts/adaptive-systems.md) |
| Q. Matter That Reconfigures | PWS-1 moved between transmitting, attenuating and redirecting a wave, with its transitions' time and energy | [Programmable structures](../core-concepts/programmable-structures.md) |
| R. Computing With Waves | a network of Helmholtz resonators processing encoded inputs, in step with its full-wave field | [Physical computing](../core-concepts/physical-computing.md) |
| S. A Material That Changes Its Mind | a plate whose piezoelectric patches change how it guides a wave when their circuits change | [Field-programmable materials](../core-concepts/field-programmable-materials.md) |
| T. The Programmable Physical Computer | a material state programming what an acoustic network computes: a band-pass filter set cell by cell | [Physical computing](../core-concepts/physical-computing.md) |
| U. A Cooperative Physical Network | CAN-1: acoustic nodes from independent operation to centralized and decentralized cooperation | [Distributed physical systems](../core-concepts/distributed-systems.md) |
| V. The Living Wave Engine | a computed ultrasonic burst crossing a graded sphere and a uniform one, animated in 3D and measured | [The Living Wave Engine](../acoustics/living-wave-engine.md) |
| W. The Vibrational Matter Fabricator | sand on vibrating plates, water in a singing bowl, and particles assembled by sound | [The Matter Fabricator Studio](matter-fabricator-studio.md) |
| Optics A. Refractive Typography | a PMMA plate whose computed surface writes the word RESONANT in sunlight | [Computational optics](../core-concepts/computational-optics.md) |
| Optics B. Grayscale Image Caustics | a continuous-tone portrait in light, and how faithfully its shades are reproduced | [Computational optics](../core-concepts/computational-optics.md) |
| Optics C. Reflective Caustic Sculpture | a sculpted aluminium mirror reflecting oblique sunlight into a word | [Computational optics](../core-concepts/computational-optics.md) |
| Optics D. Angularly Multiplexed Images | one mirror and three positions of the sun lighting three different pictures, with their crosstalk | [Computational optics](../core-concepts/computational-optics.md) |
| Optics E. Chromatic and Multispectral Caustics | a design at one wavelength traced across the spectrum, in other glasses, and in colour | [Computational optics](../core-concepts/computational-optics.md) |
| Optics F. Multiple Focal Points and Illumination Patterns | focal points with their own powers, each spot's power, size and position measured | [Computational optics](../core-concepts/computational-optics.md) |
| Optics G. Three-Dimensional Caustic Formation | light concentrated at points, a line and planes in space, with the energy density in the volume | [Computational optics](../core-concepts/computational-optics.md) |
| Optics H. Precision Beam Shaping | a Gaussian laser beam turned into a uniform rectangle, with its uniformity, edges and efficiency | [Computational optics](../core-concepts/computational-optics.md) |
| Sculpting Light: Eight Optical Experiments | the eight, each designed in the run, with title cards, labels and a closing montage: the flagship presentation | [Computational optics](../core-concepts/computational-optics.md) |

The panel shows each one's story (the problem, what you configure, what Resonant
calculates, what the result means, how to inspect it, why it matters, the
assumptions), its status, duration and steps. Where a demonstration gives its
full definition (A to H, J, L, M, N, W and Optics A to H do), the panel also shows its scientific objective, what
you will learn, the physics it needs, its geometry and materials, the numbers
it checks with their ranges, and its time limit when it runs unattended.

Above the description is the demonstration's preview: the application as it
looked after one step of a recorded run, with the step and the date. The
preview, a thumbnail and a summary of that run's results are kept with the
demonstration, each with a record of how it was made. The demonstration
catalog lists every demonstration with its objective, duration, required
capabilities, preview, visualization techniques, how to run it and its
limitations; it is made from the demonstrations themselves:

    resonant --run-demo demo-d-mechanical-resonance --demo-assets demos/assets
    resonant --demo-catalog DEMO_CATALOG.md

## Running one

1. Select a demonstration.
2. Choose how the **Narration** sets the pace (below), tick **Presenter at the
   controls** when you present (clear it and the run does not wait for you), and
   **Run in presenter mode** if you want the clean layout.
3. **Run**. If your project has unsaved changes you are asked first: a
   demonstration opens its own project.
4. Steps are marked ▶ while running, ✓ done, ✗ failed. **Next** continues at a
   pause; **Pause** stops after the current step; **Stop** cancels (a running
   simulation is cancelled); **Restart** runs it again from the start.

A step waits for the application's events (a simulation's job finishing, the
Python worker answering, the presenter pressing Next), never for a fixed time.
Each step also has a time limit: when it is exceeded the step fails and what it
started is cancelled. If a simulation fails, the step fails with its message; the
previous result is never shown in its place.

The **State** line says where the run is: not started, initializing, ready,
running, paused, waiting for presenter, recording, completed, failed or
cancelled, and how it runs (interactive, presenter, unattended, recording, or
replay on the frame clock).

**Numbers are checked.** A demonstration can check numbers it computed against
ranges from an independent calculation: Demonstration D checks its first
natural frequency against the textbook cantilever formula. A number outside
its range fails the demonstration, with the value and the range in the
message.

**When a step fails**, the run stops and says which step failed and why. It
keeps the details in `failure.json` in the run folder: the step and its
settings, the state, and the run's log. It also switches off what the run had
switched on (animations, presenter mode). Your project and its results stay
as they are. **Restart** runs the demonstration again from the start.

## Narrated walk-through

Each step of a demonstration can say something. Its narration is shown in an
overlay along the bottom of the 3D view, between the panels, where an audience
reads it; a panel a step shows beside the view is never covered by it:

- a tag for where the statement comes from (computed by this run, an idealized
  model, synthetic data, a measurement, or an explanation in words) and the
  step's caption;
- the demonstration and the step;
- the text, and which voice speaks it;
- **Back**, **Pause** and **Next** (Page Up, Page Down).

| Narration | What happens |
|---|---|
| Step by step | each narrated step runs, then waits for **Next** |
| Follow the narration | each narrated step holds as long as its narration takes, then goes on |
| Presenter pauses only | only the pause steps wait |

**Back** shows the previous narrated step again: the view returns to it, but a
calculation is not repeated and nothing is un-computed. **Next** also cuts a
narration short.

**Speak the narration** gives it a voice: a recording supplied with the step,
else a voice engine you have configured, else `espeak-ng` when it is installed,
else the text is shown without a voice. The overlay says which. A synthetic
voice is generated narration, not a measurement and not a live recording.

## Tours

A tour walks several demonstrations one after the other, each introduced by a
sentence. Choose it beside **Tour** and press **Run Tour**. A demonstration that
a tour lists as optional and that is not installed is passed.

## Camera moves and bookmarks

A demonstration moves the camera with **shots**: an orbit round a structure,
a pan, a zoom or a dolly, a focus on an object, a region or the peak of the
field shown, a keyframed move, a path (circle, ellipse, line, spline, your own
waypoints, or one that follows a target) or a fly-through. Each move is eased,
so the camera starts and stops gently, and it never jumps unless the
demonstration asks for a cut.

Before a shot plays, Resonant checks that it is safe. The eye never goes
inside a structure or so close to one that it would be clipped, never zooms to
an extreme, keeps the subject in view, and never turns or zooms faster than
the eye can follow. A move that would go into a structure stops at its
surface; a shot that would lose its subject or move too fast is not played,
and its step says why.

The **Camera** row offers the bookmarks: the initial overview, front, side,
top, isometric, a close-up of the selection, and the field. Each frames what
is in the project, so it works in every demonstration. **Go** moves the
viewport there. **Save View...** keeps the camera as it is under a name of
your choice; your saved views are offered in every demonstration.

## The presentation timeline

**Author...** shows the selected demonstration in time, lane by lane: its
steps, camera moves, calculations, changes of what is drawn, annotations,
graphs, numerical callouts, narration and recording markers. A wait that
only the run can end (a calculation, the presenter, a condition) has a ragged
end. Click or drag to scrub and select a step; zoom with + and - or
Ctrl+wheel; **Play**, **Pause**, **Stop**, **Restart** and **Loop** run the
presentation as edited.

For the selected step you can set how long it is shown, when the
presentation goes on (by itself, after a fixed time, when the presenter
presses Next, when a condition holds, or when every calculation has
finished), its place, a transition (the picture dissolves or fades through
black; the data are never blended), and when each of its annotations
appears. **Save Sequence As...** keeps your version. Annotations can be
labels, arrows, leader lines, highlighted regions, an object's box,
coordinate markers, numbers the run computed with their units, quantities,
equations and legends, on the screen or attached to objects in the 3D view,
and title cards (a title and its subtitle across the window), on the screen only.

## Animations of simulation data

A demonstration can play its results on one clock, so every view shows the
same moment.

- **A transient result** plays its simulated time. The structure deforms
  snapshot by snapshot, with one magnification throughout. Fields, volumes,
  vector fields and particles in the visualization workspace show the same
  instant, and a graph's cursor follows it.
- **A steady-state (time-harmonic) result** is animated by its phase. You
  choose the frequency, the starting phase, the speed, the number of cycles,
  the phase reference (an angle, or a point that peaks at the start) and how
  much the amplitude is magnified. The picture says that this motion is
  reconstructed from the steady-state solution and is not a transient
  simulation.
- **Mode shapes** are shown one after the other at their natural frequencies,
  with the undeformed shape outlined. The picture says that a mode's
  amplitude is arbitrary and that it is not a response in time.

Every view is checked against the clock at every frame. Data that would be
shown as something they are not are refused, with the reason: a
reconstruction is never played as a transient, and a steady-state field is
never played as a mode.
## Authoring a demonstration

The same window is the authoring workspace. **Add Step** inserts a step of
the chosen action after the selected one, with the parameters it needs;
**Duplicate** and **Remove** copy and delete steps (a step another one reads
cannot be removed). The tabs edit everything else:

- **Content**: the step's id, description, time limit, caption, narration,
  parameters, expected state and annotations. Renaming a step renames what
  reads it.
- **Camera**: keyframes. Move the viewport where you want it and press
  **Add Key from View**; **View Key** shows a key again.
- **Visualization**: what a visualization step shows, or the visualization
  workspace's layers as they are now (**Use Workspace Layers**).
- **Notes**: talking points, explanation, key results and warnings for the
  presenter.
- **Demonstration**: name, description, objective, learning objectives,
  project, initial camera and visualization, time limit.
- **Recording**: the recording profile and package Demo Studio preselects.
- **Validation**: **Check** lists every problem before a run.

Every change is checked and refused with the reason. **New
Demonstration...** starts one from scratch; **Save Sequence As...** and
**Save Profile As...** keep your files.

## Reusable components

Parts of a demonstration can be written once and used by every demonstration:
camera sequences (an orbit round a subject), visualization presets (an
animated mode shape), presentation sequences (a titled opening), annotation
sets (a scale legend), recording profiles (a square picture) and data
displays (a number the run computed, as a callout). Resonant comes with one
of each; your own are kept in your data folder.

In the authoring workspace, pick one under **Component** and press **Use**:
a step that uses it is inserted after the selected step, and its parameters
(such as the object to orbit) are filled in under **Content**. On the
timeline it lasts as long as the steps it becomes. **Save as Component...**
keeps the selected step, or its annotations, as a component of your own. A
component's recording profile is offered in Demo Studio's **Recording** list.

## Checked before it runs

**Check** in Demo Studio looks at the selected demonstration before you run
it: the physics it calculates with (including Python and workflows), its data
files, the projects it opens and the objects it names, what it shows, the
order of its steps, its camera moves and bookmarks, the recording you chose
(a video needs ffmpeg) and the folder it writes to. A demonstration with an
error is not started: the status line says what is missing. Warnings (an
object a step may create, a narration that will be shown but not spoken)
let it run. Every run's manifest keeps the check.

## Presenter mode

**Tools > Presenter Mode** (F11), or **Run in presenter mode**, hides the menus,
toolbars and panels and leaves the viewport with the presenter bar: the title,
"Step 3 of 12" with a progress bar, the step's instruction, **Pause**/**Resume**,
**Next** (also Space or Page Down), **Restart**, **Notes** (the presenter notes,
hidden unless asked for) and **Exit Presenter Mode** (also Esc). Leaving presenter
mode restores your layout; the project is kept.

![The large viewport and the presenter bar](../images/screenshots/presenter-mode.png)

## Run manifests

Every run writes `run-manifest.json` (and its screenshots) into its own folder:
the demonstration and sequence version, the application version, the project file
with its SHA-256, the solver settings, the outcome, message, start time and
duration of every step, what each step calculated, the screenshots and the
presenter notes. **Export Manifest...** saves a copy. Two runs of a demonstration
from a clean start give the same calculated values.

## Sharing a demonstration

**Export Package...** writes the selected demonstration into a folder you can
pass on: its steps, the projects it opens, its data, camera views, recorded
narration, notes, a `README.md` and `package.json`, which lists every file with
its role, where it comes from (Resonant, or your own), whether its data are
measured, synthetic or computed, its licence and its checksum. Files of your own
and data that may not be passed on are listed and left out, unless you confirm
that you are authorized to share them; the package records that you did.

**Import Package...** checks a package (every file and its checksum, nothing
outside it, the demonstration loading) and adds the demonstration to your list,
marked as imported. It cannot replace one of Resonant's own demonstrations. The
reusable components the package brought are loaded with it and used by it
alone.

Each demonstration shows its version. A demonstration written for an earlier
Resonant still opens: it is read through a migration, and the panel says so and
what its author should check. On the command line:

    resonant --export-demo demo-b-acoustic-focusing --demo-package-output <folder>
    resonant --import-demo <folder>
    resonant --migrate-demo <profile file> --migrate-demo-output <profile file>

## Recorded videos

Tick **Record a narrated video of the run**, or use one command:

    resonant --run-demo demo-b-acoustic-focusing --demo-video --demo-output <folder>
    resonant --run-tour standard-tour --demo-video --demo-output <folder>

The video is the application's own window, with the narration on screen and
spoken; each narrated step lasts as long as its narration. It is assembled by
`ffmpeg`, which must be installed; without it the frames and narration clips are
kept and the run says that no video was written. The run manifest records which
voice spoke each step and the video's checksum.

## For recordings

- `resonant --run-demo demo-b-acoustic-focusing --window-size 1920x1080 --presenter`
  runs a demonstration at a fixed window size and quits when it ends (exit status 0
  when it completed); `--demo-output <folder>` chooses where the manifest goes.
- **Recording** chooses a recording profile for a recorded run: Preview,
  Standard, High quality, Presentation or High resolution (size, rate,
  encoder, rendering quality, clock and layout). A demonstration can suggest
  one: selecting it preselects its recording profile and package, and you can
  change both before you run. **With a presentation
  package** also writes the video, subtitles, a thumbnail, the manifests, the
  results, screenshots, presenter notes and how to make it again into the run
  folder's `package` folder. While it records, the panel shows the frame, the
  picture's time, the simulated time, the size so far and any problem; then
  how long it took and whether the video was checked.
- `--recording-profile <id>` does the same on the command line (`list` shows
  the profiles); `--demo-package` writes the package.
- `--demo-clock frames` records on the frame clock: the same frames at the same
  times on every run, however slowly the machine renders them;
  `resonant --compare-demo-runs <first run folder> <second run folder>` checks
  that a second run reproduced the first.
- Demonstrations, their step files and presenter notes are in the `demos/` folder.
