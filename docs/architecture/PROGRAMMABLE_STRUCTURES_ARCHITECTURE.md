# Programmable Structures: Audit and Architecture (Prompt 35)

**Requirements:** `docs/requirements/programmable_structures.md` (RES-PGM-001 and later)
**Decision:** ADR-000258
**Request:** REQ-CHAT-20261128-133 (stage 1 of 10; the stages are REQ-CHAT-20261128-133..142)
**Status:** current

Prompt 35 asks for structures whose geometry, connectivity, material state and
mechanical configuration can be deliberately changed, with a mechanism, a
transition, an energy cost and a calculated consequence for every change. This
document records the audit made before the first line of the capability was
written (by reading the sources and their tests, not the names), the map of
what is reused, what is missing, and the architecture that the ten stages
build.

## 1. Audit: what the application computes today

Each entry names what exists, where, how it is verified, and how the
programmable structures use it.

| # | Area | What exists (verified in the sources and tests) | Use for programmable structures |
|---|---|---|---|
| 1 | Architected matter (M32) | `src/core/matter`: architectures with regions, stacks, interfaces, fields, revisions (SHA-256 of the canonical document) with lineage records; an `Adaptive` record (`static`, `passive-adaptive`, `externally-controlled`, `reconfigurable`) with named states - data only, validated, read by nothing else; `Manufacturing.h` checks layer thickness, feature size, aspect ratio, dimension, temperature, residual stress, material classes, repeatability (`test_matter_architecture`, `test_matter_manufacturing`) | a component's material is a reference to a library material, a matter architecture or a metastructure cell with its revision (never a copy); the matter `reconfigurable` states can be named by component material states; manufacturing checks are reused in stage 4 (there is no clearance or interference check to reuse) |
| 2 | Metamaterials and engineered wave structures (M31) | `src/core/metastructure`: lattices, unit cells (regions, embedded resonators, interfaces, string-keyed parameters `setParameter`), assemblies with defects and grading, reciprocal paths, band structures and gap finders, six fidelity classes; dispersion by plane-wave expansion (`acoustics/BlochAcoustics`, fluids only, refuses embedded resonators), layered transfer matrices (`acoustics/LayeredAcoustics`), lumped Bloch chains (`oscillators/BlochLattice`), the Bloch rod (`mechanics/Bloch`), the mass-in-mass lattice (`mechanics/LocallyResonantLattice`), the Helmholtz-loaded duct (`manipulators/ResonatorDuct`, identical cells only) (`test_metastructure_model`, `test_acoustic_bloch`, `test_locally_resonant`, `test_resonator_duct`, `test_periodic_layers`) | a reconfigurable unit cell is a unit cell whose parameters a configuration sets through a declared mechanism; configuration-dependent dispersion runs the existing solvers per configuration (stage 5); a finite structure with cells that differ is new |
| 3 | Adaptive resonant systems (M34) | `src/core/dynamics` (state model, RK4, Dormand-Prince, stability, continuation), `src/core/control` (PID, pole placement, observers, Kalman filters, sensor models, `ActuatorModel` with saturation, rate limit, lag, backlash, holding power, energy per travel; `SafetyMonitor`), `oscillators/TunableNetwork` (tunable springs and dampers with the parametric work of tuning in the ledger), `coupling/AdaptiveLoop` (tracking, retuning, a supervisor picking the unit to retune), study kinds run by `AdaptiveSystemsService` and stored in the project extension `adaptive` (`test_actuators`, `test_controllers`, `test_closed_loop`, `test_tunable_network`, `test_adaptive_*`) | actuator mechanisms map to the control module's actuator models (stage 3); the transition and supervisory studies are study kinds of the same registry; the tunable-network ledger carries switchable stiffness; gain scheduling and a discrete-configuration supervisor are missing (stage 6). `docs/physics/ADAPTIVE_SYSTEMS.md` states "switchable inclusions, variable inter-cell coupling, reconfigurable boundaries ... are not implemented" |
| 4 | Nonlinear dynamics and coupled resonators | `oscillators/LumpedNetwork` (masses, springs, dampers by mechanism, modes, driven response with power by mechanism, RK4 with per-element work and a balance residual), `oscillators/NonlinearNetwork` (closed catalog incl. piecewise stiffness with a gap and regularized Coulomb friction), `EnergyTransfer` (`test_lumped_network`, `test_nonlinear_network`) | reduced-order models of switchable connections: a contact is a piecewise stiffness, a latch a stiffness switched with its energy accounted |
| 5 | Mechanical geometry and structural simulation | `mechanics/StructuralModel` with one element kind per model: 3D Euler-Bernoulli frames (2 nodes, 6 DOF, any orientation), plates, membranes, solids; `Analyses` static, modal (dense or shift-invert Lanczos), harmonic (direct or modal, Rayleigh or loss-factor damping), transient (Newmark, energy series); frame stress = axial + bending at the extreme fibre (`test_mechanics`) | configuration-dependent frames are frame models assembled per configuration (stage 4). Missing: end releases (hinges), point masses and discrete springs between nodes, geometric stiffness (buckling) - to be added inside `mechanics`, not duplicated |
| 6 | Mesh generation and geometry revisions | `mechanics/Meshing` (straight frame lines, plates, solids), `geometry` primitives and triangle meshes, `functional/Dependencies` content keys (`optimization::contentKey`, FNV-1a 64) with stale reasons | configurations are content-keyed with the same function; a frame mesh is regenerated per configuration from component frames - there is no moving mesh |
| 7 | Dynamic material state | `materialstate` (definitions separate from states, state records, history), constitutive models in the domains (`test_material_state_model`) | a component's material states name the mechanism that changes them; geometric, topological and material changes are kept apart in the configuration |
| 8 | Functionally graded and anisotropic materials | `matter` fields and laminates, `mechanics/Laminate` | referenced by assignment; not changed by this milestone |
| 9 | Interfaces and contact | Solid20 interface elements with bonded / separated factors (`LayeredSolid`), metastructure `CellInterface` conditions, nonlinear piecewise stiffness | the connection states (disconnected, contact, compliant, rigid, controlled) are mapped onto these models by the analyses |
| 10 | Acoustic propagation and waveguides | `LayeredAcoustics` 2x2 transfer matrices, `Helmholtz` (impedance, stepped duct), `Horn` (Webster), `ResonatorDuct` (periodic shunt resonators), the full-wave FDTD solver in 2D and 3D with probes, energies and lumped resonators (CPU), `fdtd/WaveExperiment` configurations by object visibility (`test_layered_media`, `test_helmholtz`, `test_fdtd`, `test_living_wave_engine`) | there is no duct network (junctions, branches, switchable apertures): a plane-wave network built on the existing 2x2 matrices is new (stage 5); finite-structure checks reuse FDTD |
| 11 | Electromechanical and piezoelectric models | `mechanics/PiezoelectricBeam`, `PiezoelectricSolid`, `conversion/Transduction` (the Electric Bell chain) | a piezoelectric actuator's electrical energy (stage 3) and harvesting configurations (stage 7) reuse these |
| 12 | Actuators and controllers | see 3; `mechanics/MechanicalComponents` `ActuatorComponent` is a force with "physical device not modelled" | `ActuatorModel` has one output quantity, no force-stroke pair and no efficiency: stage 3 adds the transition-mechanics actuator description on top of it |
| 13 | Optimization and inverse design | `optimization` with continuous, integer and categorical variables, roles including Configuration and Activation, eight algorithms, adapters registered in `coupling/OptimizationRegistry` (`test_optimization`) | discrete configuration choices are categorical variables of a new adapter (stage 6) |
| 14 | Experimental Laboratory | `laboratory` studies with model links (a fixed list of kinds), dataset roles (raw, calibration, validation, holdout, reference, environment), comparisons with uncertainty, calibration, validation on independent data (`test_laboratory_*`) | a model-link kind for programmable-structure configurations and a predicted-response model (stage 9) |
| 15 | Universal Scientific Visualization Engine (M28) | `visualization` data model (points, grids, meshes with line, triangle, quad, tetra and hexa cells, fields with time and masks, provenance computed / measured / synthetic / derived / imported); adapters in `coupling/VisualizationAdapters`; scenes grouped by domain (`ElectricBellVisualization`) | configuration geometry, joint motion, connectivity and responses become datasets of this model (stage 8): no separate rendering architecture |
| 16 | Demo Studio | `demo` profiles, sequences with narrated, captioned steps and provenance, manifests, recording; domain actions dispatched in `app/DemoController` (`test_demo`, `test_demo_studio`) | Demo Q is a profile and sequence (stage 9) |
| 17 | Project serialization and versioning | `Project::extensions` keyed by feature, each with its own format and version; `migrateDocument` with migration steps; undoable changes through `Session::applyCopy` (`test_project`, `test_project_change`) | the extension `programmable` with its own format and schema version; the structure document reuses `migrateDocument` for its schema history |
| 18 | Manufacturing constraints and CAD export | see 1; `geometry/StepWriter` writes AP214 with one named faceted solid per product, no assembly tree, no transforms, no materials; STL (`test_matter_visualization`) | per-configuration export of named component solids (stage 4); assembly relationships and joint definitions are not representable in that writer and are stated as lost |

