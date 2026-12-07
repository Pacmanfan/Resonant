# Advanced functions

These functions are for when the guided design is not enough. They stay out of the way until
you open them: Step 4's **Advanced** section, and **Design > Experiment Workspace** (Ctrl+Shift+E),
the *numerical* experiments. What was physically made and measured is recorded in
[the Laboratory](LABORATORY.md) (**Design > Laboratory**, Ctrl+Shift+L).
Every number and picture here comes from the optical engine's forward simulation of your
optic, as everywhere in LumaForge.

## One optic, several lights

One clear plate can show a different picture under each light direction. For example, it can
write SUN when the sun is high and MOON when it is low. In Step 4, open **Advanced** and tick
**Also show a second picture when the sun is at another angle**, then choose the second sun
angle and type its word. This needs sunlight: it uses the sun's angle (Step 2).

How it works:

- LumaForge designs the plate for every light at once with the optical engine's
  multi-condition design.
- The plate's aperture is shared in bands, one band for each light.
- Each band is shaped by optimal transport so that its own light lands in its picture.
- Every design round traces the whole plate under every light and corrects the bands together.
- When the sun comes from another angle, a band's light is bent aside by about L·Δtan θ (L is
  the distance, Δθ the difference between the angles). It then misses the picture.

What it costs:

- Each picture is formed by part of the plate, so it is dimmer and coarser than a design for
  one light.
- The pictures separate only as far as the light directions differ.
- Each band is a prism that turns its light back towards the picture, so the plate's relief is
  deeper (about 3 cm for ±12° in PMMA).

After the calculation, Step 5 lists:

- **The picture under** each light: its similarity with its own target, from a forward
  simulation of the one designed plate under that light;
- **Separation of the pictures**: how much more each picture resembles its own target than any
  other light's target. A small separation means one picture shows through another.

The Comparison tab's **Picture under** choice shows each light's picture beside its target.
Through the API (`conditions.set`) you can give up to three further lights. Each takes its
light settings (any parameter of the project's light preset) and a target (a word, a pattern
or a custom definition) with a weight. Example 6, *One Object, Two Images*, is such a design.

## A material of your own

In Step 4, choose **Your own material** and give its **refractive index** (1.2 to 2.6) and its
**absorption** (per metre of path, at 550 nm). The optical engine traces it as a constant
medium: one index at every wavelength. Its dispersion is not modelled, so the colour analysis
shows no colour fringes for it. Use it for a casting resin whose index you know at one
wavelength. A catalogue material from the list carries its measured dispersion and its
published source.

## Several lights in one scene

A project's light can have further sources (`light.sources` in the project and the API, each a
light preset with its parameters). They shine together with the first one in every forward
simulation: two lasers of different colours, or a lamp beside the sun. The design is calculated
for the first light (or, for several pictures, with the multi-condition design above).

## The experiment workspace

**Design > Experiment Workspace** studies your designed optic without changing it. Each study
traces copies of the project with one thing changed, in the background, and compares each
picture with the design's target. **Quality** chooses Preview (fast) or Design (ten times the
rays). **Keep in the project** saves a study's numbers with the project; the **Kept studies**
tab lists them.

| Tab | What it does |
| --- | --- |
| Sweep | One parameter over a range: the projection distance (how far the picture stays sharp), the sun's angle, the laser's wavelength, or the optic's material (a list of materials). A table of the similarity, structure, light in the image and how far the picture moved, and the pictures side by side. |
| Robustness | The optic's tolerance to how it is made and set up (below). |
| Colour | The picture at 630, 532 and 450 nm and under white light, from the optical engine's chromatic analysis. |
| Light models | How the light is calculated, and the diffraction estimate. |
| Kept studies | The studies saved with the project. |

Variants are the project's revisions (File > Record Revision; Compare and revert them through
the API) and **File > Duplicate**, which explores a branch while keeping the original. The
optimization history is each design's recorded rounds (`design.report`).

### Robustness

The robustness analysis traces the designed optic with each of these changes. It compares the
similarity with the unchanged optic, traced the same way:

| Group | Changes |
| --- | --- |
| Light | turned 0.5° to each side and upwards (a lamp: moved 2 mm) |
| Placement | the projection surface 5 % nearer and further; the optic tilted 0.5°; the optic moved 1 mm sideways |
| Manufacture | the relief 3 % shallower and deeper; a 2 µm ripple of 5 mm period on the shaped face (tool marks) |
| Material | the refractive index 0.01 higher (a constant index for this case: the material's dispersion is left out) |

A drop of at most 0.05 is rated good, at most 0.15 fair. A caustic optic is usually most
sensitive to the light's direction: the picture slides by L·tan(0.5°), about 4 mm at 50 cm.

### Colour

White light holds every colour, and a clear material bends blue more than red. The colour
analysis traces the designed optic at three wavelengths with the material's measured
dispersion. It reports each colour's refractive index, similarity and size against the
reference colour, the **lateral colour** (the difference of the colours' sizes) and the
spread of their centres. It also gives the material's **Abbe number**, (n_d − 1)/(n_F − n_C):
the higher it is, the less the material separates colours. It shows the three colours
together and the picture under a 5778 K (sunlight) spectrum in colour. This is dispersion by
ray tracing, not diffraction. A mirror reflects every colour alike. Example 7, *Chromatic
Light*, keeps its colour analysis.

## Light models and diffraction

LumaForge calculates with **geometric optics**: rays traced by the optical engine with
refraction, reflection, Fresnel losses, absorption and dispersion. The **Light models** tab
(and `propagation.models` in the API) lists the models a later version may add:

- scalar wave propagation, for diffraction and laser speckle;
- partially coherent propagation, for sunlight's limited coherence.

Both are marked unavailable for a freeform design's picture, with the reason. The shared
optical engine's scalar wave optics exists and computes diffractive elements in the
[diffractive designer](DIFFRACTIVE_DESIGNER.md), the [Demo Studio](DEMO_STUDIO.md) and the
[Optical Playground](PLAYGROUND.md) (there also in partially coherent light), and a diffractive
plate's field through lenses in a [Hybrid Optical Assembly](HYBRID.md). A freeform optic's field
from its relief is not computed.

The tab also gives an **estimate** of where geometric optics stops being a fair account. Each
detail of the picture is formed by a small patch of the optic, and that patch diffracts the
light by about λL/patch. When this blur is small against the detail, the ray tracing describes
the picture well. When it approaches the detail's size, expect a softer picture, and speckle
with a laser. It is an estimate of scale, not a simulation.

## Through the API

| Operation | What it does |
| --- | --- |
| `conditions.get`, `conditions.set` | the light conditions one optic is designed for |
| `study.parameters` | what a sweep can change for this project |
| `study.sweep` | a sweep {parameter, from, to, steps, or values / materials, quality, path, record} |
| `study.robustness` | the robustness analysis {quality, record} |
| `study.colour` | the colour analysis of the current design {quality, path, record} |
| `study.list` | the kept studies |
| `propagation.models` | the light models and the diffraction estimate |
| `design.images` {condition} | a multi-condition design's pictures under one light |

## Limits

- A multi-condition design shares one shaped face between the lights, and each picture uses
  part of the aperture. Two shaped faces, or a different optic per light, are not designed.
- Designs aim at a flat projection surface. A curved surface can be simulated (Step 3,
  Advanced) but not designed for.
- The custom material has no dispersion. Characterized resins with measured dispersion need
  entries in the optical engine's material catalogue.
- There is no saved library of your own light sources yet. A custom source is kept in its
  project.
