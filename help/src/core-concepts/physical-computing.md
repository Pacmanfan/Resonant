---
id: concepts.physical-computing
title: Physical Computing Studio
category: Core Concepts
order: 41
status: available
summary: Physical structures that process information - resonator networks that filter and separate bands, sources whose waves combine and cancel, a bistable element that thresholds and remembers - designed, run on the application's solvers, read through modelled sensors and compared with a digital reference.
keywords: [physical computing, wave computing, inverse design, interference, superposition, resonator network, filter, band separation, encoding, decoding, readout, calibration, digital reference, benchmark, numerical integrity, convergence, fidelity, threshold, memory, chaos, Lyapunov]
related: [concepts.adaptive-systems, concepts.sensors, concepts.sources]
---

A wave does not only carry information through a structure: the structure can transform it.
Two waves that meet add up, so a point in space computes a weighted sum. A resonator responds
to its own band, so it filters. A bistable element snaps when it is pushed hard enough, so it
thresholds and remembers. The **Physical Computing Studio** (**Panels > Physical Computing
Studio**) lets you design such a structure, run it on the application's own solvers, read it
as a sensor would and compare the result with what a conventional computation gives.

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
| study | the RAPN-1 reference study: every operation on every configuration, its checks and answers |
| full-wave | a resonator network's own geometry in the full-wave solver: the field and the cavities against the lumped network |

The views are drawn from the result's own numbers, in the order of the operation: the input, the
physical field, the network, the measured output, the decoded result, the digital reference and the
error. The **Provenance** page lists the design's key, the configuration's key and the request.

## The full-wave field

A **full-wave** run lays a Helmholtz network out in three dimensions - its cavities, the necks
between them, the mouths in a flat face - and computes the sound field of that geometry with the
full-wave solver, driven by a source above a mouth. The Studio plays the field in the 3D view on
the plane through the mouths or the plane through the necks (**Field** controls), and the cavity
views draw the full wave and the lumped network together, with a marker at the frame shown. A
plugged neck is closed in the grid; a lengthened neck is a sleeve into the cavity. Without a CUDA
device a request can name a recorded run of the same design, which the result then says.

**Demo R - Computing With Waves** in Demo Studio follows RAPN-1 through a whole computation.

## In the laboratory

A design can be measured in the Experimental Laboratory: its excitations as signals, a synthetic
acquisition when no hardware is attached (labelled synthetic), the network as the laboratory model
`computing.network-transfer`, calibration and validation on held-out data, and a workflow report
that labels every dataset and result.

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
