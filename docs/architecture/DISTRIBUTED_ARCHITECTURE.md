# Distributed physical systems: architecture

Prompt 38, *distributed physical intelligence and cooperative wave systems*
(REQ-CHAT-20261128-173..180, requirements `docs/requirements/distributed_physical_systems.md`,
RES-DPS; decisions ADR-000281, ADR-000283; physics of the network operator
`docs/physics/DISTRIBUTED_NETWORK.md`).

A distributed physical system is a set of spatially separated physical nodes. They act on
one another through **physical couplings** and exchange messages through **information
channels**. The two relations are kept apart throughout. This document is the audit that
came before the model (RES-DPS-001). It says what is reused for what, the dependency map, the
data model, and the order of the stages.

## The audit: what exists and what it is reused for

| Capability | Where | Used for | State |
|---|---|---|---|
| Project extensions | `project/Project.h` (`Project::extensions`), the per-module `workspaceOf` / `storeWorkspace` convention | the `distributed` extension | works; no cross-extension integrity at load, so each module resolves its own references |
| Programmable structures | `programmable/` (`Structure`, `Component`, `Connection`, `ConnectivityGraph`) | what a reconfigurable node is, referenced by id | works; its graph is mechanical and inside one structure, with no separated nodes or information links. It is referenced, not generalized |
| Field-programmable materials | `fpcm/` (`FieldResponsiveMaterial`, `ProgrammableRegion`, `ControlChannel`, `StateSnapshot`, `Mechanisms`) | a node's programmable region, referenced by id; the control chain of stage 4 | data and catalogue only: all 12 mechanisms are interfaces, none executed; no switching-time or switching-energy fields yet |
| Physical computing | `computing/` (`PhysicalNetwork`, `Encoding`, `Readout`, `Quantity`, `Identity`, `Provenance`) | the shared primitives `Quantity`, `Identity`, `Provenance`; encodings, detection and error probabilities for wave-mediated messages (stage 3); a signal-processing node, referenced by id | its networks are not kept in the project; a "channel" there is an excitation or readout port, not a message channel |
| Adaptive systems | `dynamics/` (`StateModel`, integrators), `control/` (`LinearSystem`, `KalmanFilter`, `ExtendedKalmanFilter`, `LuenbergerObserver`, `PidController`, `SensorModel`, `ActuatorModel`, `ClosedLoop`), `coupling/Adaptive*` | local estimators, sensors, actuators and loops (stage 3); stability by linearization (stage 3) | single-plant, centralized loops; no unscented filter; sensors have no drift; no multi-agent coordination |
| Coupled oscillators | `oscillators/` (`Network`, `NonlinearNetwork`, `TunableNetwork`) | lumped mechanical couplings, coupled resonators (stage 2) | works, index-based |
| Acoustic propagation | `acoustics/Propagation.h` (`FreeFieldModel`), `acoustics/InverseDesign.h` (`propagationMatrix`), `acoustics/DuctNetwork.h`, `acoustics/Focusing.h`, `acoustics/Medium.h` | the frequency-domain transfer between node apertures and the network operator (stage 2) | free field and plane-wave ducts work; reflection and scattering only through FDTD |
| Full-wave acoustics | `fdtd/` (`run`, `prepare`) | the reference check of the network model, and couplings through structures (stage 2) | works; transient and costly |
| Energy accounting | `accounting/` (`Ledger`, `AccountingSystem`, `evaluate`) | network ledgers: nodes as entities, physical couplings as exchanges; information channels never enter a ledger (stage 5) | works |
| Sensors, clocks, laboratory | `experiments/` (`ClockDomain` with offset, drift and uncertainty; synchronization; calibration), `laboratory/` (import, compare, calibrate, validate) | node clocks (stage 3); measurement association and validation (stage 7) | works; the laboratory's model links need a distributed-system kind (stage 7) |
| Optimization | `optimization/` (problems, engine, robust, multi-fidelity) | centralized and decentralized optimization (stage 5) | works for one problem; no decomposition across agents |
| Visualization, Demo Studio, automation | `visualization/`, `demo/`, `services/`, `proto/resonant/v1/` | the studio, the network views, Demo U and the service (stages 6 and 7) | stage 6: the Distributed Systems panel, the datasets of the visualization data model, `DistributedSystemService` (its MCP tool rows still open; `docs/distributed/STUDIO_AND_AUTOMATION.md`); Demo U is stage 7 (delivered, `docs/distributed/DEMO_U.md`) |