Nothing in the application implemented joints, hinges, revolute or prismatic
motion, linkages, kinematics or interference checks before this milestone; the
words occur only for kinematic hardening (plasticity) and wave interference.

## 2. Missing capabilities and where they are built

| Missing capability | Built in | Stage (request) |
|---|---|---|
| A design definition kept apart from the current configuration; component identity; versioned, content-keyed configurations; save, restore, compare | `src/core/programmable` | 1 (REQ-CHAT-20261128-133) |
| Dynamic geometry: forward kinematics of a joint tree | `src/core/programmable` | 1 (tree), 2 (closed loops by constraints) |
| Reconfigurable topology, joints and connections, switchable interfaces, geometric constraints, interference checks, connectivity graph | `src/core/programmable` | 2 (REQ-CHAT-20261128-134) |
| Actuator-driven configuration changes, transition planning, feasibility, transition work and energy, transients, scheduling | `src/core/programmable` (planning), `control` (actuators), `coupling` (mechanics of the transition) | 3 (REQ-CHAT-20261128-135) |
| Configuration-dependent structural response, load paths, structural validity, configuration-dependent material properties, manufacturing, tolerance, CAD export | `mechanics` (frame releases, point masses, springs, geometric stiffness), `coupling` | 4 (REQ-CHAT-20261128-136) |
| Configuration-dependent dispersion and finite-structure transmission, programmable waveguides and wave routing | `acoustics` (plane-wave duct network), `coupling` | 5 (REQ-CHAT-20261128-137) |
| Configuration planning and optimization, sequence optimization, supervisory and transition-aware control | `optimization` adapter and `control`, `coupling` | 6 (REQ-CHAT-20261128-138) |
| Reconfiguration energy accounting and economics | `accounting` ledgers built in `coupling` | 7 (REQ-CHAT-20261128-139) |
| Visualization, the Programmable Structures workspace, services, automation and MCP | `coupling`, `services`, `app`, `proto`, `python` | 8 (REQ-CHAT-20261128-140) |
| Experimental validation, PWS-1, Demo Q | `laboratory`, `coupling`, `demos` | 9 (REQ-CHAT-20261128-141) |
| Verification, fidelity statements, governance | tests (`tests/core/test_programmable_verification.cpp`), the catalog's fidelity classes (`coupling/ProgrammableOperations`), `docs/programmable/PROGRAMMABLE_STRUCTURE_VALIDATION.md` | 10 (REQ-CHAT-20261128-142) |

