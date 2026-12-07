# Designing a diffractive surface

A diffractive surface steers light with a microstructure: grooves or steps a few micrometres
wide whose height changes the light's phase. Light leaving it interferes with itself and goes
where the structure sends it: into the orders of a grating, into several equal beams, to a
focus like a lens, into a vortex with a dark core, into a shape of your choosing, or into a
picture (a computer-generated hologram). LumaForge designs such a surface, calculates what it
really does with the wave optics of the shared optical engine, and tells you whether and how it
could be made.

Start one from the home screen (**Diffractive Surface**) or with **File > New Diffractive
Surface** (Ctrl+Shift+N). A hologram starts from the home screen's **Computer-Generated
Hologram** or **File > New Computer-Generated Hologram**: the same workspace, opened at the
picture. The design opens in its own workspace: the steps on the left, the
current step on the right, **Back** and **Next** at the bottom. Every change is part of the
project at once (save it with **Save**); every number and picture comes from a calculation.

## The steps

### 1 · Goal

What should the light do?

| Goal | What it makes |
|---|---|
| **Create a grating** | Light bent into one direction: a blazed grating whose first order leaves at the angle you set. |
| **Focus light** | A flat lens: a Fresnel zone plate that brings parallel light to a focus. |
| **Split a beam** | Two or three beams of equal power from one, at the angle you set between them. |
| **Make a vortex beam** | A spiral phase plate: the light leaves with a phase that turns around the axis as many times as you choose (its topological charge), with a dark core and a bright ring. |
| **Shape a beam** | A phase element found by inverse design that turns the beam into a ring, a top hat, a rectangle, a line or a grid of spots in a lens's focal plane. |
| **Generate an image** | A phase hologram whose light draws a picture (a portrait, the moon, a symbol, your text or your image) in a lens's focal plane. |
| **Create a hologram** | A computer-generated hologram with its type: phase only (a relief), complex (a modulator of amplitude and phase) or amplitude only (a grey mask), its picture in a lens's focal plane or at a distance without a lens. |
| **Two pictures, one surface** | One phase relief that shows one picture under one condition and another under a second: the light at two angles, at two wavelengths, or in two planes. |
| **Colour from structure** | The colour a microscopic grating (or a thin film) makes under sunlight, an LED or a lamp, computed from its spectral response, beside the pigment that matches it. |
| **Define a custom optical target** | A structure of your own (a linear, blazed, crossed, concentric or radial grating) and what it does. |

### 2 · Light

For colour from structure this step is skipped: its light (a broadband source) is chosen with
its conditions. Otherwise a source preset (a red He-Ne or laser-pointer laser at 633 nm, green 532 nm, blue 450 nm,
near-infrared 850 nm) or a wavelength of your own; a plane wave (an expanded, collimated beam)
or a Gaussian beam with its radius; and the angle of incidence. A diffractive surface is
designed for one wavelength: at another, its angles follow the grating equation and its
efficiency drops (see the Optical Playground).

### 3 · Conditions

The goal's own numbers and the element's size:
- a grating: the first order's angle;
- a focus: the focal length;
- a beam splitter: the number of beams and the angle between them;
- a vortex: the topological charge (−20 to 20, not 0; negative turns the other way) and the
  focal length of the lens that shows it;
- a shaped beam: the shape and its sizes in the lens's focal plane (a ring's radius and width,
  a disc's radius, a rectangle's width and height, a line's length and width, or the spots'
  number, spacing and diameter), and the lens's focal length. A new shape starts at a size the
  focal plane holds;
- a picture or a hologram:
  - **the picture**: text (up to 24 characters), the built-in portrait, the full moon, a star, a
    heart, an arrow, the lens logo, or an image file (**Choose an image...**). The file's grey
    levels are read into the design, so the project does not depend on the file;
  - its **size** and **centre**, as shares of the window the hologram draws in. The window's
    width is stated: λf/dx in a lens's focal plane, λz/dx at a distance. Off the axis, the light
    a wrong wavelength or depth leaves undiffracted misses the picture;
  - for a hologram, **its type** and **where the picture forms** (a lens's focal plane, or at a
    distance without a lens, with that **distance**: chosen, it starts at the nearest distance
    the cells allow). An amplitude hologram's picture is moved into a quadrant, clear of its
    twin;
