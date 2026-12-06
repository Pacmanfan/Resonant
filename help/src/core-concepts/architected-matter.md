---
id: concepts.architected-matter
title: Architected Matter: Organizing Materials for a Function
category: Core Concepts
order: 34
status: available
summary: Describe how the matter of a part is organized - regions, layers, graded properties, orientations and the interfaces between them - and let the solvers say what that organization does, what may fail and whether it can be made.
keywords: [architected matter, functional region, layer stack, interface, graded material, orientation, anisotropy, piezoelectric, contact resistance, delamination, manufacturability, energy converter, 3D view, STEP, STL, CAD, editor]
related: [concepts.materials, concepts.multiscale, concepts.accounting, exp.laboratory]
---

A part is more than a material and a shape. A beam with a bonded piezoelectric
plate, a turbine wall with a ceramic coating, or a plate graded from metal to
ceramic each works because of how its matter is **organized**. The **Matter**
panel (**Panels > Matter**) holds that organization as an *architecture*. Open a
project in `examples/matter` to see one.

![AP-1's layers and graded lattice core in the Matter panel](../images/screenshots/architected-matter-panel.png)

## What an architecture holds

- **Regions:** each region is part of a scene object and has a role (substrate,
  transduction, electrode, barrier ...). It is made of a library material, a
  composition with a stated mixing rule, or a graded profile. It may also have
  an orientation and direction-dependent properties.
- **Layer stacks:** the layers on an object, from the substrate outwards, each
  with its thickness. The panel draws them to scale as an *idealized model*.
- **Interfaces:** what happens where two regions meet:
  - perfect bonding;
  - a thermal or electrical contact resistance;
  - a bond strength.

  An interface is never assumed perfect. If it says nothing about heat, the
  thermal analysis refuses the stack and tells you why.
- **Processes:** how each region is made, with the limits you state (minimum
  layer thickness, process temperature ...).

## Analyze, explore, check

- **Analyze:**
  - **lamination theory:** stiffness and thermal curvature;
  - **bending modes:** the coated structure against the bare one;
  - **the piezoelectric cantilever:** harvested power and its energy balance;
  - **conduction through the thickness**, including contact resistances;
  - **the layered electromagnetic solver;**
  - **the three-dimensional layered solid:** modes, or a static response
    with interface tractions and initiation indices, and steady conduction.
    The stack lies on a plane, cylinder, sphere or revolved profile given in
    the options. Each interface's model is used as declared: perfect bonding,
    springs, sliding, friction or a contact resistance.

  Each result lists its assumptions and warnings. An analysis that cannot
  represent part of the stack says so instead of guessing.
- **What can it do?** lists what the architecture can do and what may fail:
  - a film that sits on the neutral surface;
  - a missing electrode;
  - dielectric loss;
  - a mismatch stress above the bond strength.

  Findings are kept apart from hypotheses, and nothing is changed.
- **Mechanisms** lists, for a desired conversion (say thermal to
  electrical), what Resonant models and what it does not (there is no
  thermoelectric analysis of architectures, for example; the standalone
  thermoelectric, magnetostrictive and photovoltaic models are listed as such).
- **Check manufacturability** compares the layers with their processes. That
  includes the stress built in when a film cools from its deposition
  temperature.

## See it in 3D, export it, edit it

- **3D View tab:** draws the selected stack as a solid in the viewport, in
  the stack's own frame (x along its length, z its normal):
  - its regions, layer boundaries, interfaces (coloured by how they are
    modelled) and material directions, each with its own check box;
  - one field: a material property, the stress, strain or energy density of
    a static load, the temperature of steady conduction, or the electric
    field of a piezoelectric layer.

  The legend under the colour bar gives the field's unit and range, and says
  whether it is one value per element (drawn flat) or the solver's values at
  its nodes. Nothing is smoothed beyond what the solver computed. The magnetic
  field is listed but not available, because no solver here computes it for
  a stack.
- **Inside** and **Open in the visualization workspace:** show what is inside a
  feature or region, such as a lattice, a foam or a grain structure. Name the
  feature in the options. Its voxel model then goes to the visualization
  workspace, in four levels:
  - the component, with the cell's effective conductivity;
  - the cell repeated;
  - one cell, with its phases, interfaces, local heat flux or electric field,
    and the thin walls and overhangs the process cannot make;
  - a small region around the largest flux.

  Every dataset says whether it is *resolved* (the inside is in the model) or
  *homogenized* (an effective value stands for it).
- **Export CAD...:** writes the stack's regions as closed solids:
  - STEP: faceted solids, one per region, in metres;
  - STL: one solid per region.

  The materials, fields and interface models are not carried, and the status
  line says so.
- **Edit...:** opens the editor, with a tab each for regions, layers,
  interface parameters, material fields, functions and processes.
  - **Apply** makes all the edits one step, which **Edit > Undo** reverts.
  - A changed interface value needs its source.
  - A library material is never changed: a region only refers to one.

## Alternatives

**Duplicate as alternative** copies an architecture to change, and **Compare**
puts the alternatives side by side without forming a single score. **Create
physical system** sends a stack to the Coupled Energy–Matter Engine. Every change
is one undo step.

## The workspace and the guided workflow

The **Workspace** tab lists the fourteen steps of the guided workflow. They run
from choosing an architecture family to saving a new material revision. The tab
also lists the fifteen parts of the work, from the architecture to its revision
history. Each line is read from the project:

- **done:** the project holds what the step makes;
- **attention:** it holds it, with a finding to look at;
- **open:** not yet done;
- **not applicable:** the step does not apply, with the reason.

Each line also gives its evidence. **Go to the selected step** opens the tab or
the panel (Laboratory, Optimization Studio, Material Scales) where the step is
done. The built-in workflow **Architected matter: the guided review of an
architecture** (Tools > Workflows...) checks an architecture's
manufacturability, homogenizes a feature's cell and writes a report.

The **History** tab lists the revisions of the architecture: where each came
from, why, and what changed. It also lists the revisions derived from it.
**Compare** adds geometry, constituent and effective properties, mass,
uncertainty and agreement with experiment to the analyses' results.

## Limits

- Curved layered bodies (a bell's profile) are analyzed in three dimensions, linearly; interface damage evolution is not modelled.
- Piezoelectric conversion is a single-mode cantilever model.
- The example data are representative handbook values, labelled as such.
- An optimized or explored architecture is a prediction until it is measured.
- An effective (homogenized) value stands for the cells only when the wavelength is long against them: for a steel and epoxy layered cell the wave speed it gives is about 1 % off at ten cells per wavelength and 10 % off at four.