## 3. Architecture

```text
src/core/programmable          the description (no physics, no coupling)
    ProgrammableStructure.h    components, joints, connections, mechanisms, sensors,
                               configuration states, configurations, transition records,
                               design history, retired ids
    StructureDesign.h          design edits (validated, revisioned), design and state rules
    Configurations.h           forward kinematics, content-keyed revisions, save / restore /
                               compare, the record of every state change
    LoopClosure.h              constraints and the closure of kinematic loops (stage 2)
    Interference.h             convex distances, clearances, the envelope, path checks (stage 2)
    ConfigurationCheck.h       whether a state is a physical configuration (stage 2)
    Connectivity.h             the connectivity graph, mechanical elements, switching (stage 2)
    Actuation.h                actuator characteristics and their command model (stage 3)
    TransitionPlanning.h       transition plans from the actuators' limits (stage 3)
    Scheduling.h               triggers, dwell and fallback (stage 3)
    Serialization.h            the versioned document and the project extension
        |
        | read by
        v
src/core/coupling              the physics of a configuration: frame models, duct networks,
                               dispersion, transition mechanics, ledgers, datasets (stages 3-9)
        |
        v
src/core/services, app, proto  the workspace and the automation interface (stage 8)
```

* **Design and state are different things.** The design is what the structure
  is made of; a configuration is a physical state of that design. Editing the
  design bumps the structure revision and is recorded; changing the state never
  does. Saved configurations are never rewritten by a design edit: one that no
  longer fits is reported stale and cannot be restored.
* **Every variable has a mechanism.** A configuration sets the coordinates of
  movable joints, the states of switchable connections, the material states of
  components and whether stowable components are in service. Every one of
  these is tied to a declared mechanism (an actuator, an operator's hand, a
  material stimulus). A comparison names the mechanism of every difference and
  lists as unexplained any change that nothing in the design can cause.
* **Kinds of change are kept apart.** Geometric (joint coordinates, stowing),
  topological (connection states, boundary conditions as connections to the
  ground) and material-state changes have separate content-keyed revisions, so
  a result can say which kind of change it depends on.
* **Connection states have a physical meaning.** Disconnected, contact
  (unilateral, with a contact stiffness or rigid), compliant (a spring-damper
  with stated stiffness), rigid, controlled (an actuator force). A rigid or
  disconnected state carries no stiffness (the engagement is its meaning); a
  compliant state must carry one; a controlled state needs an actuator.
* **No teleporting.** A state set by the designer is recorded as an idealized
  transition ("placed in the state, not moved there"); the transition
  analyses record their path with its fidelity: kinematic, quasi-static or
  dynamic.
* **Identity is permanent.** Ids never change and are never reused; removing
  an item retires its id. Components keep the revision that created them.

## 4. Generality for later prompts

Prompt 40 (the Vibrational Matter Fabricator) and Prompt 41 (field-programmable
matter) change matter with external fields. The description already separates
the mechanism from what it changes: a `material` mechanism names a stimulus that
puts a component's material in a state, and a mechanism carries its own
parameters. A field-driven mechanism is a later mechanism kind with its own
model; the configuration, comparison, revision and transition records do not
change. Nothing of those prompts is implemented here.