- a custom structure: the structure and its period. Under
**Advanced conditions**: transmission or reflection, the material (its dispersion converts the
phase to a height), the number of height levels (2, 4, 8, 16 or a continuous relief) and the
surrounding medium's index. For a shaped beam, also the design algorithm (both in turn, the
recommended choice; the iterative Fourier transform; or the adjoint gradient) and the number of
the element's cells (64, 128 or 256 a side). A phase hologram has the same algorithm and cells,
and its **starting phase**: smooth (less speckle, the default) or random (a diffuse hologram).
A complex or an amplitude hologram has no levels: it is a modulator or a mask, not a relief. A
value the design cannot take is refused with the
reason. For example, a vortex plate of 2 levels is refused: it sends equal light into the
charges l and −l.

Two pictures, one surface:
- **What changes**: the light's angle (one picture for each of two lights, in a lens's focal
  plane), the colour (one picture for each of two wavelengths, at least 2 % apart) or the
  distance (one picture in each of two planes without a lens, at least 5 % apart);
- **Second picture** (and its text): the picture the second condition shows; the first is the
  picture above;
- **Angle between the lights**, **Second wavelength** or **Second plane**. The step states the
  range of angles the element can separate: below it the two pictures overlap in the far field,
  above it a picture would need light beyond the angles the cells can send. Both limits are
  refused with their numbers.

Colour from structure:
- **Colour from**: a grating (diffraction, like a hologram foil or a CD) or a thin film
  (interference, like a soap bubble);
- a grating's **Grating period**, **Groove direction**, **Groove profile** (sinusoidal, binary,
  blazed) and **Relief depth**; a film's **Film thickness**; the **Coating** material;
- **Light**: sunlight, a white LED, a halogen lamp (each a spectrum from the engine);
- **Light from**, **Seen from** and **Source size**: where the light comes from, where you look
  from and how large the source looks (the sun 0.27°).

### 4 · Structure

The structure LumaForge recommends and why, with the share of the light scalar theory expects
where the goal wants it:

- a **grating** becomes a blazed grating whose period follows from the grating equation,
  quantized to the levels you chose (scalar theory: sinc²(1/L) of the light in the first order,
  81 % at 4 levels, 95 % at 8);
- **two beams** become a binary phase grating of depth π (the straight beam cancels; 81 % in the
  two first orders); **three beams** a binary grating whose depth makes the three orders equal;
- **focus** becomes a Fresnel zone plate with the levels you chose;
- a **vortex** becomes a spiral phase plate (a radial grating of l blazed sectors of 2π), whose
  thickness winds around the centre once or l times. On L levels, sinc²(1/L) of the light
  carries the charge;
- a **shaped beam** becomes an inverse-designed phase element. Its phase is computed when you
  calculate (step 5), and kept in the project with the problem it was designed for. A change to
  the light, the lens, the shape, the levels, the cells or the algorithm asks for a new design;
- a **picture** or a **hologram** becomes a computer-generated hologram (phase only, complex or
  amplitude only), computed when you calculate and kept like a shaped beam's phase. A change to
  the picture, its place, the light, the lens or distance, the levels, the cells, the type or the
  algorithm asks for a new design;
- a **custom** structure is yours: LumaForge only calculates it.

**Validity and what to watch** gives the structure's notes: how its finest period compares with
the wavelength (scalar theory needs periods of several wavelengths) and what each primitive is.

### 5 · Simulate

Entering the step calculates the design: a quick preview on a coarser grid first, then the full
calculation. The structure's transmission is sampled on a grid and the light carried by the
engine:

- a **periodic structure** (a grating, a beam splitter) is calculated over whole periods: the
  power of each order is the Fourier coefficient of the sampled transmission, exact for that
  sampled structure, shown beside scalar theory's closed form;
- a **focusing structure** is calculated over its whole aperture: the field is propagated along
  the axis (the angular spectrum), the focus found where the light is brightest, and the field
  propagated to it; the spot is compared with the diffraction limit and the light in it with the
  zone plate's scalar efficiency;
- a **vortex plate** is calculated over its aperture and brought to the focal plane of an ideal
  lens. The topological charge is read off the computed light (the phase steps around the
  bright ring, summed), together with the darkness of the core and the share of the light in
  each charge. The ring's radius and profile are compared with the Hankel transform of the
  beam through the plate, including the staircase's other charges on L levels;