**Not found, and not claimed:**

- a message or packet model;
- a multi-agent or consensus algorithm;
- node-to-node elastic, thermal or electrical network solvers;
- near-field electromagnetic coupling;
- an unscented Kalman filter.

The coupling catalogue lists the missing solvers as *interface*.

## Dependency map

```
src/core/distributed  (this module: description only, no physics)
   |-- computing       Quantity, Identity, Provenance
   |-- programmable    structures and components            (references, resolved)
   |-- fpcm            programmable regions and materials   (references, resolved)
   |-- matter          architectures                        (references, resolved)
   `-- project         the extension "distributed"

coupling/Distributed*  (stage 2 on: the physics, in coupling; DistributedNetwork, DistributedFullWave)
   |-- acoustics       FreeFieldModel, propagationMatrix, DuctNetwork, Focusing, Medium
   |-- fdtd            run: the full-wave reference
   |-- oscillators     springs, dampers, coupled resonators
   |-- control         sensors, actuators, estimators, linearization   (stage 3)
   |-- computing       encodings, readout, error probabilities          (stage 3)
   |-- fpcm + coupling/ProgrammableTransitions  material-state control  (stage 4)
   |-- accounting      network ledgers                                  (stage 5)
   `-- optimization    centralized and distributed optimization         (stage 5)

coupling/Distributed{Session,Operations,Analysis,Visualization}  (stage 6: the operation session,
   the named edits and evaluations, inspection and analysis, the datasets; visualization/ for the data model)
services/DistributedServices, proto/resonant/v1/distributed  (stage 6: the service and the API)
app/DistributedPanel, NetworkView  (stage 6: the Distributed Physical Systems Studio, its map, and the
   visualization workspace for its datasets)
```

## What is reused, extended or new

- **Reused unchanged:**
  - acoustic propagation, FDTD, coupled oscillators, the estimators and the sensor and
    actuator models;
  - encodings and readout, accounting, optimization, the laboratory;
  - the project extension convention;
  - `computing::Quantity`, `Identity` and `Provenance`. These would be better in
    `foundation`; that move is left to the physical-computing track.
- **Extended later:**
  - the laboratory's model-link kinds (stage 7);
  - the sensor models' drift (stage 3);
  - the fpcm mechanisms' execution (stage 4, with the field-programmable materials track).
- **New** (stage 1, `src/core/distributed`):
  - nodes with interfaces;
  - physical couplings with the catalogue of coupling models;
  - information channels with transports and message kinds;
  - regions and measurable objectives;
  - the relation of two nodes.
- **Executed since stage 3:** a local policy whose law is in the catalogue
  (`distributed::coordinationLaws()`) runs in `coupling/DistributedCoordination` with its
  sensors, clock and messages (`docs/physics/DISTRIBUTED_CONTROL.md`); a learned policy stays
  declared (no training data).
- **Executed since stage 4:** material ports on the `piezoelectric.shunt-stiffness` mechanism,
  through the chain command -> actual shunt -> Y_eff -> network
  (`docs/physics/DISTRIBUTED_MATERIALS.md`). **Partial:** the other fpcm mechanisms have no
  port model.
- **Operated since stage 6:** the coordination run is a resumable engine
  (`CoordinationEngine`; `runCoordination` is it stepped to its end) with faults, moves, changes
  of the medium and operating states scheduled while it runs; the studio, the service and the
  automation clients use the same named edits and evaluations
  (`docs/distributed/STUDIO_AND_AUTOMATION.md`, ADR-000303).
- **Cannot yet be modelled with sufficient fidelity:**
  - elastic, thermal and electrical couplings between separate nodes;
  - near-field electromagnetic coupling;
  - reflection from and transmission through structures between the nodes. The network
    operator (stage 2) has scattering by the nodes themselves (compact apertures, multiple
    scattering solved), not by walls or obstacles; its full-wave reference holds the free
    medium and the nodes' resonators only.

