# Programmable Structures: Visualization, Workspace and Automation

**Requirements:** `docs/requirements/programmable_structures.md` RES-PGM-038..040
**Decision:** ADR-000258
**Code:** `src/core/coupling/ProgrammableVisualization.h`, `ProgrammableOperations.h`, `ProgrammableSceneSync.h`;
`src/core/services/ProgrammableServices.cpp`; `proto/resonant/v1/programmable/programmable_service.proto`;
`src/app/ProgrammablePanel.h`, `ProgrammableController.h`
**Tests:** `tests/core/test_programmable_services.cpp`, `tests/app/test_programmable_panel.cpp`, `python/tests/test_programmable_api.py`
**Status:** current (stage 8 of Prompt 35)

The analyses of stages 1 to 7 reach the user through the existing
architecture: the visualization data model of milestone 28, one application
service, the protobuf automation interface with its Python client and MCP
tools, and a dockable panel. Nothing here computes physics of its own.

## Datasets (RES-PGM-038)

`programmableScene` assembles the datasets a request asks for, grouped by
domain. Each is a `visualization::FieldDataset` with its quantity, unit,
association and provenance `computed`.

| Domain | Dataset | Presentation |
|---|---|---|
| geometry | the occupied shapes of the components at their poses in a state: a triangle mesh, one region per component, the stowed ones flagged | surface |
| connectivity | every joint and connection as a line between its attachment points, with its engagement in the state (categories) | lines |
| transition | the start geometry with a displacement field per sampled instant of the simulated trajectory (a series on simulated time) | deformed geometry |
| wave | the pressure amplitude along every channel's axis of a configuration's waveguide at one frequency (peak, e^{+j omega t}) | line plot along the channels |
| mechanical | the frame model's node displacements (vectors) and member stresses (cells) under a load case | deformed geometry |
| actuation | each drive's position, force and power through a transition | plot |
| energy | the transition's cumulative actuator work and electrical input | plot |

A transition dataset is the modelled trajectory: an idealized change (the
designer placing the structure) has no transition dataset, and the end states
are never interpolated.

## The scene display

`syncScene` shows a state in the project's scene as objects of the existing
geometry kinds (box, sphere, cylinder) under one group per structure, so the
main view and every other tool see the configuration. The objects are a
display: the structure document stays the source, and each component records
the id of its scene object. A capsule is drawn as a cylinder of its length
plus its two radii, stated in the object's name.

## The service and the interface (RES-PGM-040)

`ProgrammableStructureService` holds the operations by name
(`coupling/ProgrammableOperations.h` lists them with their parameters). A
request names a structure stored in the project or carries one inline.

| RPC | Does | Changes the project |
|---|---|---|
| `GetProgrammableCatalog` | kinds, shapes, joints, engagements, mechanisms, actuator models, constraints, evaluations, edits, state changes, fidelities; each capability's fidelity classes (`fidelityClasses`, in the vocabulary `fidelityVocabulary`) and the classes no capability claims (`notClaimed`, RES-PGM-045, `PROGRAMMABLE_STRUCTURE_VALIDATION.md`) | no |
| `ListProgrammableStructures` | the stored structure documents | no |
| `EvaluateProgrammable` | one evaluation (describe, check, compare, kinematics, connectivity, path, plan, transition, sequence, structural, loadPaths, ports, wave, waveCompare, cell, ledger, holding, economics, manufacturing, export, scene) | no |
| `SetProgrammableStructure` / `DeleteProgrammableStructure` | store or remove a whole document | yes, undoable |
| `EditProgrammableStructure` | one design edit | yes, undoable |
| `ConfigureProgrammableStructure` | save, define, remove, restore, setState, showInScene | yes, undoable |
| `PerformProgrammableTransition` | plan, simulate and, when feasible, move the structure | yes, undoable |

A client goes through the core's validation and physical checks: an invalid
design, an impossible configuration or an infeasible transition is refused
with its reasons and nothing is written. The MCP tools carry the same names in
snake case (`evaluate_programmable`, `perform_programmable_transition`, ...),
read-only for the evaluations.

## The panel (RES-PGM-039)

"Programmable Structures" (Panels menu) has a tab per concern:

* **Structure** - components with kind, the joint that moves them, mass and
  material; the design's validity and revisions.
* **Connections** - every connection with its state and engagement; the
  topology metrics of the current state.
* **Configurations** - restore (an idealized change, recorded so) and compare
  two configurations by their physical differences, each with the mechanisms
  that cause it; differences no mechanism explains are listed.
* **Transitions** - plan and simulate a transition from the actuators'
  limits: feasibility and the reasons against it, duration, energy, peak
  forces and speeds, limitations; a slider plays back the simulated samples
  (and shows the one under it in the scene); perform moves the structure only
  when the transition is feasible; a sequence through the saved
  configurations.
* **Waves** - the wave responses of the configurations compared: band means
  per port, the dominant port and a plot of the transmission to a chosen port,
  drawn from the computed curves.
* **Mechanics** - the load paths of the configurations under a load case.
* **Energy** - the transition's ledger with its first-law check and the cost
  of keeping each configuration.
* **Manufacturing** - the manufacturing check against stated constraints and
  the STEP export with what the CAD file loses.

Every action calls the service through the GUI's own session; every change is
one undoable step.

## Limitations

* The scene display uses the existing primitive kinds: capsules are drawn as
  cylinders; no deformed shapes are written into the scene (the deformation is
  a dataset).
* The panel's plot is the application's line plot.
