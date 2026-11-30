# Reconfigurable Mechanical Structures, Material States and Manufacturing

**Requirements:** `docs/requirements/programmable_structures.md` RES-PGM-021..026
**Decision:** ADR-000258
**Code:** `src/core/mechanics` (`StructuralModel.h` releases, point masses, springs, internal forces; `Buckling.h`), `src/core/coupling/ProgrammableMechanics.h`, `src/core/coupling/ProgrammableManufacturing.h`
**Tests:** `tests/core/test_frame_releases.cpp`, `tests/core/test_programmable_mechanics.cpp`
**Status:** current (stage 4 of Prompt 35)

## The frame model of a configuration

Each configuration is assembled on its own from the same design: nothing is
carried over from another configuration's model.

| Item of the structure | Element of the frame model |
|---|---|
| beam component | `elementsPerBeam` Euler-Bernoulli frame elements along its local x; its local y is the elements' `up` |
| section | stated `area`, `iy`, `iz`, `torsion` (and `polar`, `cy`, `cz`), or from the shape: solid circle (pi r^2, pi r^4 / 4, pi r^4 / 2) or solid rectangle (b h, b h^3 / 12, Roark's torsion constant a b^3 (1/3 - 0.21 (b/a)(1 - (b/a)^4 / 12))) |
| material | the library material of its assignment, or of its current material state |
| fixed joint, driven joint | rigid junction (the actuator holds the joint) |
| passive revolute joint | hinge: the child member's end releases the rotation about the joint axis (which must be a section axis of the member) |
| rigid connection | rigid junction |
| compliant connection | discrete spring: along the attachment line, or isotropic when the points coincide; its rotational stiffness |
| disconnected connection | nothing |
| joint or connection to the ground | support: rigid fixes the node; a passive hinge fixes all but the rotation about its axis (a world axis); compliant is a grounded spring |
| other component with mass | a point mass at the node it is rigidly attached to; on a compliant connection, its own node (rotations held, translations along its springs) - a resonator on the structure |

Refused, with the reason: contact and controlled connections (not linear
elements), free passive sliders (mechanisms), hinges about other axes,
junctions away from a member's node. With `planar`, z translation and x, y
rotations are held at every node.

## Mechanics domain additions

Additive to `mechanics::StructuralModel` (frame models only; existing models
are unchanged):

* `FrameRelease`: rotations released at an element's ends, by static
  condensation of its local stiffness, T = [I; -K_cc^-1 K_cr]; the mass and
  the geometric stiffness are transformed by the same T (Guyan); stresses
  recover the released rotations from the retained dofs.
* `PointMass` (mass and rotary inertia at a node), `NodeSpring` (between two
  nodes or to the ground, along a direction or isotropic, with a rotational
  stiffness).
* `internalForces(model, u)`: the element and spring forces at every dof; at a
  fixed dof, minus the applied load, the reaction.
* `solveBuckling`: (K + lambda K_g(N)) phi = 0 with the consistent geometric
  stiffness of both bending planes (N / 30 L [36, 3L, -36, 3L; 3L, 4L^2, -3L,
  -L^2; ...]); torsional terms neglected; dense, through the Cholesky factor
  of K.

## Responses and validity

`analyzeConfiguration` gives the static displacement, compliance and strain
energy, member stresses, axial forces and strain energies, reactions, natural
frequencies, the effective stiffness at a monitored point, the mass, the
stiffness per mass, the mass over the bounding box, and the buckling factor
of the load case. Self weight is lumped at the nodes. Validity for the load
case: it is carried (not a mechanism, every body supported), no member above
its stated `allowableStress`, the buckling factor above the required one.
`forcedResponse` uses modal superposition with a damping ratio.
`compareLoadPaths` evaluates several configurations under the same load case
and names the best valid one by stiffness, stress or efficiency, with every
reading.

## Material states

A component's material state selects the library material of its analyses;
the mechanism is the material state's. Geometric (joints, stowing),
topological (connections) and material-state changes have their own content
keys (`CONFIGURATION_MODEL.md`) and their own effects: a material state
changes stiffness and mass, never the geometry.

Effective properties are the finite structure's (stiffness at the monitor,
mass, stiffness per mass, mass per bounding-box volume). No homogenization is
performed: a periodic lattice's effective constitutive properties are not
derived here.

## Manufacturing

`manufacturingReport(structure, spec)` with stated constraints only:

| Check | Assessed when |
|---|---|
| geometric validity | always: every saved configuration is checked as a physical configuration |
| process | a process kind of the architected-matter catalog is named |
| minimum feature | `minimumFeature` stated: each shape's smallest dimension |
| clearance | `minimumClearance` stated: every pair in every configuration |
| tolerance | `jointTolerance` stated: Monte Carlo of each joint off by up to it; rms and largest error of each component's origin |
| assembly order | always: the joint tree from the ground (feasibility not assessed) |
| material pairs | always: listed (compatibility not assessed) |
| wear-sensitive interfaces | always: moving joints and switchable connections with the cycles of the history |
| joint accessibility, actuator placement, service life | never: not modelled |

`manufacturable` is "no" with a violation, "yes" only when the feature size
and the clearance were both assessed, "not assessed" otherwise.

## Export

`exportConfiguration(structure, configuration, "step" | "stl")`: closed,
outward faceted solids of every shaped component at its pose, named
`component@configuration`, through `geometry::StepWriter`, and the assembly
document (format `resonant.programmable-assembly`). Lost in the CAD file and
listed with every export: the assembly tree, joint definitions and limits,
mechanisms, connection states, other configurations, dynamic behaviour, the
exact curved surfaces.

## Limitations

* Euler-Bernoulli frames only: no plates or solids of programmable structures,
  no shear deformation, linear elasticity, small displacements.
* Buckling is linear bifurcation; no imperfection, plasticity or
  post-buckling.
* No homogenized lattice properties; no fatigue or wear model; tolerance is a
  uniform joint-position uncertainty, not a tolerance stack-up of parts.
