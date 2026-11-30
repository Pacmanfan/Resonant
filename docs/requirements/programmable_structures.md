# Programmable Matter and Reconfigurable Wave Structures

**Owner of:** `RES-PGM-001..014`
**Source:** REQ-CHAT-20261128-133 (Prompt 35, "Programmable Matter and Reconfigurable Wave Structures"); its stages REQ-CHAT-20261128-134..142 extend this document
**Refines:** `architected_matter.md` (material assignments, the adaptive architecture record), `metamaterials.md` (unit cells), `adaptive_systems.md` (actuators and control)
**Decisions:** ADR-000258
**Documents:** `docs/architecture/PROGRAMMABLE_STRUCTURES_ARCHITECTURE.md` (audit, reuse map, architecture), `docs/programmable/CONFIGURATION_MODEL.md` (the data model)
**Status:** normative; implementation status in `IMPLEMENTATION_STATUS.md`.

A programmable structure is a physical structure whose configuration can be
deliberately changed. Every configuration change has a physical meaning, a
mechanism that causes it and - in the later stages - a modelled transition, an
energy cost and a calculated effect. A changed colour, a switched
visualization or a simulation parameter without a mechanism is not a
reconfiguration.

### RES-PGM-001 — Audit and reuse

The milestone starts from an audit of the existing capabilities made by
reading the sources and their tests: architected matter, metamaterials,
adaptive systems, nonlinear and lumped dynamics, structural mechanics, mesh
and geometry revisions, material state, graded and anisotropic materials,
interfaces and contact, acoustic propagation, piezoelectric models,
actuators and controllers, optimization, the laboratory, the visualization
engine, Demo Studio, project serialization, manufacturing and CAD export. The
architecture map, the missing capabilities and the stage that builds each are
kept in `docs/architecture/PROGRAMMABLE_STRUCTURES_ARCHITECTURE.md`. Existing
functionality is extended, not duplicated: materials are referenced, not
copied; the physics of a configuration is the domains' own, applied in
`src/core/coupling`.
*Verification:* `tools/check_layering.py` (`src/core/programmable` includes no physics domain and no coupling), the audit document.

### RES-PGM-002 — Design definition and current configuration

A programmable structure is a design definition together with its current
configuration. The design holds:

* **components** with a stable id, a name, a kind (rigid body, beam, point
  mass, resonator, unit cell, boundary, aperture, channel), a rigid frame, an
  occupied shape (box, sphere, capsule, cylinder), mass properties (mass,
  centre, inertia tensor), a material assignment that references a library
  material, a matter architecture or a metastructure cell with its revision,
  optional material states (each with the mechanism that puts the material in
  it and what physically differs), physical parameters with units, and an
  optional mechanism that takes it out of service (a stowed component is still
  present: mass and collisions);
* **joints** - fixed, revolute (a rotation by q rad about an axis), prismatic
  (a translation by q m along it) - from a parent (a component or the ground)
  to a child, with an anchor frame, limits and the mechanism that drives it
  (none = passive);
* **connections** between two components or a component and the ground, with
  attachment points and one or more states, each with an engagement whose
  physical meaning the analyses apply: disconnected, contact (unilateral;
  contact stiffness, 0 = rigid contact), compliant (stiffness, rotational
  stiffness, damping), rigid, controlled (a force an actuator sets);
