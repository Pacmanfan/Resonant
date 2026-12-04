---
id: concepts.field-programmable-materials
title: Field-Programmable Materials
category: Core Concepts
order: 43
status: available
summary: Materials whose stiffness, damping or strain is set by an electrical control through a stated physical mechanism - their mechanisms, states, electrodes and solved control fields, the property maps they produce, the wave fields those change, inverse design, transitions and validation.
keywords: [field-programmable, piezoelectric, shunt, electrode, control field, stiffness map, anisotropy, wave, inverse design, transition, uncertainty, automation]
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
  with its energy check; the datasets shown in the viewport.
* **Simulation** - the coupled chain into the plate's wave field, the
  comparison with a baseline, and a frequency sweep that runs as a job you can
  cancel.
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
