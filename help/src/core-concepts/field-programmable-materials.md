---
id: concepts.field-programmable-materials
title: Field-Programmable Materials
category: Core Concepts
order: 43
status: available
summary: Materials whose stiffness, damping or strain is set by an electrical control through a stated physical mechanism - their mechanisms, states, electrodes and solved control fields, the property maps they produce, the wave fields those change, inverse design, transitions and validation.
keywords: [field-programmable, piezoelectric, shunt, electrode, control field, stiffness map, anisotropy, wave, inverse design, transition, uncertainty, automation, lens, EPEWL-1, gradient index]
related: [concepts.programmable-structures, concepts.material-state, opt.inverse-design, ui.visualization-workspace]
---

A field-programmable material changes how it behaves when an electrical
control changes: a piezoelectric layer strains when a voltage is applied
across it; a piezoelectric patch whose electrodes are closed by a circuit
becomes stiffer or lossier. **Field-Programmable Materials** (**Panels >
Field-Programmable Materials**) follows the whole chain: the control input
changes the material, and the material changes the wave field.

Nothing changes with a field unless a stated physical mechanism relates them.
Two mechanisms are implemented (piezoelectric strain and prestress, and the
shunt-dependent stiffness and damping); the others are listed with what they
still miss. Every result is a **simulation** of the stated models.

## The sections

* **Mechanism** - the families and their mechanisms; the material's
  constitutive model, state variables, operating range and fidelity; one
  cell's response, with where each control lies in the operating envelope.
* **States** - configurations of the cells: all alike, cell by cell, by
  areas, graded along a field, or from the solved field. Their property maps,
  and states saved as commanded states.
* **Electrodes** - the electrodes, the channels they drive and the voltages
  applied; **Segment per cell** gives every cell its own electrode and
  channel.
* **Field and properties** - the control field solved from the electrodes,
  with its energy check; the datasets shown in the viewport. Each lies where
  its region is in the scene, just above the region's object (the plate's wave
  over the plate), and a colour map you show hides the studio's earlier layers
  it covers; they stay in the layer list.
* **Simulation** - the coupled chain into the plate's wave field, the
  comparison with a baseline, and a frequency sweep that runs as a job you can
  cancel. **Lens study EPEWL-1** runs the reference application on the
  selected region (see below).
* **Inverse design** - an optimization that chooses each cell's state for a
  wave-field objective; the best design saved as a commanded state.
* **Transitions** - the change between two states, a channel's step through
  its drive, and the energy and power of cycling.
* **Validation** - calibration, parameter uncertainty, operating limits and
  validation status; a Monte Carlo spread of a property.

Every change is one step you can undo. A value beyond a hard limit or a
mechanism without a model is refused, never extrapolated.

## Automation

The same operations are available from Python through
**FieldProgrammableMaterialService**, with long evaluations as jobs. MCP tools
for AI assistants are not offered yet.

Open `examples/fpcm/programmable-plate.resonant` to start: a segmented
actuator strip and a lens of shunted patches on an aluminium plate.

## The reference application: an electrically programmable lens

`examples/fpcm/epewl-1.resonant` holds EPEWL-1, an elastic-wave lens made of
14 x 12 piezoelectric patches on a 1 mm aluminium plate. Each patch's
electrodes are closed by a short, a capacitor or an open circuit - that is the
electrical control - and the shunt makes the patch slightly stiffer or softer.
A gradient of shunts across the patches bends a flexural wave towards a focus.

Select the region `epewl-lens` and press **Lens study EPEWL-1 (job)** in the
Simulation section. The study calculates everything: the field with every
patch shorted (the baseline), two electrical configurations whose lens axes
differ by 30 mm, where each focuses and how much more energy it gathers than
the baseline, how far the focus moves when the control changes, the energy the
control needs, and why driving the patches with a voltage instead (prestress)
would change the wave about a hundred times less. The plot shows the energy
across each focus against the baseline's.

The lens is honest about its limits: the patches change the wave's speed by
only about 4 %, so the focus is gentle (less than twice the baseline's energy)
and long. Everything is a simulation with illustrative values; nothing is
measured.

## Measuring a field-responsive material

The **Experimental Laboratory** compares a material's measured response with
its model: the strain or prestress over the voltage, a shunted layer's stress
or loss over frequency, and a channel's voltage after a switching step. A
calibration estimates the material's own constants (such as d31) and, when
applied, creates a calibrated copy of the material beside the original; the
copy is called validated only when other, measured data confirm it. Loops,
drift over many cycles and temperature changes are characterized against the
model, which has none of them. Without samples, the studio writes synthetic
files that say so in their header; they test the method, not the material.

## Demo S

**Demo S - A Material That Changes Its Mind** runs through the whole chain on
`epewl-1.resonant`: a fixed material, the patches and their electrodes, the
control field, the state of every cell, the stiffness it gives, the wave and
its energy, a second configuration and the comparison with the baseline.
