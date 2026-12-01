---
id: concepts.programmable-structures
title: Programmable Structures
category: Core Concepts
order: 41
status: available
summary: Structures that change their physical configuration - components with identity, joints, switchable connections, drives and configurations - with the transitions between them simulated from the actuators' limits, and every configuration analysed for its waves, structure and energy.
keywords: [programmable matter, reconfigurable, configuration, joint, connection, actuator, transition, waveguide, gate, resonator, topology, energy ledger, STEP]
related: [concepts.adaptive-systems, concepts.accounting, ui.visualization]
---

A programmable structure changes what it does by changing its physical
configuration: a gate slides across a channel, a cover opens a resonator, a
latch engages. **Programmable Structures** (**Panels > Programmable
Structures**) holds such structures in the project and analyses each
configuration and each transition with the application's own models.

Everything here is a **simulation**: rigid bodies for the transitions, a
finite-element frame for the structure, a plane-wave network for the waves.
Nothing is measured.

## What a structure is made of

* **Components** keep their identity wherever they move: a channel, a plate,
  a resonator, an aperture, a frame. Each has its shape, mass and a material
  from the library.
* **Joints** let a component turn (revolute) or slide (prismatic) within
  limits, driven by a **mechanism**.
* **Connections** join two parts in one of their states: disconnected,
  contact, compliant (a spring and damper), rigid, or controlled.
* **Configurations** are saved states with their intent: the joints'
  coordinates, the connections' states, the stowed components.

The design is kept apart from the state the structure is in. Changing the
design never rewrites a saved configuration: one that no longer fits is
reported as stale.

## Use the panel

1. Open `examples/programmable/waveguide-router.resonant`.
2. **Structure** and **Connections** list the components and connections with
   the joint that moves each component and the state of each connection.
3. **Configurations**: select one and **Restore** it, or **Compare** two. The
   comparison lists the physical differences - a joint's travel, a
   component's displacement, a connection switched, a resonator stowed - and
   the mechanism that makes each one. A difference no mechanism explains is
   listed as such.
4. **Transitions**: choose two configurations and **Simulate**. The plan
   respects each actuator's force, speed and acceleration; the result says
   whether the target is reachable, why not, how long it takes and what it
   costs. The slider plays back the simulated motion sample by sample, and
   **Show in scene** puts the sample in the 3D view. **Perform** moves the
   structure only when the transition is feasible.
5. **Waves**: **Compare configurations** computes the waveguide's response in
   each configuration - transmission per port, reflection - and plots the
   transmission to a chosen port.
6. **Mechanics**, **Energy** and **Manufacturing** give the load paths, the
   transition's energy ledger with its first-law check and the cost of keeping
   a configuration, and the manufacturing check with a STEP export.

Every change - a restore, a performed transition, a design edit - is one
undoable step (**Edit > Undo**).

## Fidelity

| Result | Model |
|---|---|
| geometry | the joints' kinematics; closed loops solved; clearances from exact convex distances |
| transition | rigid bodies along the planned motion with the actuators' limits; a switch is its stated time and energy |
| structure | finite-element frame (Euler-Bernoulli): static, modal, buckling |
| waves | plane waves below the channels' first cross mode; lumped resonators |
| energy | the accounting framework's ledger with its first-law check |

## From Python

`ProgrammableStructureService` gives every operation by name:
`EvaluateProgrammable` for an evaluation (it changes nothing),
`ConfigureProgrammableStructure`, `EditProgrammableStructure` and
`PerformProgrammableTransition` for undoable changes. The core's checks
apply: an impossible configuration or an infeasible transition is refused
with its reasons.