* **mechanisms** that cause changes: actuators (naming the actuator model),
  manual (an operator's hand: transitions it causes are idealized), material
  (a stimulus that changes a material state: stated, not modelled);
* **sensors** with the quantity, the item they observe, unit and noise.

The current configuration is the state the structure is in now: a coordinate
for every movable joint, a state for every switchable connection and every
component with material states, and the stowed components. Design and state
are kept apart: a design edit bumps the structure revision; a state change
never does.
*Verification:* `ProgrammableStructure.ADesignIsBuiltFromComponentsJointsConnectionsAndMechanisms`, `ProgrammableStructure.ForwardKinematicsFollowsTheJointTree`.

### RES-PGM-003 — Component identity and provenance

An id never changes and is never reused: removing an item retires its id,
generated ids skip used and retired ids, and replacing an item keeps its
identity and the revision that created it. A component that moves is the same
component in every configuration.
*Verification:* `ProgrammableStructure.ComponentIdentitySurvivesConfigurationChangesAndIdsAreNeverReused`.

### RES-PGM-004 — Design rules

A design edit is validated before it is applied and is refused - changing
nothing - when the result breaks a rule: ids non-empty, unique across every
kind of item, never the world frame, never retired; references to items that
exist; one parent joint per component (a closed loop is a constraint, not a
second parent) and no cycle; a non-zero axis and ordered limits for moving
joints; rigid frames (scale 1); a switchable connection names what switches
it; a rigid or disconnected state carries no stiffness, a compliant one does,
a controlled one has an actuator; material states name their mechanism; a
material mechanism moves no joint; parameter and sensor units parse into SI
dimensions; the current state is valid for the design. An item still used by
the design is not removed; the refusal names the users.
*Verification:* `ProgrammableStructure.EditsThatBreakTheDesignAreRefusedAndChangeNothing`, `ProgrammableStructure.InvalidStatesAreRefused`.

### RES-PGM-005 — Versioned configurations

A configuration is a named, saved physical state with the engineering intent
it was defined for (an objective, never a result) and the design revision it
was saved for. Every state has content-keyed revisions: the geometry revision
(shapes, frames, joints, coordinates, stowed components), the material
revision (assignments and material states) and the topology revision
(connections and their states); equal keys mean the same physical arrangement
of the same design, and a result can state which kind of change it depends on.
A design edit never rewrites a saved configuration: one that no longer fits
the design is reported stale with the reason and cannot be restored.
*Verification:* `ProgrammableStructure.RevisionsAreContentKeyedByWhatChanged`, `ProgrammableStructure.ADesignEditMakesOldConfigurationsStaleInsteadOfRewritingThem`.

### RES-PGM-006 — Save, restore and compare

The current state can be saved as a configuration, a configuration can be
defined from an explicit state, restored and removed. Two states are compared
by their physical differences: joint coordinates that changed (with units),
components that moved (translation of the frame origin and rotation angle, by
forward kinematics of the joint tree: world = parent * anchor * motion(q) *
frame), connection states with their engagement (a connection to the ground
is a boundary condition), material states, and components put in or out of
service. Every difference names the mechanisms that cause it; a change that
no mechanism of the design can cause is listed as unexplained.
*Verification:* `ProgrammableStructure.ConfigurationsAreSavedRestoredAndComparedByTheirPhysicalChanges`, `ProgrammableStructure.AChangeThatNoMechanismCausesIsReportedUnexplained`.

### RES-PGM-007 — The record of state changes

Every change of the current state is recorded with where it came from and
went to, its cause, the design revision, the geometry and topology revisions
before and after, and its fidelity: idealized, kinematic, quasi-static or
dynamic. A state set by the designer is idealized - the structure is placed in
the state, it does not move there. The record survives the removal of the
configurations it names.
*Verification:* `ProgrammableStructure.EveryStateChangeIsRecordedWithItsFidelity`.

### RES-PGM-008 — Persistence

A structure is stored as a versioned JSON document (format
`resonant.programmable-structure`, a schema version brought forward by the
project's migration mechanism, absent optional fields at their documented
defaults); a document of a newer schema is refused, never half-read, and a
document that breaks the design rules is refused with the reasons. The
project extension `programmable` holds a project's structures through save
and load.
*Verification:* `ProgrammableStructure.TheDocumentRoundTripsAndANewerSchemaIsRefused`, `ProgrammableStructure.TheProjectKeepsItsStructuresThroughSaveAndLoad`.

### RES-PGM-009 — Reconfigurable geometry

Geometry changes through the mechanisms the design declares, and every
component keeps its identity, its frame, its shape and its material
assignment as it moves. Hinged, rotating and variable-angle members are
revolute joints; sliding, telescoping and repositionable members and
adjustable apertures are prismatic joints; foldable chains, adjustable
linkages and deployable lattices are joint trees closed by constraints;
reconfigurable boundaries are connections to the ground with switchable
states. The design records every change in its history (RES-PGM-003, -007).
*Verification:* `ProgrammableGeometry.AFourBarLinkageClosesAsTheFreudensteinEquationPredicts`, `ProgrammableGeometry.ASliderCrankClosesOnItsClosedFormAndALoopOutsideItsLimitsIsReported`, `ProgrammableStructure.ComponentIdentitySurvivesConfigurationChangesAndIdsAreNeverReused`.

### RES-PGM-010 — Geometric constraints and loop closure

Fixed, revolute and prismatic joints are the joint tree; closed loops and
further conditions are constraints with stated equations: coincident (3
equations, a pin), distance (1, a rigid link of positive length),
point-on-line (2, a slider), angle (1, or 2 for parallel axes) and contact
(an inequality, checked and never forced). The driven joints keep their
coordinates; the passive joints are solved by a damped Gauss-Newton
iteration within their limits. The solution states whether the loops close,
the largest residual, the rank of the constraint Jacobian, the mobility and
the redundant equations; a loop that cannot close within the joint limits is
reported, not forced. Constraints are part of the design (validated, refused
between unknown items, a zero distance or an angle outside [0, pi]) and of
the persistent document (schema version 2, migrated from version 1).
*Verification:* `ProgrammableGeometry.AFourBarLinkageClosesAsTheFreudensteinEquationPredicts` (the Freudenstein equation; mobility 0, one redundant equation of the planar loop), `ProgrammableGeometry.ASliderCrankClosesOnItsClosedFormAndALoopOutsideItsLimitsIsReported` (x = a cos t + sqrt(b^2 - a^2 sin^2 t)), `ProgrammableGeometry.DistanceAngleSliderAndContactConstraintsAreEvaluatedAsStated`, `ProgrammableGeometry.AVersionOneDocumentIsMigratedToTheCurrentSchema`.

### RES-PGM-011 — Interference, connection integrity and configuration validity

The distance between two placed shapes (box, sphere, capsule, cylinder) is
computed exactly by GJK on their support functions; intersections are
reported (without a depth). A state is checked for intersecting pairs (every
two components with a shape except a joint's parent and child and the pairs
the design allows to touch), pairs closer than a clearance, components
outside the structure's envelope, closed loops, and connection integrity: a
rigid or controlled connection is engaged only with its attachment points at
its rest length (a pin in its hole), a contact only when touching. A state
that fails any check is not a physical configuration: it is refused as a
saved configuration and as the current state, with every reason.
*Verification:* `ProgrammableGeometry.ConvexDistancesAgreeWithClosedForms`, `ProgrammableGeometry.BoxIntersectionsAgreeWithTheSeparatingAxisTest` (400 random pairs against an independent separating-axis test), `ProgrammableGeometry.ImpossibleConfigurationsAreRefused`.

### RES-PGM-012 — Paths through configurations

A path through waypoint states (joint coordinates linear between them;
connection, material and service changes at the waypoints) is checked at
samples and, by default, between them by conservative advancement: a bound
on how far any point of a component can move per change of the joint
coordinates (1 for a prismatic joint, the chain's lengths for a revolute
one) refines each interval until the motion bound is smaller than the
distances at its ends. A pair reported free is free everywhere on a path
linear in the joint coordinates; passive joints of closed loops are solved
at the samples and assumed monotone between them (stated); a loop followed
continuously that arrives in another assembly mode than its waypoint is a
violation (not reachable without disassembly). The discrete method checks
the samples only and says that a collision between them can be missed. An
invalid intermediate state is never accepted as part of a valid path.
*Verification:* `ProgrammableGeometry.APathIsCheckedBetweenItsSamplesNotOnlyAtThem`, `ProgrammableGeometry.AFourBarPathFollowsItsBranchAndCannotJumpToTheOther`.

### RES-PGM-013 — Connectivity and topology

The connectivity graph of a configuration has the ground and the components
as nodes and every joint (always active) and every connection (active unless
disconnected; bonded when rigid, as fixed joints are) as an edge. Its
analysis gives the connected components, the components detached from the
ground, the degree of each node, the independent loops (cycle rank), the
bridges, the algebraic connectivity of the unweighted graph Laplacian, the
shortest chain between two nodes and the number of edge-disjoint chains (the
redundancy of their connection); between two configurations it lists the
activated, deactivated and switched edges and the components that gain or
lose a path to the ground. Graph connectivity is stated as what it is: not a
stiffness and not a transmission.
*Verification:* `ProgrammableGeometry.TheConnectivityGraphFollowsTheConnectionStates`, `ProgrammableGeometry.AlgebraicConnectivityOfAChainIsThePathGraphsClosedForm` (2(1 - cos(pi/5)) for five nodes).

### RES-PGM-014 — The physical meaning of connection states and their switching

Each connection state stands for a mechanical element: none (disconnected),
a unilateral constraint or spring (contact: compression only), a
spring-damper (compliant), a rigid constraint (rigid) or an actuator force
(controlled). A switch at an instant keeps positions and velocities and
accounts for its energy and momentum: switching to rigid (or a rigid contact
closing on an approaching body) is a perfectly plastic impact - impulse mu v
and the loss mu v^2 / 2 of relative kinetic energy, momentum kept; stored
spring energy released by a switch is handed to the bodies' motion; energy
stored in a newly engaged element is supplied by the switching mechanism. A
spring that stays loaded when a latch locks is a separate connection in
parallel with the latch. Reconfigurable resonator networks: the lumped
translational network of a configuration along a direction follows the same
elements (rigid connections and fixed or revolute joints join coordinates,
prismatic joints along the direction are free relative motions, compliant
connections are springs and dampers, contact and controlled connections are
refused as non-linear), so switching a connection changes the network the
oscillator solvers analyse.
*Verification:* `ProgrammableGeometry.EachConnectionStateHasItsMechanicalElement`, `ProgrammableGeometry.SwitchingAConnectionConservesMomentumAndAccountsForEnergy` (two latched bodies against their momentum and kinetic energies), `ProgrammableGeometry.AResonatorNetworkChangesWithItsConnections` (uncoupled f0, coupled f0 and sqrt((k + 2 kc)/m)/2 pi, locked one coordinate of mass 2m).
