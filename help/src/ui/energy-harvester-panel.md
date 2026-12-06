---
id: ui.energy-harvester-panel
title: The Energy Harvester Workspace
category: User Interface Reference
order: 127
status: available
summary: Design an acoustic energy harvester in one workflow - its architecture, the incident sound, the structure and materials, the transducer and circuit, the simulation, the results with their visualization, optimization, validation and comparison - every number from the model and every result naming its revision.
keywords: [energy harvester, acoustic energy, Helmholtz resonator, piezoelectric cantilever, load, efficiency, available power, revision, presentation style, comparison]
related: [ui.electric-bell-panel, ui.electric-bell, concepts.accounting]
---

**Panels > Energy Harvester** is the workspace of an acoustic energy
harvester: incident sound, a collector, an optional acoustic structure, a
resonant cantilever with a piezoelectric layer, and an electrical load. The
device is one of nine replaceable stages, and the workspace follows the
engineering process in nine sections. Start with **Add Reference Device**
(REH-1: a Helmholtz resonator in a rigid wall with the cantilever in its
cavity's back wall), or pick a device the project keeps.

![REH-1 in the Energy Harvester workspace: the device, its results and one instant's values](../images/screenshots/energy-harvester-scene.png)

Every result names the device, its revision, the model fidelity and the
settings that computed it. The device and its revisions are saved with the
project, with the basis of every value (assumed, literature, measured,
derived).

## 1 Device Architecture

The nine stages - source, collection, structure, resonator, material,
transducer, load, conditioning, boundary - with the model that computes each
and its fidelity. To replace a stage, pick it, edit its form (JSON) and press
**Replace Stage**, for example `{"kind": "baffle"}` for the bare face in the
wall, or a duct, horn, resonator duct or layered structure. **Keep Revision**
records the device as it is now, with its parent revision and how it was
made. A revision is never overwritten.

## 2 Acoustic Environment, 3 Structure and Materials, 4 Transducer and Circuit

These sections hold the parameters of their stages, each with its unit and
the basis of its value. Edit a value in the **Value** column and press
**Apply Changes**: every edited value is applied as one undoable change
(**Edit > Undo**). Section 2 also shows what follows from the definition: the
incident level and intensity, the wavelength, the aperture, the available
power of a compact aperture and the largest effective area.

## 5 Simulation

The analysis:
- the steady state at one frequency (0: the source's);
- the frequency response with its power peaks;
- a band of plane-wave noise at a stated rms level;
- the response in time from rest;
- a load sweep;
- the coupled natural frequencies.

Choose the range and its points for sweeps and bands, and the model fidelity.
**Run** solves it.

## 6 Results

The result, with its provenance line, every power with its unit, and every
efficiency with what it is a ratio of. Below it, the chain's stages and the
joins between them, each with its balance.

**Compute Scene** calculates the visualization datasets of every domain - the
device's cutaway, the sound in front of the wall, the beam, the piezoelectric
layer, the electrical output and the energy flow - from one steady solution
at the device's power resonance. The **Style** sets how they are drawn:
- **Engineering:** units, axes and colour bars;
- **Analytical:** curves with their peaks and the formulas;
- **Material Science:** the layers, strain, stress and charge;
- **Cinematic:** a dark stage with fewer overlays and the deflection
  magnified by a stated factor.

The table gives each dataset's encoding and its physical meaning. Styles
never change what a dataset is.

**Show in Viewport** draws the dataset selected in the table in the 3D view,
in the frame of the device's scene objects:
- the sound pressure and the device's cutaway (the plane through the
  opening: wall, neck, cavity, the cantilever's layers) as colours;
- the air's velocity and intensity as arrows;
- the beam's displacement as arrows magnified to a quarter of the beam, at
  the instant it is largest. The status line gives the factor and that
  instant.

Hide the device's solid objects in the Scene panel to see the cutaway inside
them. Curves (along the beam, against frequency) stay in the panel's plots,
and the two collector pressures in its table. A plane shown for another
device replaces the one on the same place.

The **Instant** slider selects a phase of the steady state. The table below
shows every domain's value at that instant from the same solution, and the
time averages of the powers.

## 7 Optimization

**Add Load and Tuning Problem** adds a problem to the **Optimization** panel:
the load and, behind a Helmholtz resonator, the cavity's length, for the most
load power. The lumped model's validity is always a required constraint.
Configure variables, objectives and constraints, run it, and look at its
sensitivity and robustness there. This section lists each run of a harvester
problem with its candidates in the order evaluated.

## 8 Validation

**Check Conservation** runs the device's own diagnostics:
- the energy balance against its tolerance;
- missing pathways and double counting;
- intervals and units;
- negative dissipation;
- the solver's stability.

Each check states where its tolerance comes from. A result that fails one is
not presented as a validated design result.

## 9 Comparison

Tick the project's other devices and revisions and press **Compare**. Each is
evaluated under its own incident wave over the simulation's range, at its own
power resonance. The comparison gives the load power, the useful bandwidth,
the overall efficiency and the mass. The gain over the selected device is
factored stage by stage: availability, collection, coupling, conversion,
delivery.
