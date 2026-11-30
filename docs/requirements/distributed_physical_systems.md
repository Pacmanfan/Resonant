# Distributed physical systems (RES-DPS)

**Owner of:** `RES-DPS-001..007`

**Requests:** REQ-CHAT-20261128-173 (Prompt 38, distributed physical intelligence and
cooperative wave systems: the audit, the architecture and the network foundation). The
stages REQ-CHAT-20261128-174..180 extend this requirement file.
**Decision:** ADR-000281. **Architecture:** `docs/architecture/DISTRIBUTED_ARCHITECTURE.md`.

**Builds on:** `acoustics.md` (free-field propagation and the transfer matrix between point
sets), `adaptive_systems.md` (state models, estimators, sensors, actuators, closed loops,
RES-ADS), `programmable_structures.md` (RES-PGM), `fpcm.md` (field-programmable regions,
RES-FPCM), `physical_computing.md` (encodings and readout, RES-PHC), `accounting.md`
(ledgers and control volumes, RES-ACC), `laboratory.md` (RES-LAB).

The rules behind every requirement here:

- **Physical coupling is not information exchange.** A wave travelling between two nodes is
  not a message. A message between controllers is not a physical coupling.
- **A coupling is computed by a stated physical model, never by a free gain.**
- **A node knows only what its sensors and the channels into it tell it.**

### RES-DPS-001 — The audit before the model

Before the model, the existing infrastructure is audited and the result kept current in
`docs/architecture/DISTRIBUTED_ARCHITECTURE.md`. The document covers:

- what is reused for what;
- what can be extended directly;
- what needs a new abstraction;
- what is only partially implemented;
- what cannot yet be modelled with sufficient fidelity;
- the dependency map.

`src/core/distributed` is a data module. It includes no physics domain and no coupling
(`tools/check_layering.py`). It references what nodes are made of and does not copy it.

### RES-DPS-002 — Nodes with a physical identity and a state

A distributed system holds independently identifiable nodes. Each node has:

- **Identity:** a permanent id with a revision, a kind (acoustic structure, elastic processor,
  resonator assembly, material region, metamaterial, signal processor, sensor station,
  actuator station, assembly) and a position.
- **What it is made of:** references by id to scene objects, programmable structures and
  components, field-programmable regions and materials, matter architectures and computing
  devices.
- **Interfaces:** each with a domain, a position, a normal and an area where it has one. A
  message port is an interface of the domain *information*.
- **Its model:** boundary conditions, a fidelity, and the solvers its model depends on.
- **Internal state:** values that carry their origin, *simulated*, *measured* or *estimated*.
  The three are kept as separate values and are never mixed.

Units parse, and areas are areas.

### RES-DPS-003 — Physical couplings are physics

A physical coupling joins two interfaces through a mechanism: acoustic propagation, acoustic
waveguide, elastic transmission, mechanical connection, shared structure, electrical,
thermal, electromagnetic or near field. For each coupling:

- **Model:** the coupling names a model of the catalogue (`couplingModels()`). The catalogue
  states, for every model, the existing code that computes it, its domain, fidelity and
  limits. Its status is *available* (an existing solver computes it) or *interface* (no
  solver yet).
- **Mechanism and domain:** the model's mechanism must be the coupling's, and both interfaces
  must be of the model's domain.
- **Parameters:** exactly the model's parameters, each in a unit of its dimension. An unknown
  model or an extra parameter (a "gain") is refused.
- **Also stated:** the direction (one-way or both), the path (waypoints and what it passes
  through), the band, and the provenance.

### RES-DPS-004 — Information channels are a separate relation

An information channel sends from one node to one or more nodes.

- **Ends:** both must have a message port.
- **Messages:** it carries kinds from a closed list: measurement, state estimate,
  synchronization, objective update, control proposal, configuration update, health status,
  fault notification and acknowledgment.
- **Stated properties:** latency (time), bandwidth (frequency) and a loss probability in
  [0, 1].
- **Transport:**
  - A *digital* channel names no physical coupling.
  - An *acoustic*, *mechanical* or *hybrid* channel names the physical couplings its signal
    travels through. Each coupling must be of a mechanism that can carry that transport, and
    together they must carry a signal from the source to every destination.

The relation of two nodes is one of four distinct cases, computed from the couplings and
channels alone: *independent*, *physical only*, *information only*, *both*.

### RES-DPS-005 — Local control declares only what the node has

A node's local control declares:

- **Sensors and actuators** at its own interfaces. Actuators have limits, and an idealized
  input is labelled as such.
- **Objectives** and an **operating mode** (off, standby, autonomous, coordinated, fallback,
  failed).
- **A decision history.**
- **A policy**, which states:
  - its kind (fixed rule, state-dependent, cooperative rule, model-predictive, optimization,
    learned);
  - the measurements it needs, which must be the node's own sensors;
  - the actuators it drives, which must be the node's own;
  - the messages it needs, which require a message port;
  - its update rate, its failure behaviour and its status (declared, implemented, validated).

A policy is executed from stage 3 on (REQ-CHAT-20261128-175); at stage 1 it is a
declaration. What a node can know is its sensors and the channels into it
(`informationSources`).

### RES-DPS-006 — Objectives are measurable

Objectives belong to the network or to one node. Each has:

- a kind: focus, route, suppress, distribution, capture, decouple, response or reconfigure;
- optionally, a region (an axis-aligned box);
- a sense: maximize, minimize, or target, which needs the target value;
- optionally, a frequency;
- at least one metric from the catalogue (`objectiveMetrics()`, each with its unit):
  target pressure and intensity, focal size, sidelobe level, unwanted exposure, energy
  delivered and dissipated, control energy, transmission, reflection, uniformity, frequency
  error.

An abstract score is not a metric.

### RES-DPS-007 — Persistence and references

- **Storage:** the systems are kept in the project extension `distributed` (format
  `resonant.distributed-physical-systems`, schema 1). A document of a newer schema is
  refused. Storing refuses a workspace that does not validate. An empty workspace removes
  the extension.
- **References:** `unresolvedReferences` lists every reference that does not resolve in the
  project (scene objects, programmable structures and components, field-programmable
  regions and materials, matter architectures). It lists computing devices, which the
  project does not store, as not checkable rather than silently accepted.

**Verification (RES-DPS-001..007):** `tests/core/test_distributed_architecture.cpp`
(`DistributedArchitecture`), `tools/check_layering.py`.
