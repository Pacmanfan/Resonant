---
id: concepts.physical-computing
title: Physical Computing Studio
category: Core Concepts
order: 41
status: available
summary: Physical structures that process information - resonator networks that filter and separate bands, sources whose waves combine and cancel, a bistable element that thresholds and remembers - designed, run on the application's solvers, read through modelled sensors and compared with a digital reference.
keywords: [physical computing, wave computing, material programming, Demo T, calibration, studio modules, transfer function, export, provenance, inverse design, interference, superposition, resonator network, filter, band separation, encoding, decoding, readout, calibration, digital reference, benchmark, numerical integrity, convergence, fidelity, threshold, memory, chaos, Lyapunov]
related: [concepts.adaptive-systems, concepts.sensors, concepts.sources]
---

A wave does not only carry information through a structure: the structure can transform it.
Two waves that meet add up, so a point in space computes a weighted sum. A resonator responds
to its own band, so it filters. A bistable element snaps when it is pushed hard enough, so it
thresholds and remembers. The **Physical Computing Studio** (**Panels > Physical Computing
Studio**) lets you design such a structure, run it on the application's own solvers, read it
as a sensor would and compare the result with what a conventional computation gives.

![The Physical Computing Studio with its modules and a programmable two-cavity network](../images/screenshots/physical-computing.png)

Every result says what kind of computation it is: **simulated** (a full-wave solver),
**reduced-order** (a lumped or analytical model, with the effects it leaves out), **digital**
(the reference), **hybrid** (a physical part and a digital part), or **physical** (measured on
hardware - only with the measured data named). Nothing in the studio is a manufactured physical
computer.

## A design

A design holds, as one JSON document checked against the catalog:

- the **task**: what is to be computed, without any device - its representations and operations;
- the **devices**: physical networks of nodes (resonators, cavities, sources, field points) and
  couplings (springs, dampers, necks, free-field paths), with input and output channels and the
  encodings each device declares;
- **configurations**: values, switched couplings and channels in use, each with a content key;
- encodings, excitations, **readouts** (sensors with noise, bandwidth, quantization, calibration),
  noise and uncertainty models, references and **benchmarks**.

Press **Example** for the catalog's small design (illustrative numbers), **Validate** to check it
(each issue names its place), and **Keep** to store it in the project.

## The modules

The list on the left of the Studio holds its modules, each a view of the same design: **A** the
task, **B** the physical architecture, **C** material programming, **D** input encoding, **E**
physical simulation, **F** readout and decoding, **G** the digital reference, **H** benchmarking,
**I** configuration comparison, **J** experimental validation and **K** provenance. A module shows
its objects as a table and its part of the design as text: **Apply to design** writes your change
into the design and checks the whole design again. **Prepare request** puts one of the module's
request kinds, filled in for your design, on the Run page. **Open** raises the application's own
editor the module works with - the scene and properties, the material library, the Material State
panel, the resonators of the Acoustics panel, the unit cells of the Mechanics panel, the
Programmable Structures panel, the Laboratory. The architecture module imports a network from
another design or project file; the material programming module makes a configuration from a
programmable structure's saved configuration; the validation module plans a laboratory study for a
kept design.

Open the example project **programmable-resonator** (`examples/computing`) to see material
programming: a resonator stands on two piezoelectric strips whose shunt - open, short or a
capacitor - sets their stiffness. Its project keeps the field-programmable materials the design
refers to, and every request on it is computed through them.

## Run it

Choose a request kind on the **Run** page and press **Run**:

| Kind | What it computes |
|---|---|
| operation | one operation on one configuration: encoded inputs, the physical response, the decoded output, the digital reference and the comparison |
| benchmark | references with their provenance, accuracy, noise through the readout, tolerances, distinguishable levels with the dynamic range, and cost inside a stated system boundary (a digital system is compared only inside an equivalent boundary) |
| integrity | the numerical integrity of a configuration's model - convergence, time step, frequency resolution, boundary, mesh, dispersion, energy, phase, stability, settling, sampling, material state - each verified, failed, assumed or not applicable with the reason |
| compare | one operation on several configurations of one structure |
| topology | the physical graph with the model's coupling coefficients |
| transition | a change of configuration by an actuator: parametric work, settling and measurement time |
| characterize | the states, loop, threshold, noise tolerance and chaos of a nonlinear element |
| field | the pressure field of a free-field device on a plane |
| study | `rapn-1`: the RAPN-1 reference study, every operation on every configuration with its checks and answers; `papn-1`: the PAPN-1 study of a programmed network, each operation through the whole chain from the material state to the error and its uncertainty |
| full-wave | a resonator network's own geometry in the full-wave solver: the field and the cavities against the lumped network |
| program | a configuration's material programming: each cell's shunt, its material state and its stiffness, then each element's parameter and the network's response |
| transfer | the transfer function of a configuration from one input to one output |
| encode | the waveforms an encoding makes of values, or an excitation's signals |
| material-encoding | values carried by a material state and read back, with their error and uncertainty |
| reference | the operation's conventional digital reference, labelled as such |
| decode | recorded samples decoded, carrying the label you give them |
| nonlinear-response | a nonlinear network over frequency and drive: jumps, hysteresis, the range where it still behaves linearly, coupled modes, which state it reaches, noise and chaos - and which nonlinear operations are offered and which are not |
| programmability | what a device's programmable materials can change - stiffness, damping, resonances, coupling paths, supports - with the ranges, and what they cannot |
| operation-profile | an operation on a device: what it needs, what each configuration actually performs, and whether the materials can reach it |
| switching | a sequence of configurations, checked to give the same response each time it returns, with each switch's cost and transient |
| adaptive | a controller following a changing drive by switching material states: lock, settling, cost and stability (a hybrid computation) |

