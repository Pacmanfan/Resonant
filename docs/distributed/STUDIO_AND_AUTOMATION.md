# Distributed Physical Systems Studio, Visualization and Automation

**Requirements:** `docs/requirements/distributed_physical_systems.md` RES-DPS-032..037
**Decision:** ADR-000303
**Code:**

- `src/core/coupling/DistributedCoordination.h` (`CoordinationEngine`)
- `DistributedSession.h`
- `DistributedOperations.h`
- `DistributedAnalysis.h`
- `DistributedVisualization.h`
- `src/core/services/DistributedServices.cpp`
- `proto/resonant/v1/distributed/distributed_service.proto`
- `src/app/DistributedPanel.h`, `DistributedController.h`, `NetworkView.h`, `SceneDatasets.h` (a scene's datasets into the visualization workspace), `src/app/forms/DistributedPanel.ui`

**Tests:** `tests/core/test_distributed_studio.cpp`, `tests/app/test_distributed_panel.cpp`,
`python/tests/test_distributed_api.py`
**Example:** `examples/distributed/cooperative-focusing.resonant`
**Status:** current (stage 6 of Prompt 38)

The network of stages 1 to 5 reaches the user through the existing architecture:

- the core's named operations;
- one application service;
- the protobuf automation interface with its Python client (the MCP tool rows follow, see below);
- the visualization data model;
- a dockable panel.

Nothing here computes physics of its own: every number comes from the network operator, the
coordination engine, the resilience analysis or the network ledger.

## The two relations stay apart

A physical coupling carries power (W) and has a travel time (s). An information channel carries
messages and has a latency (s). Everywhere in the studio they are kept apart:

- **On the map:** couplings are solid lines, channels are dashed arrows.
- **Inspector and analysis:** they are separate sections.
- **Visualization:** they are separate datasets in their own units. No channel is ever drawn as
  power, and no coupling as a message.

## The network editor (RES-DPS-032)

**Panels > Distributed Systems**, tab **Network**:

- **Nodes** with their kind, position, operating state and controller (the table and the map).
- **Add a node** with an acoustic aperture, a message port, an ideal pressure sensor and a
  volume-velocity source.
- **Move** the selected node, or drag it on the map. A drag is one undoable edit on release.
- **Set the operating state**: off, standby, autonomous, coordinated, fallback, failed.
- **Couple physically:** a coupling model of the catalogue between the interfaces of the
  model's domain. A model that needs parameters (a duct's length and area) is refused without
  them, with the core's message.
- **Add an information channel:** digital, 250 kHz, every message kind, the latency given.
- **Environment, timing and coordination:** the medium (density, sound speed), a node's clock
  (offset, drift), the architecture with its central node and its target.
- **Any edit:** every edit of the catalog, as JSON, with a template for the selected node. This
  covers sensors with their characteristics, actuators, policies with their laws, ports,
  regions and objectives.

Every edit is checked by the description's rules and is one undoable step. The service and the
automation clients use the same edits.

**Filters:** physical couplings, information channels, labels, one node kind, and "around the
selected node" to a depth of relations.

## Node inspection (RES-DPS-033)

Selecting a node (on the map or in the table) fills the **Inspector**:

- context, geometry, materials;
- internal state by origin, constitutive configuration;
- sensors, actuators, the local controller, objectives;
- communication, physical coupling, energy balance and fidelity.

With a run it shows the run's last epoch; otherwise the steady state of the analysis's drive. The
map keeps showing the whole network.

## Network operation (RES-DPS-034)

Tab **Operation**:

- **Run parameters:** frequency, control epoch, planned duration, pilot period.
- **Initialize** builds the run at 0 s. **Step** computes one epoch. **Start** and **Resume**
  run epoch by epoch on a timer. **Pause** holds the run, **Stop** ends it, **Reset** returns it
  to 0 s (the changes made while it ran are dropped and kept in the log).