## The data model

- **`System`:** an environment (named quantities: density, sound speed, temperature), nodes,
  physical couplings, information channels, regions and objectives. `validate()` checks
  every rule of RES-DPS-002..006.
- **`Interface` port models (stage 2):** what sits behind an interface, from a catalogue
  (`portModels()`): a rigid aperture, a lumped impedance, a Helmholtz resonator, a lumped
  mechanical coordinate, each with exactly its parameters.
- **`Node`:** identity, kind and position. Its models are referenced by kind and id. It has
  interfaces (a message port has the domain *information*), boundary conditions, a fidelity
  and the solvers it depends on. Its state values carry their origin (simulated, measured,
  estimated). Its local control holds sensor and actuator declarations, objectives, a policy
  declaration, a mode and a decision history.
- **`PhysicalCoupling`:** a mechanism, two endpoints (node and interface), the direction, a
  model of the catalogue with exactly its parameters, the path and the band.
- **`InformationChannel`:** a source and destinations, the message kinds it carries, its
  transport (digital, acoustic, mechanical, hybrid), and the couplings a wave-mediated
  transport travels through. Latency, bandwidth and loss are stated.
- **`relation(a, b)`:** independent, physical only, information only, or both.
  `physicalNeighbours(n)` gives the nodes a node acts on. `informationSources(n)` gives what
  it can hear from.
- **Persistence:** the extension `distributed`, schema 1. `unresolvedReferences` checks the
  references against the project.

## The network operator (stage 2)

`coupling/DistributedNetwork` assembles y(w) = H(w) x(w) from the port and coupling models:

- **Acoustic part:** one modified-nodal linear system over the apertures, containing:
  - free-field mutual radiation from `acoustics::FreeFieldModel`;
  - duct admittances from `acoustics::ductWavenumber`;
  - Helmholtz devices from `manipulators::helmholtzImpedance`;
  - lumped impedances.

  Multiple scattering is solved, not approximated. The independent-response and
  single-scattering orders are reported as paths and as the error of adding independent
  responses.
- **Mechanical part:** an `oscillators::Network` solved by `oscillators::drivenResponse`.
- **Results:** energy per port, per coupling and in total, with the far-field integral as the
  independent check. Also: region analysis (interference, contributions, power gain against
  concentration), port influence and sweeps.

`coupling/DistributedFullWave` runs the same acoustic network through `fdtd::run`, with
`fdtd::GridResonator` for the Helmholtz ports, as the fully coupled spatial reference.
`acoustic.fdtd` couplings are computed only there.

`coupling/HarvesterArrays` solves mutual radiation for harvesters in one baffle. It is
specific to that device and to a half-space, so it was not generalized; the network operator
is the general free-space form.

## Stages

| Stage | Request | Delivers |
|---|---|---|
| 1 | REQ-CHAT-20261128-173 | this audit, the data model, the separation of the two relations, persistence |
| 2 | -174 | coupling models executed: the network transfer operator from the acoustic solvers, energy and phase between nodes, the FDTD reference |
| 3 | -175 | sensing, estimation, local control, coordination architectures, messages, timing and synchronization |
| 4 | -176 | cooperative field-programmable materials: control input, then material state, then constitutive response, then network response |
| 5 | -177 | faults and recovery, distributed optimization, network energy accounting |
| 6 | -178 | the Distributed Physical Systems Studio, visualization, automation and MCP |
| 7 | -179 | laboratory integration, CAN-1 and Demo U (delivered: `coupling/DistributedLaboratory`, `coupling/DistributedCan1`, ADR-000319, `docs/distributed/EXPERIMENTAL_VALIDATION.md`, `CAN_1_REFERENCE_STUDY.md`, `DEMO_U.md`) |
| 8 | -180 | numerical integrity and model fidelity (delivered: `coupling/DistributedIntegrity` - the model cards and the integrity checks of a run, the run's own warnings and books, ADR-000321, `docs/distributed/NUMERICAL_INTEGRITY.md`) |
