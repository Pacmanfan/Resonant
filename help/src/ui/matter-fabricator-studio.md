---
id: ui.matter-fabricator-studio
title: The Matter Fabricator Studio
category: User Interface Reference
order: 134
status: available
summary: Run four experiments with vibration and sound - grains on a Chladni plate, water in a singing bowl, beads moved by an acoustic field, a target arrangement assembled in three dimensions - each calculated by a stated model, drawn in the viewport and played back, with what the model does not calculate listed.
keywords: [matter fabricator, Chladni plate, nodal lines, singing bowl, Faraday waves, acoustic levitation, acoustic trapping, phased array, assembly, target design, VMA-1, playback]
related: [ui.visualization-workspace, ui.visualization, opt.variables, ui.demo-studio]
---

**Panels > Matter Fabricator Studio** runs four experiments in which vibration
or sound arranges matter. Each is the run of a model Resonant already has, with
the settings of the form; nothing is drawn that the model did not calculate.

![Particles held in the nodes of a calculated acoustic field (Demonstration W's third act)](../images/screenshots/matter-fabricator-assembly.png)

| Experiment | What is calculated | Model |
|---|---|---|
| **Chladni plate** | the plate's modes and its response at the drive; sand grains moved by the computed deflection until they gather where the plate stays below one g | triangular Kirchhoff plate, direct harmonic analysis; reduced hop-diffusion grain transport |
| **Spouting bowl** | the singing bowl's wet mode, the water's surface waves at the rim's amplitude, the onsets of Faraday waves and of steep waves | revolved shell of the bowl; reduced model of capillary-gravity waves driven by the wall |
| **Acoustic matter sculptor** | beads captured by two opposed arrays of 40 kHz elements, carried into a pattern and reconfigured into a second one | point sources, Gor'kov radiation force, particle dynamics with drag and contact; the drive designed at every update |
| **Three-dimensional assembly** | a target arrangement of the target-design view built from a disordered start, optionally turned or scaled | the same as the sculptor |

Droplets thrown from the bowl, the pattern of Faraday waves above their onset,
collisions between grains, acoustic streaming and the consolidation of an
assembled arrangement are not calculated: the results list what each model
leaves out under *Not calculated*.

## Setting up an experiment

Choose the **Experiment**. The **Setup** tab shows the controls of that kind:

- **Chladni plate**: the outline (rectangle, disc, triangle, polygon) and its
  size, the thickness, the edge (simply supported, clamped, free - a free plate
  needs **Clamped at the centre**), the material (those of the project and of the
  example library that have mechanical properties), the **Mode** to drive (0:
  use the **Frequency**), the drive point, the peak acceleration in g, and the
  grains (count, diameter, kept by a rim or lost over the edge) with the
  simulated duration. **Compute Modes** lists the plate's lowest natural
  frequencies from the plate model.
- **Spouting bowl**: the bowl's rim radius, height, base radius and wall
  thicknesses, its material (bell bronze by default), the fill depth, the
  singing mode (harmonic), and either the rim's amplitude in micrometres or,
  with the amplitude 0, a fraction of the first onset; the number of drive
  periods to show.
- **Acoustic matter sculptor**: the first and second pattern (line or ring),
  the number of beads and the pattern's size.
- **Three-dimensional assembly**: the target design to build and a turn about
  the vertical, in degrees.

For the sculptor and the assembly the **Arrays, medium and particles** group sets the
frequency, the elements per side, the arrays' separation and the elements'
amplitude (Pa at 1 m), the medium, the particle's material and radius, the
time of a move and the plane on which the field is drawn.

Type a **Name** and press **Save** to keep the experiment in the project (an
undoable change); **Saved** reloads one, **Delete** removes it.

## The target-design view

The **Target Design** tab states an arrangement for the assembly: a line,
ring, square lattice, grid, or a table of positions (**object**). Set the
centre, the count or the columns, rows and layers, the size or spacing, the
axis and the tolerance; the drawing shows the arrangement from above and from
the front to one scale, each position with its tolerance circle, and the table
lists the positions in millimetres. **Edit as Object** turns a generated pattern
into an editable table; **Show in Viewport** draws it in the scene. **Save**
keeps the design in the project; an assembly names it in **Target**.

## Running and playing

**Run** calculates in the background (the progress bar; **Cancel** stops it).
When the run completes, its results are drawn in the viewport by the
visualization layers - colour maps, contours, force glyphs, particles and
outlines - and **Panels > Visualization** lists the layers to edit. The view
is framed from the side the result is read from: the plate from above, the
field's plane face on.

The **Results** tab plays the calculated frames: **Play** runs the simulated
time over the **Playback length** (looped with **Loop**), and the slider moves
to any time. The time shown is the simulated time (seconds for the grains,
milliseconds for the assembly) with the phase of the field program it falls in
(capture, move, hold, reconfigure, ramp down, off). Only calculated frames are
shown; nothing is interpolated between them. **Colour map shows** chooses the
scalar field of the colour map (for the plate: the peak acceleration or the
deflection; for the assembly: the pressure amplitude or the Gor'kov potential).

**Style** draws the same results in another way: the Studio's layers, or the
Engineering, Cinematic or Analytical preset of the visualization layers (the
outlines stay). The status line says what a preset could not show.

The summary below names the model and its fidelity and lists every quantity
calculated with its unit and note, the validity checks, the assumptions and
what is not calculated.

Grains a few tenths of a millimetre across would be invisible on a plate a
thousand times larger, so they are drawn enlarged; the layer's name states by
how much. The assembly's beads are drawn at their size.

The bowl is seen from above its rim, so that the water and the inside of the
wall are both in view: the wall's colour is its radial displacement in the
singing mode and the water's colour its surface elevation, both moving through
the drive's periods - at the waterline the two are the same motion. Each colour
map keeps one range for the whole run, so a colour means the same value at
every time.

## Examples

- `examples/fabricator/vma-1.resonant`: VMA-1, the reference study of acoustic
  assembly - eight expanded polystyrene beads assembled into the corners of a
  cube of side one wavelength (8.6 mm) between two 16 x 16 arrays 60 mm apart,
  then turned an eighth of a turn about the vertical. Its settings are those of
  the reference study.
- `examples/fabricator/demo-w.resonant`: the five experiments of
  Demonstration W, *The Vibrational Matter Fabricator* (**Tools > Demo
  Studio**): two plates of different outline and mode, the bowl at its second
  and third singing modes, and the VMA-1 cube. The demonstration calculates
  them when it runs and shows each run's own numbers.
- `examples/fabricator/studio.resonant`: a steel plate driven at its fifth
  mode, a singing bowl holding 40 mm of water, and three beads moved from a
  line into a ring.

## Common mistakes

- *A free plate is refused*: a plate with free edges needs a support; check
  **Clamped at the centre** or choose another edge.
- *"no material ... with mechanical properties"*: the material needs elastic
  properties (Young's modulus, Poisson's ratio, density).
- *An assembly is refused with "no target design"*: save a design in the
  **Target Design** tab first and choose it in **Target**.
- *Particles are lost or not placed*: the summary reports them; fewer beads, a
  larger spacing (at least half a wavelength) or a larger amplitude help - the
  results never report an arrangement as assembled when it is not.

## Related topics

- [The visualization workspace](visualization-workspace.md)
- [Visualization](visualization.md)