- **The two clocks:** the state line shows the epoch, and the clocks line shows the simulated
  time (the network's physical time), the wall-clock time spent computing, their ratio, and the
  objective now. They are never mixed.
- **Changes from the next epoch, while it runs:**
  - a fault of any kind of RES-DPS-026, on its node, channel, coupling or port, for a duration;
  - a change of the medium, which the nodes are not told;
  - a node reconfigured to an operating state.
- **The plot:** the objective's convergence, (|p| / optimum)^2 against simulated time, with the
  pilot epochs left out.
- **The log:** every operator action with its simulated and wall-clock time, and the faults
  beginning and ending.
- **Compare operating strategies:** variants of the system (`edits`) and of the run (`options`).
  Every variant is measured the same way: mean and final efficiency, control and communication
  energy, messages, detections.
- **Edits during a run:** edits of the system act at the next initialization, and the status
  says so.

## Network analysis (RES-DPS-035)

Tab **Analysis**, with a drive (focused, maximum, none) and the fault impact on or off:

- physical and information connectivity;
- coupling strength and signal paths (physical H and the scattering orders; information routes
  by latency);
- propagation delay, node health and synchronization (with the stability of the loops);
- energy transfer (the ledger), objective performance and fault impact;
- the scale of the problem and what it cost.

## Datasets (RES-DPS-036)

Tab **Visualization**:

- **Compute datasets** builds the scene of the running operation (its last epoch and its record),
  or of the steady state of the drive.
- **Show in viewport** registers every dataset in the visualization workspace under
  `distributed/<system>/<id>` and adds a layer for the chosen one: a colour map for the plane (its
  samples span the whole plane), a small cube around each point coloured by its value for values at
  points (nodes, material ports; the cube's size is in the layer's name; the colour maps under it are
  dimmed), glyphs for vectors. Lines (couplings, channels) are drawn on the map and refused in the
  viewport with that reason (REQ-AUTO-20261206-006).
- **The plane** without one stated lies at the lowest node's height, covering the nodes with a margin:
  every node stands on or above it.
- **The pressure's colour scale** is the same for every drive: from zero to the coherent optimum at the
  coordination target (every cooperating actuator at its maximum, phased to add there), stated in the
  layer's name and in the scene item's `colorRange`. The field next to the apertures lies above it.
- **Plot series** draws a control series.
- **The energy pathway** (Sankey bands of the network ledger) is listed below.

| Domain | Dataset | Unit | Presentation |
|---|---|---|---|
| network | nodes by operating state; nodes by kind | categories | points |
| network | couplings: travel time; direction | s; categories | lines |
| network | channels: stated latency; transport | s; categories | lines (source to destination) |
| wave | pressure (harmonic, peak, e^{+j omega t}) | Pa | plane |
| wave | particle velocity | m/s | vectors |
| wave | intensity 1/2 Re(p v*) | W/m^2 | vectors |
| wave | interference: coherent over incoherent | 1 | plane |
| wave | field the passive apertures re-radiate (scattering) | Pa | plane |
| material | layer modulus, loss factor, stiffness, voltage at the material ports | Pa, 1, N/m, V | points |
| material | modulus and objective along a switching transition | Pa, objective unit | plot |
| control | target true / reported / optimum pressure, efficiency | Pa, 1 | plot |
| control | per node: synchronization error, operating state, true / measured / estimated pressure, actuator output and phase | s, categories, Pa, m^3/s, rad | plot |
| control | channels: measured mean latency | s | lines |
| energy | per node: injected, radiated, absorbed power | W | points |
| energy | power each coupling carries | W | lines |

- **One time axis:** every control series is on the run's simulated-time axis, one axis shared
  by all, so they play back together.
- **Linked selection:** every dataset lists what its points or cells are (node, coupling,
  channel to destination).
- **Masked samples:** near an aperture (2 % of a wavelength) the compact-monopole field is
  singular and masked. A link without a delivered message is masked, not drawn as zero.

## The service, the API and MCP (RES-DPS-037)

`DistributedSystemService`:

| RPC | MCP tool (not yet offered) | Level |
|---|---|---|
| GetDistributedCatalog | `get_distributed_catalog` | read |
| ListDistributedSystems | `list_distributed_systems` | read |
| EvaluateDistributed | `evaluate_distributed` | read |
| SetDistributedSystem | `set_distributed_system` | modify |
| DeleteDistributedSystem | `delete_distributed_system` | modify |
| EditDistributedSystem | `edit_distributed_system` | modify |
| OperateDistributedNetwork | `operate_distributed_network` | modify (its status, record and views need only read) |

The MCP tool rows are a stated gap: `python/resonant_api/mcp.py` was held by another request
when this stage was published, so an MCP client does not offer these RPCs yet; the names above are
the ones the rows will have. The Python client and every protobuf client reach all seven RPCs.

**Evaluations** (nothing changes): `describe`, `view`, `solve`, `sweep`, `region`, `influence`,
`inspect`, `analyze`, `resilience`, `energy`, `coordinate`, `compareStrategies`,
`compareOptimization`, `stability`, `validation`, `scene`, `export`, `replay`, and (stage 8) `integrity`: the
numerical integrity checks of a run (`NUMERICAL_INTEGRITY.md`); the catalogue holds the model cards. A request names
its system (`"system"`, stored) or gives it (`"inline"`).

**Operations:**

- `initialize` takes the run options;
- `start` and `resume` take `"until"` (s), `"epochs"` or `"toEnd"` and return with the run
  paused there, or stopped at its end; without them only the state changes;
- `pause`, `step`, `run`, `stop`, `reset`, `extend`;
- `fault`, `environment`, `move` and `mode` act now, or at a later `"time"`;
- `status`, `record`, `inspect`, `analyze` and `scene` read the run.

A Python session:

```python
api.DistributedSystemService.OperateDistributedNetwork(operation={
    "system": "cooperative-focusing", "action": "initialize",
    "options": {"frequencyHz": 1000.0, "epoch": 0.05, "duration": 6.0, "pilotPeriod": 4.0}})
api.DistributedSystemService.OperateDistributedNetwork(operation={
    "system": "cooperative-focusing", "action": "start", "until": 1.0})
api.DistributedSystemService.OperateDistributedNetwork(operation={
    "system": "cooperative-focusing", "action": "fault",
    "fault": {"kind": "actuator-failure", "node": "E1", "duration": 0.5}})
api.DistributedSystemService.OperateDistributedNetwork(operation={
    "system": "cooperative-focusing", "action": "resume", "toEnd": True})
```

**Reproducible studies:** `export` writes the system document and the inputs:

- the frequency and the drive's phasors;
- the run options with their seed;
- the shunts and the attenuation flag;
- the model versions, a content key and the results.

`replay` runs it again and reports whether every recorded number is reproduced and where the
largest relative difference lies.

**Validation results:** `validation` reports:

- the description's rules and the unresolved references;
- the energy balance (injected = radiated + absorbed + duct losses) with the far-field integral
  where it applies;
- the reduced-order statement;
- on request, the full-wave reference (a transient FDTD run).

## Stage 7: the laboratory, CAN-1 and Demo U

The evaluations `can1` (`{"system", "options"}`) and `laboratory` (`{"analysis": associate | align | nodes | field |
channels | report | synthetic, ...}`), the Analysis section's **CAN-1 study** and the Demo Studio actions (`run`
`distributed.evaluate`; `show` `panel: distributed` with a `section`, `node` or `dataset`):
`docs/distributed/EXPERIMENTAL_VALIDATION.md`, `CAN_1_REFERENCE_STUDY.md`, `DEMO_U.md` (RES-DPS-038..041).

## Limitations

- **No MCP tools yet:** the seven tool rows follow with the next stage that can change
  `python/resonant_api/mcp.py`.

- **Edits act at the next initialization:** an edit of the system's structure (nodes, couplings,
  channels, the coordination target) acts from the next initialization of a running operation.
- **What a change of the medium does not reach:** it acts on the true physics, while wave-mediated
  channels keep the transfer of the medium the run started in.
- **Operations are runs, not data:** they live in the service for the session, and are not stored
  in the project. A study is the persistent, reproducible form.
- **No anisotropy or orientation:** the material state is lumped (a strip in the 31 mode per
  port), so no anisotropy or orientation is drawn.
- **No reflection from walls:** walls and obstacles do not reflect.
- **No field between epochs:** each epoch is a steady state.
- **The map is two-dimensional:** it is a view from above. The three-dimensional arrangement is
  shown by the datasets in the viewport, and the z coordinate is edited in the node form.
