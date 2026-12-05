# Programmable Matter and Reconfigurable Wave Structures

**Owner of:** `RES-PGM-001..045`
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

### RES-PGM-015 — Actuators

An actuator mechanism states its characteristic in its parameters - none is
assumed: a linear drive (force N, speed m/s, acceleration m/s^2) for a
prismatic joint, a rotary drive (torque N m, speed rad/s, acceleration
rad/s^2) for a revolute joint, or a switch (switching time and energy) for
connections and material states; with the efficiency when motoring, the
fraction of braking power regenerated, holding and standby power, a
continuous (thermal) force rating, a time constant and backlash. A missing or
out-of-range value is refused. The command behaviour is the control module's
actuator model (Milestone 34): the joint's range as saturation, the speed
limit as the rate limit, the lag and the backlash. A manual mechanism is an
operator's hand and a material mechanism a stated stimulus: their changes are
idealized and marked so.
*Verification:* `ProgrammableTransitions.AnActuatorStatesItsLimitsOrIsRefused`.

### RES-PGM-016 — Transition planning

A transition between two valid states is planned as physical actions:
connections that end less engaged are released and material states change
first (each in its mechanism's switching time, one item at a time per
mechanism); the driven joints then move along trapezoidal velocity profiles
(triangular when the stroke is too short) within each actuator's speed and
acceleration limits, synchronized to finish together or one after another;
connections that end more engaged are engaged and components put in or out of
service last. A passive joint is never commanded: it moves through its closed
loop or the plan is refused. Manual motions are linear over the phase and
idealized: simulated, such a transition is kinematic - its path only, with no
force, work or energy claimed for it. The plan gives the commanded state at
every time; it never jumps.
*Verification:* `ProgrammableTransitions.APlanIsTimedFromTheActuatorsLimitsAndSequencesItsSwitches` (0.1 m at 0.2 m/s and 1 m/s^2: 0.7 s; 0.02 m: 2 sqrt(d/a); a manual motion kinematic, without energy).

### RES-PGM-017 — Transition mechanics and energy

The transition's motion is the command through each actuator's model; passive
joints follow the closed loops at every sample. The components are rigid
bodies with their mass properties; the generalized forces follow Lagrange's
equations - d/dt(M qdot) - dT/dq + dV/dq + friction - with gravity and the
compliant connections in V, Coulomb and viscous joint friction and connection
damping, projected onto the driven joints through the constraint Jacobian of
closed loops. Each actuator's force or torque, speed, acceleration, power,
work (motoring and braking), electrical energy (motoring / efficiency plus
holding power), recovered energy and drive loss are reported; the balance
actuator work = dT + dV_gravity + dV_elastic + friction + damping closes to
the differencing error, reported as the residual. The energy stored in the
new configuration and the energy dissipated in the transition are kept apart.
*Verification:* `ProgrammableTransitions.TheForcesAndWorkOfAHorizontalMoveFollowFrictionAndInertia` (peak m a + F_c, work F_c d, motoring and braking energies of the trapezoid), `ProgrammableTransitions.LiftingWorksAgainstGravityAndAWeakActuatorCannotReachTheTarget` (m g d), `ProgrammableTransitions.ARotaryDriveLiftsAnArmByItsPotentialEnergy` (m g L, the starting torque m g L + I alpha), `ProgrammableTransitions.AFourBarTransitionClosesItsEnergyBalance` (the potential change from the Freudenstein angles).

### RES-PGM-018 — Transition feasibility

A target is reachable only when the motion stays within every actuator's
force or torque, speed, acceleration and continuous rating, within the joint
limits, free of interference along the path actually followed (checked
between its samples), without straining a connection held rigid during the
motion, with every passive joint of an open chain held by its friction, and
when the actuators settle on the target within a time-out; otherwise every
reason is reported and the structure is not moved. A feasible transition
moves the structure (its record keeps the fidelity, duration and energy); a
result cannot be performed from another state than its start.
*Verification:* `ProgrammableTransitions.LiftingWorksAgainstGravityAndAWeakActuatorCannotReachTheTarget`, `ProgrammableTransitions.ALatchedPairCannotBeMovedAndASettledLatchEngagesWithoutImpact`.