The views are drawn from the result's own numbers, grouped by the stages of the computation: the
input, the physical field, the network, the measured output, the decoded result, the digital
reference and the error - and, for a programmed design, the electrical control, the material state
and the constitutive response before the network. Choose a stage to see its views. The
**Provenance** page keeps every run of the session with its keys, revisions, material revisions,
solver settings and computation records, and exports the selected run as JSON or CSV.

## The full-wave field

A **full-wave** run lays a Helmholtz network out in three dimensions - its cavities, the necks
between them, the mouths in a flat face - and computes the sound field of that geometry with the
full-wave solver, driven by a source above a mouth. The Studio plays the field in the 3D view on
the plane through the mouths or the plane through the necks (**Field** controls), and the cavity
views draw the full wave and the lumped network together, with a marker at the frame shown. Each
plane keeps one colour scale for the whole run, topped at the pressure that only one sample in a
thousand exceeds: the cells at the source itself, much louder than anywhere else, are drawn at the
end of the scale rather than making every wave pale. A run's views appear on the Run page, which
comes to the front when the run has views. A view's curves are drawn as its note describes them:
lines, points, and dashed lines for a tolerance, a bound or a reference. The legend keeps clear of
the values: it goes to a free corner, or the range is raised at the top to make room. A
plugged neck is closed in the grid; a lengthened neck is a sleeve into the cavity.

A piston between two cavities is a disk of rigid cells in a short bore, moving on its suspension
as the pressure on its two faces pushes it. A programmed piston gets the stiffness of its material
state before the run. Each piston has a view of its displacement over the run (**Piston p1**, ...),
with the same marker. A cavity given only by its volume is drawn as a closed cylinder that holds it.

Without a CUDA device a request can name a recorded run of the same design, which the result then
says.

**Demo R - Computing With Waves** in Demo Studio follows RAPN-1 through a whole computation.

## In the laboratory

A design can be measured in the Experimental Laboratory: its excitations as signals, a synthetic
acquisition when no hardware is attached (labelled synthetic), the network as the laboratory model
`computing.network-transfer`, calibration and validation on held-out data, and a workflow report
that labels every dataset and result.

A programmed design is measured through its material state. The laboratory estimates the material's
own parameters - its modulus, its piezoelectric coefficient, its permittivity - and never the
stiffness a material state gives. Applying a calibration changes nothing you made: it adds a
calibrated copy of the material, and a device and configuration that use it, beside the originals.
A calibrated model counts as independently validated only after a validation on a run the
calibration did not use has passed.

## Demo T

**Demo T - The Programmable Physical Computer** in Demo Studio follows a band-pass filter through
two air cavities joined by a piston whose suspension is two piezoelectric strips. Opening or
short-circuiting the strips' electrodes changes their stiffness, and the band the piston passes moves:
the same network computes a different filter. It ends with PAPN-1 in the full-wave solver: a tone
plays through its cavities and pistons with every strip open, then with every strip shorted, and the
combining cavity fills only when the strips are open. Everything is computed; both networks are
designs and have not been built.

## Inverse design

To find a configuration that performs an operation, open the **Optimization Studio** and start
from the template *Physical computing: material states for an operation*. The optimizer changes
only what can be built or commanded - each programmable cell's shunt and its capacitance on the
device's capacitor bank, the strips' orientation, resonator and coupling parameters, couplings and
boundary springs built or left out, a mouth flanged or not, the channels used - and every candidate
is computed from its material state through the network to the operation and its reference. It
never sets an output or a transfer function. The figures to optimize include the error against the
reference, the bandwidth, the signal-to-noise ratio, the size, the switching time, the robustness,
the repeatability and the manufacturing and readout complexity; several at once give a Pareto
front, and stated tolerances give a robust design. The operation's feasibility on the device is
checked first.

## What to keep in mind

- An inverse-designed configuration is a prediction of the model, not a tested device; a voltage
  is not one of its variables, because no implemented mechanism programs a network element by a
  voltage.
- A combination gets the weights the physics gives, not the ones it asks for: the result shows both.
- A resonance makes the response larger, never the energy: every run reports its energy balance.
- A correlation of physical outputs is digital analysis of physical measurements, not a physical
  correlator.
- No speed or energy advantage is claimed without stated figures inside a complete system boundary.
- RAPN-1 is a design: nothing in the Studio or in Demo R is a measurement of a built network.
- PAPN-1 (`examples/computing/papn-1.resonant`) is a design too. Its pistons' suspensions are shunted
  piezoelectric strips, and their stiffness is computed from the material and then given to the
  network: the network does not act back on the material.
- Every programmed element is shunt-controlled: a passive shunt applies no field, so the Studio shows
  each cell's shunt rather than a field.
