# Designing a diffractive surface

A diffractive surface steers light with a microstructure: grooves or steps a few micrometres
wide whose height changes the light's phase. Light leaving it interferes with itself and goes
where the structure sends it: into the orders of a grating, into several equal beams, to a
focus like a lens, into a vortex with a dark core, or into a shape of your choosing. LumaForge designs such a surface, calculates what it really does with the
wave optics of the shared optical engine, and tells you whether and how it could be made.

Start one from the home screen (**Diffractive Surface**) or with **File > New Diffractive
Surface** (Ctrl+Shift+N). The design opens in its own workspace: the steps on the left, the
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
| **Define a custom optical target** | A structure of your own (a linear, blazed, crossed, concentric or radial grating) and what it does. |

The goals of later phases are listed with the phase that brings them: generating an image and
creating a hologram (phase 4), angle-dependent effects and structural colour (phase 5).

### 2 · Light

A source preset (a red He-Ne or laser-pointer laser at 633 nm, green 532 nm, blue 450 nm,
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
- a custom structure: the structure and its period. Under
**Advanced conditions**: transmission or reflection, the material (its dispersion converts the
phase to a height), the number of height levels (2, 4, 8, 16 or a continuous relief) and the
surrounding medium's index. For a shaped beam, also the design algorithm (both in turn, the
recommended choice; the iterative Fourier transform; or the adjoint gradient) and the number of
the element's cells (64, 128 or 256 a side). A value the design cannot take is refused with the
reason. For example, a vortex plate of 2 levels is refused: it sends equal light into the
charges l and −l.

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
is). Your own machine's characterized profile arrives with the fabrication phase.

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
- the two reliefs side by side;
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
beam's element is written with each of its cells a flat pixel.

### 9 · Experiment

Recording what was made and measured, and comparing it with the prediction, arrives with phase 7.

## What it does not do yet

- It designs for one wavelength and one angle of incidence; broadband and several conditions
  arrive with phase 5.
- The focus, vortex and shaped-beam goals are calculated at normal incidence.
- A shaped beam is designed for one output plane, the lens's focal plane. Holograms arrive with
  phase 4.
- Scalar, thin-element optics: below a few wavelengths of period the orders' directions stay
  exact but their efficiencies are approximate; a rigorous (vector) calculation is not part of
  this version.
- The process templates are generic orders of magnitude, nothing demonstrated; nothing has been
  made. Feasibility against your own characterized machine arrives with phase 6.

## Automation

Every step is an operation of the service ([The service interface](API.md)): `project.new
{kind: "diffractive"}`, `diffractive.get` and `diffractive.set` (the design), `diffractive.goals`,
`diffractive.structures`, `diffractive.recommend`, `diffractive.algorithms` (the inverse-design
algorithms, initial phases and shapes), `diffractive.design` (designs a shaped beam's phase and
keeps it in the project), `diffractive.simulate`, `diffractive.relief`
(with `directory`, the export), `fabrication.processes` and `fabrication.feasibility`. The
workspace calls the same calculations.