### RES-PGM-019 — Reconfiguration as a dynamic process

The state is tracked through the transition at every sample. Engagements wait
until the actuators have settled on the target, so a latch engages without
relative velocity; a switch at an instant applies the switching rules of
RES-PGM-014 to the sampled extension and relative velocity, with its impact
loss and stated switching energy. A base on compliant mounts is rigid in the
transition's dynamics; its response to the drives' reactions is computed
afterwards on the lumped network of the moving state - a staged, one-way
approximation, labelled - with its peak displacement and the vibration energy
left after the transition. Elastic deformation of the components and
time-dependent wave fields during the transition are not modelled and are
stated.
*Verification:* `ProgrammableTransitions.ALaggingActuatorDelaysTheEngagementUntilItSettles`, `ProgrammableTransitions.AMountedBaseRingsUnderTheDrivesReaction` (between F / k and twice it for the step of the drive's reaction).

### RES-PGM-020 — Transition scheduling

Transitions are triggered at a time, by a named signal - a measured
condition, a resonance estimate, a controller output, an available energy -
inside or outside a threshold or band for a hold time, or by a user command,
from a stated configuration with a priority. The scheduler starts only a
transition the transition model finds feasible (with its duration), one at a
time, after a minimum dwell; a fault or shutdown of the control module's
safety monitor sends the structure to its fallback configuration and holds
every other transition. Refusals are recorded with their reason. The
scheduler is logic over recorded signals and drives no hardware.
*Verification:* `ProgrammableTransitions.TheSchedulerFiresOnSignalsCommandsAndTimeWithinItsLimits`, `ProgrammableTransitions.AVersionTwoDocumentGainsJointFriction` (schema version 3).

### RES-PGM-021 — Frame models of configurations

Each configuration of a programmable structure is assembled independently
into a finite-element frame model of the mechanics domain: beam components
are Euler-Bernoulli frame elements (section from their stated parameters or
their shape: solid circle, solid rectangle with Roark's torsion constant;
material from the library, the material state's when it has one); fixed and
driven joints and rigid connections are rigid junctions (an actuator holds
its joint); passive revolute joints are hinges that release the child
member's end rotation about the joint axis (a section axis); compliant
connections are discrete springs; joints and connections to the ground are
supports; other components with mass are point masses at the node they are
rigidly attached to, or have their own node on their compliant connections
(a resonator on the structure). Contact and controlled connections, free
sliders, hinges about other axes and junctions away from a member's node are
refused with the reason. The frame model of the mechanics domain gains end
releases (static condensation), concentrated masses, discrete springs and
internal forces (reactions), additively.
*Verification:* `FrameReleases.APinJointedTrussCarriesAxialForcesOnly` (N = -P / (2 sin t), the apex deflection P L / (2 E A sin^2 t), the reactions P / 2), `FrameReleases.ATipSpringAndATipMassAreDiscreteElementsOfTheFrame` (P / (k + 3 E I / L^3); the Rayleigh fundamental with a tip mass), `ProgrammableMechanics.EachConfigurationIsAssembledFromItsOwnConnections`.

### RES-PGM-022 — Configuration-dependent structural response and buckling

For a load case (point loads on components, self weight) a configuration
gives its static displacement, compliance and strain energy, each member's
largest stress (axial and bending at the extreme fibre), axial force and
strain energy, the reactions at its supports, its natural frequencies, the
forced response at a monitored point (modal superposition with a damping
ratio) and its linear buckling load factor from the consistent geometric
stiffness of the members' axial forces. Buckling is a bifurcation analysis:
imperfections, plasticity and post-buckling are not modelled.
*Verification:* `FrameReleases.ColumnsBuckleAtTheEulerLoads` (pi^2 E I / (4 L^2), pi^2 E I / L^2, braced 4 pi^2 E I / L^2), `ProgrammableMechanics.TheForcedResponseTendsToTheStaticOneAtLowFrequency`, `ProgrammableMechanics.ColumnBucklingOfTheFrameDependsOnTheConfiguration`.

### RES-PGM-023 — Load paths and structural validity

The same load case is evaluated on several configurations, each assembled
and checked on its own; the comparison names the best valid configuration by
a criterion - stiffness (the load over the displacement at a monitored point),
stress (the largest utilization against the members' stated allowable
stresses, or the largest stress) or efficiency (stiffness per mass) - with
the reading of every configuration and the reason one is not valid. A
configuration is valid for a load case only when it carries it (not a
mechanism, every body supported), no member exceeds its stated allowable
stress and the load case times the required factor does not buckle it; a
member without a stated allowable stress is reported, not assessed. Validity
for one load case says nothing of another.
*Verification:* `ProgrammableMechanics.TheBraceChangesTheLoadPathAndTheComparisonSaysWhy` (equilibrium of the reactions; the brace carrying about P / cos 45 deg; the braced frame more than ten times stiffer), `ProgrammableMechanics.AStructureThatCannotCarryTheLoadIsReportedAndContactIsNotLinear`.

### RES-PGM-024 — Material-state changes and effective properties

Geometric, topological and material-state reconfigurations are different
mechanisms: a component's material state selects the library material its
analyses use, with the mechanism that changes it, and changes its stiffness
and mass without moving anything. The effective properties of a
configuration are those of the finite structure: its stiffness at a
monitored point, its mass, its stiffness per mass and its mass over the
components' bounding box; no homogenization is performed and none is
claimed.
*Verification:* `ProgrammableMechanics.AMaterialStateChangesTheStiffnessNotTheGeometry`.

### RES-PGM-025 — Manufacturing constraints, tolerance and wear

A design that is geometrically valid (every saved configuration a physical
configuration) is checked against the manufacturing constraints the designer
states: a process from the architected-matter catalog, a minimum feature
size, a minimum clearance between parts in every configuration; the joint
tolerance's effect on each component's position (Monte Carlo over the
configurations, a stated uniform tolerance per joint); the assembly order of
the joint tree; the material pairs meeting at joints and connections; and the
wear-sensitive interfaces (moving joints, switchable connections) with the
cycles of the recorded history. Joint accessibility, assembly feasibility,
actuator placement, material compatibility and service life are reported not
assessed (no fatigue or wear model: a cycle count is not a life). The report
says "yes", "no" or "not assessed" - a valid geometry is not called
manufacturable without its constraints.
*Verification:* `ProgrammableMechanics.ManufacturingSeparatesAValidDesignFromAManufacturableOne`.

### RES-PGM-026 — Export of configurations

A configuration is exported as its components' closed, outward, faceted
solids at their world poses, named "<component>@<configuration>" with their
kind, material and service in the description (STEP AP214 or STL through the
existing writer), with the assembly document beside it (components, joints,
connections, constraints, mechanisms, configurations, the design and geometry
revisions). What the CAD format does not carry - assembly relationships,
joint definitions, other configurations, dynamic behaviour, the faceting of
curved shapes - is listed with the export.
*Verification:* `ProgrammableMechanics.AConfigurationIsExportedWithItsComponentsAndWhatTheFormatLoses` (closed surfaces with the shapes' volumes).

### RES-PGM-027 — Plane-wave waveguide networks

The acoustic domain computes branched waveguides as plane-wave networks of
ducts in the frequency domain: each duct is its exact transfer matrix stamped
as a nodal admittance (Kirchhoff's wide-tube wall losses when enabled), a
junction has a common pressure and volume velocities that sum to zero (its
acoustic mass neglected), side Helmholtz resonators are the lumped impedance
of the existing resonator model without free-field radiation, apertures are
series orifices (inertance with flanged end corrections reduced by the
duct's walls, Ingard's interaction factor, and viscous resistance; closed
when their area is zero, never wider than their duct), terminations are rigid,
anechoic, open (the unflanged radiation impedance) or stated, and a source is
a semi-infinite input duct with an incident wave. Every result gives the
incident, reflected, transmitted, absorbed and wall-lost power with the
balance's residual, and states the ducts above their first cross mode
(1.8412 c / (2 pi a), or c / (2 w) for a rectangular duct), where the model
does not hold.
*Verification:* `DuctNetwork.AnAnechoicDuctTransmitsEverythingAndAStepReflectsItsShare` (((S1 - S2)/(S1 + S2))^2, 4 S1 S2 / (S1 + S2)^2), `DuctNetwork.AClosedSideBranchStopsItsQuarterWaveFrequency`, `DuctNetwork.AJunctionSplitsThePowerBetweenItsBranches` (1/9 and 4/9), `DuctNetwork.HelmholtzResonatorsAgreeWithTheShuntFormulaAndTheIndependentCellModel` (2 Z_H / (2 Z_H + Z_0); five cells against `manipulators::resonatorDuctTransmission`), `DuctNetwork.AperturesWallLossesAndOpenEndsAreAccounted` (the series orifice in a wall and in a duct; exp(-2 alpha L)), `DuctNetwork.ThePlaneWaveModelStatesItsCutOffAndTheFieldAlongADuct`.

### RES-PGM-028 — Configuration-dependent wave propagation and routing

A configuration's waveguide is assembled from its components: channels are
ducts (length and cross-section from their parameters or shape), coincident
channel ends are junctions, an aperture at a junction is a series orifice
between the channels on its two sides with its open area in that
configuration, a resonator at a junction is a side resonator (sealed by its
cover when stowed), and the analysis states its ports (a source, anechoic or
open ends; every other free end is rigid and listed). A parameter may be
driven by a joint - value + gain * q, a linear law stated with the parameter:
a gate's open area, a telescoping neck, an adjustable spacing - so a gate
that slides across a channel changes both its geometry and the open area the
waves see, through one mechanism; comparisons name the parameter change and
its mechanism (schema version 4). Routing is the network's own result: the
transmission to each port, the reflection, the absorption and the residual
per frequency, never a logical switch.
*Verification:* `ProgrammableWaves.TheGatesRouteTheSoundAndTheCoversSwitchTheResonators`, `ProgrammableWaves.ATelescopingNeckRetunesTheResonatorItsJointDrives` (the stop at the lumped resonance of the driven neck length), `ProgrammableWaves.ThePlaneWaveModelStatesItsLimitsAndRefusesWhatItCannotMap`.

### RES-PGM-029 — Reconfiguration comparison of wave behaviour

The configurations of one structure are compared side by side on the same
ports and frequencies: each response, the band-averaged transmission to each
port and the reflection, and the port that receives most of the power in the
band (none when most is reflected or absorbed). One physical structure is
shown performing different functions through its configurations - direct
transmission, resonant attenuation, redirection - by computed responses.
*Verification:* `ProgrammableWaves.TheGatesRouteTheSoundAndTheCoversSwitchTheResonators` (the through port dominant in A, the side port in C, the transmission at the resonance below a tenth of A's in B, residuals below 1e-10).

### RES-PGM-030 — Reconfigurable metamaterial cells and finite-structure validation

A unit cell of a reconfigurable metamaterial is a resonator of the structure
in a channel's cross-section, repeated at a spacing; its configuration state
is the structure's (the resonator's joint-driven parameters, its cover). Its
dispersion per configuration is the Bloch wavenumber of the existing
transfer-matrix cell (manipulators/ResonatorDuct) with its band gaps, labelled
an infinite periodic approximation; a sealed resonator leaves a plain duct
without gaps. The finite structure's transmission (the waveguide network of
the same configuration) checks the prediction - it is computed, not inferred
from the cell.
*Verification:* `ProgrammableWaves.TheCellsDispersionPredictsTheFiniteStructuresStopBand` (a gap holding 1.02 f0 with the resonators open, none sealed; the three-resonator structure transmitting less than a fifth inside the gap than below it).

### RES-PGM-031 — Configuration optimization

The optimization framework optimizes the state of a programmable structure
through the adapter `programmable`: a saved configuration (categorical),
driven joint coordinates within their limits (continuous), connection,
material and service states (categorical). A candidate is evaluated by the
same configuration check and analyses as everywhere else - the plane-wave
network's band-mean transmission per port, reflection and absorption, and
the rigid-body transition from a stated configuration (energy, time,
feasibility). A state that is not a physical configuration is an invalid
design, never scored; "valid >= 1" and, with a transition, "transition
feasible >= 1" are required constraints: no candidate bypasses the physical
checks. A chosen candidate is promoted as the structure's current state.
*Verification:* `ProgrammablePlanning.TheOptimizerChoosesConfigurationsOnTheirComputedResponses` (the redirecting configuration for the side port; the gates' coordinates by a sweep; the promotion).

### RES-PGM-032 — Configuration sequence planning

The cheapest sequence of configurations between two saved configurations is
found by energy, time or number of steps over the transitions the transition
mechanics find feasible (Dijkstra): every intermediate configuration is a
checked configuration and every step a checked transition with its path; the
direct transition's verdict and every evaluated transition with its reason
are part of the plan; with no chain of feasible transitions the plan is
infeasible.
*Verification:* `ProgrammablePlanning.AnUnreachableTargetIsReachedThroughCheckedIntermediateConfigurations` (a straight and a diagonal move hitting a block; lift, slide over, lower).

### RES-PGM-033 — Supervisory configuration selection

A supervisor selects a configuration from a measured operating condition
using a performance map of the configurations' computed objectives (from the
wave analysis): it rates each available configuration by its worst objective
over the estimate plus or minus a coverage of the sensor's stated
uncertainty, sees the estimate after the tracking latency, and switches when
the robust gain exceeds the hysteresis, the dwell has passed, no transition is
in progress, the transition is feasible and within an energy budget, and the
safety monitor is normal; a fault or shutdown sends the structure to its
fallback. Every switch and every refused better choice is recorded with its
reason.
*Verification:* `ProgrammablePlanning.TheSupervisorSelectsAConfigurationFromTheMeasuredFrequency` (the switch after the latency; refused over the budget; a vaguer estimate a smaller robust gain; the fallback on a fault).

### RES-PGM-034 — Control stability across configurations and gain scheduling

A controller tuned for one configuration is checked in every configuration on
that configuration's own plant: the lumped network of the configuration as a
state model, analysed by the control module's linearized loop analysis
(margins and the sampled loop's poles, with the sampling, the computation
delay and the actuator). A gain schedule gives configurations their own
gains; zero gains switch the controller off there (the passive fallback),
whose stability is that of the structure's own modes. The statement is about
the linearized loop only.
*Verification:* `ProgrammablePlanning.AControllerStableInOneConfigurationIsUnstableInAnotherAndTheScheduleFallsBack` (velocity feedback with 1.5 ms of delay stable on the 20 Hz mount, unstable on the 200 Hz one; the schedule's passive fallback stable).

### RES-PGM-035 — Transition energy in the accounting framework

Every simulated transition has a ledger of the unified accounting framework
with its boundary stated - inside the structure, its drives and switches;
outside the electrical supply at their terminals, the heat sink, the acoustic
source and the loads: the supply's electrical input to each drive, the energy
regenerated into it, each drive's mechanical work on the structure and its
braking work back, the drive losses, joint friction, connection damping,
impacts, the stated switching energies, and the structure's kinetic,
gravitational and elastic energy before and after, with the differencing
residual as the stated numerical error. The framework's first-law check of
the whole system closes; energy stored in the new configuration and energy
dissipated in the transition are separate terms.
*Verification:* `ProgrammableEnergy.ATransitionLedgerBalancesInTheAccountingFramework`.

### RES-PGM-036 — Operating energy and the cost of keeping a configuration

Keeping a configuration costs the holding power of each drive whose joint is
away from its home coordinate and is not held by an engaged rigid connection
(a latch instead of the drive), of each switch whose connection is engaged,
and the standby power of every actuator - all stated characteristics. An
operating ledger of a waveguide configuration over an interval holds the
incident acoustic energy, the reflected, transmitted (per port) and absorbed
energy (resonators, apertures, walls, each its own term) and the holding and
standby energy; its first-law check closes. A harvesting configuration's
useful output is the power into its load connection (a damper standing for
the electrical load) times a stated conversion efficiency, from the
configuration's lumped network; in steady state the force supplies exactly
what the dampers absorb.
*Verification:* `ProgrammableEnergy.KeepingAConfigurationCostsWhatItsDrivesAndSwitchesDraw`, `ProgrammableEnergy.AnOperatingLedgerAccountsForEveryWattOfTheWaveguide`, `ProgrammableEnergy.AReconfigurableHarvesterIsJudgedOnItsNetUsefulEnergy`.

### RES-PGM-037 — Reconfiguration economics

For an operating condition that alternates between two conditions of a stated
dwell, a reconfiguring design (A for the first, B for the second, back again)
is compared with staying in A on net useful energy - useful output minus the
holding and standby energy and the energy of both transitions, with no output
counted during a transition: energy and time per transition, net energy per
cycle and over the cycles, the break-even dwell
(E_AB + E_BA + P_B2 (t_AB + t_BA)) / (P_B2 - P_A2 - (h_B - h_A)), the dwell
periods of the gain that pay one round trip, and a verdict; with no net gain
reconfiguring never pays. A larger instantaneous output is not called more
efficient without the energy needed to reach and keep the state.
*Verification:* `ProgrammableEnergy.AReconfigurableHarvesterIsJudgedOnItsNetUsefulEnergy` (the break-even dwell's closed form; a dwell below it does not pay).

### RES-PGM-038 — Programmable structures in the visualization engine

The configurations, their connectivity, the modelled transitions and the
computed responses of a programmable structure are datasets of the
visualization data model (milestone 28), grouped by domain, with no separate
rendering architecture: the occupied shapes of the components in a state (a
triangle mesh, one region per component, stowed components flagged), the
joints and connections as lines with their engagement in that state, the
motion through a simulated transition (a displacement field per sampled
instant of the modelled trajectory, never an interpolation between the end
states; an idealized change has none), the pressure amplitude along every
channel of a configuration's waveguide at one frequency, the frame model's
displacements and member stresses under a load case, and every drive's
position, force and power and the transition's cumulative energy as series.
Each dataset states its quantity, units, association and provenance
(computed), and the scene of a request lists only what was computed for it.
*Verification:* `ProgrammableServices.TheSceneShowsTheComputedConfigurationsTransitionAndFields`.

### RES-PGM-039 — The Programmable Structures workspace

A dockable panel, "Programmable Structures", shows the structures stored in
the project: the components with their kind, the joint that moves them,
mass and material; the connections with their current state and engagement;
the configurations, restored (an idealized change, recorded so) and compared
by their physical differences with the mechanisms that cause them; the
transition between two configurations planned from the actuators' limits and
simulated, its time, energy, peak forces, the reasons it is not feasible and
its limitations, played back on its own sampled motion and performed only
when feasible; the wave responses of the configurations compared on a plot
drawn from the computed numbers; the load paths; the transition's energy
ledger with its first-law check and the cost of keeping each configuration;
the manufacturing check and the STEP export with what the CAD file loses.
The structure's state is shown in the main scene as objects of the existing
geometry kinds, grouped per structure (a display of the state: the structure
stays the source). Every action goes through the service of RES-PGM-040 and
every change is one undoable step.
*Verification:* `ProgrammablePanelTest.TheStructureItsConfigurationsAndTheirPhysicalDifferences`, `ProgrammablePanelTest.ATransitionIsSimulatedPlayedBackAndPerformedOnlyWhenFeasible`, `ProgrammablePanelTest.TheWaveResponsesAreDrawnFromTheirNumbers`.

### RES-PGM-040 — The automation interface of programmable structures

`ProgrammableStructureService` (protobuf `resonant.v1.ProgrammableStructureService`,
the automation server, the Python client and the MCP tools) gives every
programmable-structure operation by name: the catalog; the stored
structures; evaluations (describe, check, compare, kinematics, connectivity,
path, plan, transition, sequence, structural, loadPaths, ports, wave,
waveCompare, cell, ledger, holding, economics, manufacturing, export, scene)
that change nothing; and the design edits, state changes and performed
transitions as undoable changes of the project. A client goes through the
same validation and physical checks as the workspace: an invalid design, an
impossible configuration or an infeasible transition is refused with its
reasons, never written.
*Verification:* `ProgrammableServices.TheCatalogTheStructuresAndEvaluationsThatChangeNothing`, `ProgrammableServices.StateChangesAndEditsGoThroughTheCoresChecksAsUndoableSteps`, `ProgrammableServices.ATransitionMovesTheStructureOnlyWhenItIsFeasible`, `python/tests/test_programmable_api.py`.

### RES-PGM-041 — PWS-1, the programmable acoustic wave structure

The application carries a complete reference design built only from the
supported capabilities: PWS-1, a square 40 mm aluminium waveguide (inlet,
junction, a through branch and a side branch) bolted to a frame that stands on
rubber mounts, a sliding steel gate plate in each branch on a prismatic joint
with a linear drive (stated force, speed, acceleration, efficiency, holding
and standby power, guide friction), and three side Helmholtz resonators on the
through branch behind bistable solenoid covers (stated switch time and
switching energy per cover). Its three configurations are engineering
objectives, not results: A, direct transmission (through path open, side path
closed, resonators covered); B, resonant attenuation (A with the resonators
open); C, redirected propagation (through path closed, side path open,
resonators covered). Dimensions and actuator characteristics are illustrative
and stated as such; materials are the library's (`mat-aluminum`, `mat-steel`).
The design is a valid structure in all three configurations, and the example
project `examples/programmable/pws-1.resonant` holds it with its scene.
*Verification:* `Pws1.TheReferenceDesignIsAValidStructureInItsThreeConfigurations`.

### RES-PGM-042 — The PWS-1 reconfiguration study

A reproducible study (`coupling::pws1Study`, the service evaluation
`referenceStudy`) computes for every configuration its geometry (gate plate
positions, joint coordinates, the sealed resonators, the geometry revision),
connectivity (the topology metrics), material assignments, boundary
conditions (the ports, the mounts), the resonators' lumped resonance, the
transmission per port, reflection and absorption over the band and at the
resonance, the first-law check of an operating interval at the resonance, the
structural response of each closed gate plate under the largest pressure
difference across it (deflection, stress, first bending frequency, from the
finite-element frame model), the holding power, its limitations and the
fidelity of each model; for the transitions A -> B -> C -> A their
feasibility with the reasons, duration, actuator work, electrical and
switching energy, the frame's transient on its mounts and the change of the
band transmission; and whether every configuration is reachable under the
modelled constraints. Its manifest names the application version, the schema,
the design key and revisions, the settings and the models; the same inputs
give the same study.
*Verification:* `Pws1.TheStudyComputesWhatEachConfigurationDoesAndWhetherItCanBeReached` (routing from the network, attenuation at the resonance, the closed plate against 5 F L^3 / (384 E I) and (pi / 2 L^2) sqrt(E I / (rho A)), reachability, reproducibility).

### RES-PGM-043 — Demo Q, Matter That Reconfigures

A Demo Studio demonstration, "Q. Matter That Reconfigures"
(`demo-q-matter-that-reconfigures`), runs in ten scenes on the existing
timeline, camera, captions and export: a static structure and its wave
response; architected matter (a periodic resonator cell and its stop band);
an adaptive resonator (Demo P's retuning loop); the programmable structure's
components, joints and connection topology; configuration A; the transition
A -> B with its time and energy; configuration B against A; the gates' motion
to C sampled from the simulated transition, and C's redirected response; the
comparison of transmission, reflection, resonance, structural response and
energy; and the conclusion. Every number is computed in the run by the
Programmable Structures panel (run `programmable.study`, show panel
`programmable` with a view) or the Adaptive Systems panel; captions state
their provenance, the switch-modelled covers are captioned as idealized, and
the study is written into the run folder.
*Verification:* `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults`.

### RES-PGM-044 — Programmable structures in the Experimental Laboratory

The laboratory compares measurements with three programmable models:
`programmable.transmission` (transmitted / incident power to a port over
frequency, one configuration's waveguide), `programmable.joint-trajectory` (a
joint's coordinate over the simulated transition, its time history) and
`programmable.transition-energy` (the transition's electrical and switching
energy). A measurement of a programmable structure records the configuration
state during its acquisition - the structure, the configuration, the state
and its revisions, or the measured transition - in its acquisition record or
in an imported file's metadata lines (`structure`, `configuration`,
`geometry revision`, `transition: <from> -> <to>`), next to the source,
calibration, units, sampling, time base, placement, environment and
uncertainty the laboratory already records. A comparison with a
programmable model is refused when the measurement does not say which state it
was acquired in, or names another configuration, transition or geometry. A
model link of kind `programmable-structure` follows the design and the saved
configurations (a changed design or a redefined configuration makes a
comparison stale; moving the structure does not). Synthetic, simulated and
measured data stay labelled as the laboratory labels them, and nothing is
called validated without independent measurements.
*Verification:* `ProgrammableLaboratory.ThePredictionsAreTheStructuresModelsAgainstClosedForms` (the transfer-matrix transmission of configuration A, the drive's trapezoid, 3 x 0.1 J and 2 (f d / eta + P_h T) + 0.3 J), `ProgrammableLaboratory.AMeasurementIsComparedOnlyInTheStateItWasAcquiredIn`.

### RES-PGM-045 — Verification, fidelity classes and the milestone's acceptance

Every test item of the milestone's verification section (22.1 geometry and
configuration, 22.2 connectivity and topology, 22.3 reconfiguration
mechanics, 22.4 structural physics, 22.5 wave physics, 22.6 control and
actuation, 22.7 energy accounting, 22.8 GUI and automation) is mapped to the
automated test that performs it and the independent reference it is compared
with - a closed form computed from the inputs, a tabulated value, or a second
formulation - in `docs/programmable/PROGRAMMABLE_STRUCTURE_VALIDATION.md`;
an item without such a check is listed there as open, not as passed. Where the
earlier stages compared configurations only with each other, closed forms
check them per configuration: a connection created and removed (the graph,
its connected components, the path graph's algebraic connectivity, the
configurations that named it made stale); one cantilever in five
configurations (tip stop free, sprung or clamped, a compliant root mount, a
hooked tip weight) against Euler-Bernoulli statics, root stress, strain energy,
reactions, the frequency equations of each boundary condition and the exact
tip receptance; a gate that shuts a branch of a T junction against the
junction's split and the quarter-wave stub; a transition the drive cannot make
refused with the structure unchanged, a feasible one completed and kept with
the project file; a structure created and deleted through the service as
undoable steps. Every capability states its fidelity class in one vocabulary
(geometric configuration only, kinematic transition, dynamic mechanical
transition, quasi-static reconfiguration, fully simulated transition, static,
configuration-dependent or time-dependent wave analysis, homogenized
material model, explicit unit-cell model, finite-structure model,
experimentally calibrated, independently validated, graph-level connection
change, idealized switch): the catalog of the service lists each capability's
classes and model and the classes no capability claims (quasi-static
reconfiguration, fully simulated transition, time-dependent wave analysis,
homogenized material model, experimentally calibrated, independently
validated). The milestone's completion criteria are classified there one by
one, and the capabilities it defers are listed in the roadmap.
*Verification:* `ProgrammableVerification.AConnectionAddedAndRemovedChangesTheGraphAndTheConfigurationsThatNamedIt` (2 (1 - cos(pi / 4))), `ProgrammableVerification.ACantileverFollowsTheEulerBernoulliClosedFormsInEveryConfiguration` (P L^3 / (3 E I), P / (k + 3 E I / L^3), P / k_t + P L^2 / k_r + P L^3 / (3 E I), P L^3 / (192 E I), P L c / I, P^2 L^3 / (6 E I), rho A L + M), `ProgrammableVerification.ItsModesAndForcedResponseFollowTheFrequencyEquationsOfEachConfiguration` (1 + cos cosh = 0, cos cosh = 1, the tip-mass and tip-spring equations, the exact tip receptance), `ProgrammableVerification.AGateThatShutsABranchTurnsItIntoAQuarterWaveStub` (1/9, 4/9, 4 cot^2 / (1 + 4 cot^2)), `ProgrammableVerification.AFailedTransitionChangesNothingAndACompletedOneIsKeptWithTheProject`, `ProgrammableVerification.TheServiceCreatesAndDeletesAStructureThroughTheCoresChecksAsUndoableSteps`, `ProgrammableVerification.EveryCapabilityStatesItsFidelityClassAndWhatItDoesNotClaim`, `ProgrammablePanelTest.TheStateConfigurationsAndTransitionHistoryAreKeptWithTheProjectFile`; the catalogue `docs/programmable/PROGRAMMABLE_STRUCTURE_VALIDATION.md`.