- a **shaped beam** is designed first: the optimizer's fast model, then the phase on its levels.
  The finished element is then propagated independently: each cell is a flat pixel, the window
  is padded, and the engine's lens transform is used. The page shows the share of the light in
  the shape, the RMS error and the correlation with the requested shape, the uniformity, the
  speckle contrast, where all the energy went, and the cost of the levels. The views show the
  requested light, the computed light, their difference (blue below, red above), the
  convergence and the energy;
- a **picture** or a **hologram** is designed first. A phase hologram uses Gerchberg-Saxton, the
  adjoint gradient or both, then its levels. A complex or an amplitude hologram is computed
  directly. The finished element is then reconstructed independently, in the lens's focal plane
  or by a Fresnel propagation to its distance. The reconstruction shown is that propagated
  light, never the picture. The page shows:
  - the correlation with the picture, the share of the light in it, the RMS error, the
    uniformity and the speckle contrast;
  - where all the energy went, including what a complex or an amplitude element absorbs;
  - the views: the picture, the phase, the relief (or the element's amplitude), the
    reconstruction, the error map, the convergence and the energy;
  - the **sensitivities**: the correlation and efficiency as the wavelength changes by ±9 %, as
    the observation plane moves by ±1.5 depths of focus, and (for a relief) as its depth is 0.7
    to 1.3 of the design's;
- **two pictures on one surface** are designed together: one phase for both conditions,
  found by a joint iterative Fourier transform and refined by a gradient on both pictures at
  once. The finished relief is then propagated once under each condition, independently of the
  design, and each picture is compared with what the same surface shows under the other
  condition. Each condition is also designed alone, so the page can show what sharing the
  surface costs: the correlation and the share of the light under each condition, beside the
  lone designs' figures, and how far apart the two pictures are (the correlation with the other
  picture);
- **colour from structure** is computed from the structure's spectral response. For a grating,
  each wavelength's orders by the grating equation, with their efficiencies from the scalar
  thin-element model. For a film, its reflectance from the layered-media solution (thin-film
  interference). The response is integrated over the light's spectrum and the source's and
  viewer's discs of directions, and turned into a colour by the CIE 1931 functions. The page
  shows the colour seen from your angle, the colour as the surface turns, the hue's change with
  the angle, and a pigment with the same colour at the design angles, which does not change. A
  grating's efficiencies are checked against the wave engine's propagation of its period;
- any **other structure** is calculated over its aperture: its far field (where the light goes)
  from the field's angular spectrum.

The page shows the summary (the share of the light where the goal wants it, against scalar
theory or the goal's reference), the phase, the relief, the orders, the focus, the vortex or
the shaped light, and for a periodic structure a table of the strongest orders with their
angles, their computed efficiencies and scalar theory's. **The model and its
limitations** says what was assumed: a thin element (the light's phase changed in one plane),
scalar diffraction (no polarization), the sampling, and when the period is too close to the
wavelength for scalar theory to be trusted.

### 6 · Process

The process the surface would be made with. Each is a generic template of its family (fiber,
UV, CO2 and ultrashort-pulse lasers, photolithography, greyscale lithography, two-photon
additive manufacturing, diamond turning): its smallest feature and gap, deepest relief, depth
resolution, steepest wall, largest part and levels, each labelled **nominal** (an order of
magnitude of the family) or **demonstrated** (shown on a real machine; none of the templates
is). **Fabrication Engineering...** opens the window of your own machine: its device profile,
the material, its calibration, the replication chain and the job
([FABRICATION_ENGINEERING.md](FABRICATION_ENGINEERING.md)).

### 7 · Feasibility

**Assess the feasibility** checks the design's relief against the process and simulates the
relief **as the process would make it** - steps narrower than the process resolves closed, a
continuous relief averaged over the process's smallest feature and rounded to its depth
resolution, walls no steeper than the process cuts (a flank left at the foot of each step), the
depth clipped to the deepest the process reaches - with the same model and on the same grid as
the ideal relief. More levels than the process makes is a failed check, not a changed relief.
The result:

- the classification: **feasible**, **feasible with reduced optical performance** (every limit
  met but the as-made relief loses more than 5 % of the light), **experimental** (beyond what
  the process has demonstrated but within its nominal limits), **not supported** (a limit
  failed) or **insufficient data** (a limit unknown);
- the figure of merit of the ideal and of the as-made relief, computed, and what the process
  changes;
- the two reliefs side by side, and where the process changes the relief: a signed map of the
  relief as made minus as designed, in nm, with the share of the samples it changes;
- every check: what the relief needs, the process's limit and its basis, and the result;
- the processes of the library that could make it instead.

### 8 · Geometry

The relief as it would be made at the design wavelength, inspected (its depth, levels, narrowest
feature and gap), and written into a folder:

- a **height map**: a 16-bit greyscale PNG with a sidecar `.png.json` giving the height of
  grey 0 and 65535, the pixel pitch and the levels;
- the **heights as a table** (CSV, metres);
- **one mask per level** (black and white PNGs, for lithography);
- a **solid** relief on a base (binary STL).

A periodic structure is written as a tile of whole periods, repeated over the element. A shaped
beam's or a phase hologram's element is written with each of its cells a flat pixel. A complex or
an amplitude hologram is a modulator or a mask, not a relief: its relief, its feasibility and its
geometry are refused with that reason: LumaForge judges, prepares and exports reliefs only, and
a mask's feasibility and geometry are not provided.

### 9 · Experiment

Step 9 (or **Laboratory...**) opens [the Laboratory](LABORATORY.md): an experiment created from
this design keeps it with its forward simulation's prediction (its orders, figures and pictures);
the part made, the files measured on the bench and their analysis against the prediction (the
orders found and the grating's period, a beam's profile, a focus scan, a reconstruction with its
error map) are recorded with it, every change a new revision. Calibration runs of the machine
start there too.

## The Advanced Workspace

**Advanced...** (or **Design > Advanced Workspace...**) opens
[the Advanced Workspace](ADVANCED_WORKSPACE.md), the element in detail. It shows every parameter
of the design, the element plane with its relief in 3D, the angular spectrum, a propagation with
your own method, padding and grid and the engine's checks, the focal region, the material's
dispersion, the fabrication limits, the inverse design's algorithm, iterations, cells, start and
seed, and the measured figures of the design's experiments.

## What it does not do yet

- A design is for one wavelength and one angle of incidence, except two pictures on one
  surface (two conditions: two angles, two wavelengths or two planes). Three or more conditions
  are not designed. With 64 cells a side, speckle limits each picture's correlation to about
  0.8; a lone design reaches about 0.85 to 0.9, and the simulation states the difference.
- Colour from structure computes a grating's or a free-standing film's colour; a film on a
  substrate is not computed (the layered-media solution takes no substrate half-space).
- The focus, vortex and shaped-beam goals are calculated at normal incidence.
- A shaped beam is designed for one output plane, the lens's focal plane. A hologram is designed
  for one plane, one wavelength and one angle; two pictures in two planes are the two-pictures
  goal. Hybrid input-output phase retrieval is listed and not implemented.
- A Fresnel hologram forms its picture no nearer than N dx²/λ / (1 − 2s), where s is how far
  the picture reaches from the axis as a share of the window. Its cells must carry the
  frequencies of the light running from the element's edge to the picture's far side. The
  refusal names that distance. On 256 cells over 6 mm, the pixels fail the paraxial check at
  every distance: use the lens plane.
- Scalar, thin-element optics: below a few wavelengths of period the orders' directions stay
  exact but their efficiencies are approximate; a rigorous (vector) calculation is not part of
  this version.
- The process templates are generic orders of magnitude, nothing demonstrated; nothing has been
  made. Your own machine, its material and its calibration are judged in Fabrication Engineering
  ([FABRICATION_ENGINEERING.md](FABRICATION_ENGINEERING.md)).

## Automation

Every step is an operation of the service ([The service interface](API.md)): `project.new
{kind: "diffractive"}`, `diffractive.get` and `diffractive.set` (the design), `diffractive.goals`,
`diffractive.structures`, `diffractive.recommend`, `diffractive.algorithms` (the inverse-design
algorithms, initial phases and shapes), `hologram.algorithms` (the hologram's algorithms, types,
planes and built-in pictures), `hologram.picture` (an image file read into a picture),
`diffractive.design` (designs a shaped beam's phase or a hologram and keeps it in the project;
`project.new {kind: "hologram"}` starts a hologram), `diffractive.simulate`, `diffractive.relief`
(with `directory`, the export), `fabrication.processes` and `fabrication.feasibility`. The
Advanced Workspace adds `diffractive.element`, `diffractive.spectrum`, `diffractive.propagate`,
`diffractive.focalRegion` and `materials.dispersion`. The workspace calls the same calculations.
