# Distributed physical systems (RES-DPS)

**Owner of:** `RES-DPS-001..042`

**Requests:** REQ-CHAT-20261128-173 (Prompt 38, distributed physical intelligence and
cooperative wave systems: the audit, the architecture and the network foundation),
REQ-CHAT-20261128-174 (stage 2: physical coupling between nodes, the network operator),
REQ-CHAT-20261128-175 (stage 3: sensing, messages, clocks and coordination),
REQ-CHAT-20261128-176 (stage 4: cooperative field-programmable materials),
REQ-CHAT-20261128-177 (stage 5: resilience, distributed optimization and network energy),
REQ-CHAT-20261128-178 (stage 6: the Distributed Physical Systems Studio, visualization and
automation), REQ-CHAT-20261128-179 (stage 7: the laboratory, CAN-1 and Demo U). REQ-CHAT-20261128-180 extends
this requirement file.
**Decisions:** ADR-000281, ADR-000283, ADR-000286, ADR-000288, ADR-000289, ADR-000303, ADR-000319 (stage 7), ADR-000321 (stage 8: numerical integrity). **Architecture:** `docs/architecture/DISTRIBUTED_ARCHITECTURE.md`.
**Physics:** `docs/physics/DISTRIBUTED_NETWORK.md` (stage 2 on), `docs/physics/DISTRIBUTED_CONTROL.md` (stage 3), `docs/physics/DISTRIBUTED_MATERIALS.md` (stage 4), `docs/physics/DISTRIBUTED_RESILIENCE.md` (stage 5).
**Studio and automation:** `docs/distributed/STUDIO_AND_AUTOMATION.md` (stage 6). **Numerical integrity:** `docs/distributed/NUMERICAL_INTEGRITY.md` (stage 8). **Stage 7:** `docs/distributed/EXPERIMENTAL_VALIDATION.md`, `CAN_1_REFERENCE_STUDY.md`, `DEMO_U.md`.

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

## Stage 2: physical coupling between nodes (REQ-CHAT-20261128-174, ADR-000283)

### RES-DPS-008 — What an interface does: port models

An interface may carry a **port model** from a catalogue (`portModels()`). Each entry states
its domain, the existing code that computes it, its parameters with units, its status and
its limits:

- `acoustic.rigid`: a compact rigid aperture. It takes no volume flow except its actuator's.
  This is the default of an acoustic interface without a port model.
- `acoustic.impedance`: a lumped impedance behind the aperture (resistance and reactance,
  Pa s/m^3). The resistance must not be negative.
- `acoustic.helmholtz`: a Helmholtz resonator behind the aperture, by its cavity and neck
  (m). Its impedance is `manipulators::helmholtzImpedance` with the viscous loss; the network
  supplies its radiation.
- `mechanical.lumped`: one lumped coordinate on its own suspension (mass kg, stiffness N/m,
  damping N s/m).

A port model has exactly its parameters, in units of their dimension, and must match the
interface's domain. It is stored with the interface and is a physical description, never a
gain.

### RES-DPS-009 — The acoustic network operator

`coupling::solveNetwork(system, frequency, inputs)` builds the frequency-domain relation
y(w) = H(w) x(w) from the port and coupling models alone:

- **Inputs** x are the nodes' actuators: volume velocity (m^3/s) at acoustic interfaces,
  force (N) at mechanical ones. **Outputs** y are the nodes' sensors (pressure; displacement,
  velocity or acceleration) and any field points asked for (pressure).
- **The medium** comes from the system's environment (density, sound speed, attenuation),
  or from the temperature for air. Without either, nothing is computed.
- **Free-field couplings** (`acoustic.freefield.point`) are the monopole Green's function
  of `acoustics::FreeFieldModel` between compact apertures, with the self radiation
  resistance rho c k^2 / 4 pi of each aperture. Only the pairs a coupling joins act on each
  other; a one-way coupling acts in its direction only and is reported as non-reciprocal.
- **Duct couplings** (`acoustic.duct.plane-wave`) are the exact plane-wave transfer matrix of
  a duct (`acoustics::ductWavenumber`, with wall losses) between two apertures. An aperture
  whose couplings are all ducts does not radiate into the medium.
- **Feedback between nodes** is included: the apertures' pressures and flows are solved
  together (every passive port re-radiates what reaches it, which reaches the others).
- **For every coupling** the result states its endpoints, mechanism, model, the path length,
  the travel time, the phase -k r, the attenuation e^(-alpha r), the frequency dependence
  (whether the frequency is inside its band), whether it is one-way, the power it carries
  between its two ends, and the fidelity of its model.
- **Couplings computed elsewhere:** an `acoustic.fdtd` coupling is not part of the
  frequency-domain operator; it is computed only by the full-wave run (RES-DPS-013), and the
  result says so. *Interface* models compute nothing and are listed.

### RES-DPS-010 — Energy and the reduced-order statement

- **Balance:** the power the actuators inject equals the power radiated into the medium plus
  what the ports absorb plus what the ducts lose. Every term is reported per port, per duct
  and in total, with the residual.
- **Independent check:** with every pair of radiating ports coupled, reciprocal and without
  attenuation, the radiated power equals the far-field intensity integrated over a large
  sphere (`farFieldPower`), computed from the field itself.
- **Reduced order, stated:** every result says that it is a reduced-order, point-aperture
  model (no reflection or scattering by structures, compact apertures) and lists what it
  assumes. It reports how far the result is from the sum of the nodes' independent
  responses and from single scattering, so the error of adding independent responses is
  visible. Apertures that are not compact (ka > 0.5), apertures closer together than their
  size, ducts above their first cross mode, couplings used outside their band and one-way
  couplings are warned about.

### RES-DPS-011 — Network-level answers

From one solution the network answers:

- **How much energy reaches each node:** the pressure at each aperture, the power each port
  absorbs and each actuator injects.
- **Which nodes contribute to a field point or region:** the contribution of each actuator
  (through the whole coupled network) and of each port's own radiation, with their phases.
- **Which paths dominate:** the field split into the direct field of the driven ports, the
  singly scattered field and the rest of the multiple scattering.
- **How nodes interfere:** coherent against incoherent sum in a region.
- **How changing one node's state affects the others:** the change of every output when a
  port's model changes (`portInfluence`).
- **Whether a configuration improves the field or moves energy elsewhere:** the gain in a
  region against the gain in the total radiated power.

The answers come with a frequency sweep (`sweepNetwork`).

### RES-DPS-012 — Mechanical couplings between nodes

Mechanical interfaces with a `mechanical.lumped` port model, joined by `mechanical.spring`
and `mechanical.damper` couplings, form an `oscillators::Network`. Its steady response to
the force actuators (`oscillators::drivenResponse`) gives the mechanical block of H. The power
supplied equals the power dissipated by each damper. No transduction between the acoustic and
the mechanical interfaces of a node is modelled: H has no cross terms between the domains,
and the result says so.

### RES-DPS-013 — The full-wave reference

`coupling::fullWaveCheck` runs the acoustic network as one fully coupled spatial simulation
(`fdtd::run`): the driven apertures are volume-velocity sources, the Helmholtz ports lumped
resonators in the grid, the medium the system's, with absorbing boundaries. The harmonic
pressure at the field points and the flow of each resonator are compared with the network
operator at the same (grid) positions, and the differences are reported with the grid. A
system with ducts or impedance ports is refused by this check, with the reason.

**Verification (RES-DPS-008..013):** `tests/core/test_distributed_network.cpp`
(`DistributedNetwork`), the registry of `tests/core/test_reference_results.cpp`.


## Stage 3: sensing, estimation, messages, clocks and coordination (REQ-CHAT-20261128-175, ADR-000286)

### RES-DPS-014 — Instruments with their characteristics; true, measured and estimated apart

A sensor declaration may state its **characteristics**: sample rate, bandwidth, noise, resolution,
bias, gain error, drift, latency, range (saturation), calibration, dropouts and a permanent
failure (*dead*: no readings; *stuck*: the last reading repeats). Without them the instrument is
ideal, and the run says so.

- **Phasor sensor** (`coupling::PhasorSensor`): a pressure sensor reads the complex amplitude of
  the field, as a lock-in does, over one control period. This happens through:
  - the node's clock (a reading against local time sees P e^{-j w delta});
  - the bandwidth (a first-order low-pass);
  - the drift (a growing bias);
  - `control::Sensor` on the in-phase and quadrature components;
  - the failure.

  The noise of a component is sigma sqrt(2 / N) over the N samples of a control period when a
  sample rate is stated.
- **Estimator** (`coupling::PhasorEstimator`): a node's local estimate is `control::KalmanFilter`
  on a random walk of the phasor. Its assumptions are stated, and its normalized innovation
  squared is the consistency check.
- **No unscented filter is added:** the estimated states of this stage are linear in their
  models. `control::ExtendedKalmanFilter` covers nonlinear state models.
- **Kept apart:** a run records the true value, the measurement and the estimate of every node
  separately, with the measurement and estimation errors against the truth seen through the
  node's clock.

### RES-DPS-015 — Messages: one protocol, several channels

- **Messages** (`coupling::Message`) carry a kind from the closed list (RES-DPS-004), a sequence
  number per sender, the sender's local time stamp, an expiry, a topic and a payload.
- **Receiver checks:**
  - duplicates are dropped;
  - expired messages are dropped, judged by the receiver's own clock;
  - stale messages (older than the stated maximum age) are flagged, and no law uses them.
- **Reliable messages** are acknowledged and repeated after a time-out, so a lost
  acknowledgment produces a counted duplicate.
- **Digital channels:** latency + bits / bandwidth, the stated loss probability, energy per bit.
  A digital channel is not a physical mechanism.
- **Wave-mediated channels** (acoustic, mechanical) state their **signalling**: carrier, symbol
  rate, alphabet M and the sender's actuator amplitude. Then:
  - the received amplitude at each destination is the network operator's field there;
  - the receiver's sensor noise and sample rate give Es / N0;
  - in-band operating fields count as noise;
  - detection is noncoherent M-ary FSK (`computing::noncoherentOrthogonalErrorProbability`);
  - the latency is the travel time plus the symbols;
  - the energy is the sender's injected power over the message.

The protocol does not depend on the channel.

### RES-DPS-016 — Clocks and synchronization

- **Clocks:** every node has a clock: an offset, a drift (ppm) and a time-stamp jitter. No
  global time is assumed unless a run asks for ideal clocks, and the run then says so.
- **Timing to phase:** a phasor read against a local clock carries -w delta, and one emitted
  against it +w delta (`timingPhaseError`). Phase conjugation of a pilot carries the offset
  twice: its coherence is |sum w_i e^{2 j w delta_i}|^2 / (sum w_i)^2
  (`conjugationCoherence`), and for Gaussian offsets exp(-(2 w sigma)^2).
- **Synchronization** uses synchronization messages, time-stamped by the receiver at arrival:
  - **reference:** correction += gain x the measured offset from one node;
  - **consensus:** each node moves towards what its neighbours report.

### RES-DPS-017 — Four coordination architectures as execution models

`System::coordination` names the architecture, the central (supervisory) node, the groups (each
led by its regional controller) and the target node. `coupling::runCoordination` executes the
system at one frequency in control epochs. In each epoch:

- actuators move with their response time;
- the field is the network operator's steady state (quasi-static, checked against the delays);
- sensors read through clocks;
- messages pass the protocol;
- each law runs with only its readings, estimates and received messages;
- the true objective is recorded.

The architectures differ in who decides and from what:

| Architecture | Who decides | From what |
|---|---|---|
| Centralized | the central node, by phase stepping | the target's reports, with commands sent to every driven node |
| Hierarchical | the supervisor gives each regional controller its turn; the regional controller steps its group and reports back | the supervisor then steps the groups' common phases through their regional controllers |
| Decentralized | each node: phase conjugation of the target's physical pilot | its own sensor; no message |
| Hybrid | the decentralized laws, under a supervisor | the supervisor watches the target's reports and orders a pilot when the objective falls; it switches a node that reports a failed sensor to fallback |

A changing environment (a node moves) is part of a run; the nodes learn of it only through
what they measure.

### RES-DPS-018 — Executable policies declare everything they need

A policy may name an executable **control law** from `coordinationLaws()`:

| Law | Policy kind |
|---|---|
| hold | fixed rule |
| report | fixed rule |
| pilot | fixed rule |
| phase-conjugation | state-dependent |
| phase-stepping | cooperative rule |
| model-phase | model-predictive |
| supervise | cooperative rule |

The law's kind must be the policy's kind. An executable policy needs an update rate. A
policy also states:

- its objective;
- its estimated state;
- what it sends;
- its constraints;
- its calibration or training requirement;
- its operating envelope;
- its failure behaviour;
- its validation status.

**A learned policy cannot name a law:** none is trained or validated, and a run lists any
declared policy without a law as not executed.

### RES-DPS-019 — Cooperative objectives are measured physically

A run measures its objective (the pressure at the target node's sensor) against the
**optimum**: every driven node at its largest amplitude with ideal phases, on the true network
of that epoch. It reports:

- the efficiency over the run and at its end, over the epochs without a pilot (during a pilot slot the
  target hears its own pilot and the conjugating emitters listen: the objective is not measured there,
  and the record marks those epochs);
- the control energy (the acoustic power the actuators inject);
- the communication energy;
- the message flow (who told whom what);
- the decisions with their reasons.

An optimization score is never reported as physical performance.

### RES-DPS-020 — Stability is established where the mathematics permits, and only there

- `delayedCorrectionStability(g, d)`: the roots of z^{d+1} - z^d + g. This covers the
  synchronization and any phase-correction loop with a delay. Closed forms: 0 < g < 2 for
  d = 0, and 0 < g < 1 for d = 1.
- `consensusStability(L, eps)`: the disagreement modes of x <- (I - eps L) x, stable when
  eps lambda_max < 2, on the Laplacian of the information graph (`informationLaplacian`).
- `iterationStability`: the spectral radius of the Jacobian of an iteration at its fixed
  point. It is local and says so; it makes no global claim.

A loop outside these forms (switching laws, saturation, lossy or asymmetric links) has no
stability statement. The scope of each result says what it covers.

**Verification (RES-DPS-014..020):** `tests/core/test_distributed_control.cpp`
(`DistributedControl`).


## Stage 4: cooperative field-programmable materials (REQ-CHAT-20261128-176, ADR-000288)

### RES-DPS-021 — Material ports and the explicit chain

- A port model may need a **field-programmable material** (`PortModelSpec::material`, the fpcm
  mechanism its material must have). Two do: `mechanical.piezo-shunted` (a lumped coordinate
  beside a piezoelectric strip in the 31 mode) and `acoustic.piezo-membrane` (a piston on such
  a strip).
- A port names its material (`PortModel::material`). Validation refuses a material port
  without a material and a material on a port model that takes none. The material is the
  project's (`fpcm` workspace, `coupling::networkMaterials`); an unknown one is an unresolved
  reference.
- The network acts only through the chain **control input -> material state (the actual
  shunt) -> constitutive response (Y_eff from `coupling::evaluateMechanism`) -> network
  response (the network operator)**. A command is never mapped onto a field or a gain.
- `coupling::materialChain` reports the four links with their values and units.
- A material port reports its modulus, layer stiffness, loss factor, the shunt's power and the
  layer's voltage. The power balance of the network closes with them.

### RES-DPS-022 — Transitions take their time

- The actual shunt follows the command by the material's transition law
  (`coupling::actualShunt`): *instantaneous* (labelled quasi-static) or *first-order* (the
  conductance and capacitance relax with tau; the switching time is tau ln 100).
- Threshold and hysteresis laws are refused: no switching mechanism with such a law has a
  model.
- `coupling::switchingHistory` solves the network along a transition.

### RES-DPS-023 — Costs and limits come with every state

A chain carries:

- the switching time;
- the bound 1/2 C^S V^2 of the switching loss;
- the shunt's power (the control energy, delivered to its circuit);
- the layer's voltage classified in the material's operating envelope, with a warning outside
  the validated range;
- the reversibility of the law.

Thermal effects, fatigue and degradation are not modelled, and every chain states it.

### RES-DPS-024 — Uncertainty through the whole chain

`coupling::objectiveSpread` samples the material parameters that state an uncertainty and
solves the network for each sample. It reports the nominal value, mean, standard deviation and
the 95 % interval of the objective. Without a stated uncertainty there is nothing to propagate,
and it is refused.

### RES-DPS-025 — Coordinated against independent material states

`coupling::compareMaterialCoordination` answers the stage's principal question on the
network:

- **independent:** each node takes the candidate state best for its own shunt's power, without
  knowing the others' choices, and all apply together;
- **cooperative:** the joint state best for a network objective (an output's magnitude, the
  shunts' total power, or the devices' absorbed power), exhaustive up to 4096 combinations,
  otherwise coordinate ascent labelled as not guaranteed;
- both measured with the same objective on the same network, the improvement signed in the
  objective's sense, and the cooperative state of every port reported as a full chain.

The cooperative choice is computed from the model at one place; executing it through the
coordination engine's messages is not part of this stage.

**Verification (RES-DPS-021..025):** `tests/core/test_distributed_materials.cpp`
(`DistributedMaterials`), the registry of `tests/core/test_reference_results.cpp`.


## Stage 5: resilience, distributed optimization and network energy (REQ-CHAT-20261128-177, ADR-000289)

### RES-DPS-026 — Faults are models in a run

A coordination run takes faults, each over a time interval (`CoordinationOptions::faults`):

- sensor failure, actuator failure, node shutdown (with its restart);
- communication loss, delayed information, stale measurements (flagged by the receiver's age
  check);
- reduced actuator authority;
- controller instability (a synchronization gain past its bound);
- coupling degradation (the coupling is gone from the physics and the network is solved
  again);
- material failure (a shunt sticking open).

An unknown fault is refused. The run logs when each fault begins and ends. Its effect is what
the models give: the test checks the field against the closed-form sums.

### RES-DPS-027 — Detection, isolation, fallback, reconfiguration and recovery

- A central controller detects a node from its missing health reports and isolates it. A node
  failure and a link failure are not told apart, and the diagnosis says so.
- Phase stepping reconfigures around the isolated node; supervision commands it to its
  fallback; a node reporting a failed sensor is switched to its fallback when the objective
  degrades.
- A node heard again is reintegrated.
- Every detection records its latency after the injected fault.
- Decentralized nodes do not supervise each other.
- Stability during recovery is stated only where ADR-000286's loop analysis covers it.

### RES-DPS-028 — Criticality is recalculated, never a node removed from a graph

`coupling::analyzeResilience` answers, for every driven node:

- whether the objective survives its failure;
- the performance lost;
- whether the others can compensate within their declared authority;
- the additional control power;
- whether the synchronization graph stays connected.

The failed node stays in the field as a rigid body, and the network operator is solved again.
The report states that this is simulated fault tolerance under the stated models, not verified
physical reliability.

### RES-DPS-029 — Distributed optimization is compared, not presumed better

`coupling::compareOptimization` compares independent, centralized (the existing optimization
engine through the `DistributedEvaluator` adapter) and decentralized (simultaneous
perturbation from broadcast measurements) choices on cooperative focusing, against the
closed-form optimum. It measures:

- objective quality, convergence, evaluations, messages, time and control power;
- the spread over random starts;
- the loss under clock uncertainty;
- a node failing half-way;
- the Pareto points of a weighted trade-off.

A decentralized result that is slower, less accurate or short of 90 % of the optimum is
reported as such. Hierarchical optimization, objective decomposition, robust optimization and
reconfiguration planning are not implemented, and the documents say so.

### RES-DPS-030 — Emergence is assessed against isolated nodes, not claimed

A claim (`coupling::EmergenceClaim`) states its local rules, physical coupling, communication
assumptions, initial conditions and reproducible test; without them it is not assessed.

`coupling::assessEmergence` compares the collective result with the prediction from isolated
nodes (for focusing, `isolatedFocusPrediction`: the incoherent sum). It calls a result
emergent only in the request's sense: it cannot be understood from the isolated nodes.

### RES-DPS-031 — Network energy accounting

`coupling::networkLedger` books a solved network in the accounting framework:

- nodes, the medium and the far field as entities;
- each transfer between nodes as one exchange;
- devices, dampers, couplings and shunt circuits as sinks;
- coordination as its own supply and sink, outside the physical balance.

`coupling::energyStatement` and `runEnergyStatement` report:

- entering, gross useful, control overhead, net useful, losses, radiated beyond the boundary,
  transferred between nodes (once), stored change and residual;
- the balance check;
- an efficiency whose denominator includes the control overhead;
- the boundary.

More useful energy bought with more control energy is not called more efficient.

**Verification (RES-DPS-026..031):** `tests/core/test_distributed_resilience.cpp`
(`DistributedResilience`).


## Stage 6: the studio, visualization and automation (REQ-CHAT-20261128-178, ADR-000303)

### RES-DPS-032 — The network editor

The studio (**Panels > Distributed Systems**) edits a system only through the edits of
`coupling::editDistributed`, each one an undoable change of the project. The service and the
automation API offer the same edits:

- **Nodes:** add, replace or remove a node (refused while a coupling, a channel or the
  coordination names it), position it, set its kind, its operating state and its clock.
- **Interfaces and models:** add an interface, set its port model.
- **Local control:** add or remove a sensor or an actuator, set the local policy.
- **Relations:** add, replace or remove physical couplings and information channels.
- **The network:** regions, network-level objectives, the environment (the medium), the
  coordination (architecture, central node, groups, target).

Every edit is checked by `distributed::System::validate`. A coupling with a parameter its model
does not have (a free gain) is refused. A digital channel that names a coupling is refused.

**The map** (`NetworkView`) draws the nodes seen from above:

- physical couplings as solid lines;
- information channels as dashed arrows from the source to each destination;
- controllers as squares, and the colour of a node is its operating state.

The two relations are drawn apart and never merged. A node is selected by clicking it and moved by
dragging it. The move is one undoable edit.

**Filters** (`coupling::filterNetwork`): by relation (physical, information), node kind,
operating state, mechanism, transport, message kind, a neighbourhood of a node to a depth, and a
text search. A coupling or channel is shown only when its ends are.

### RES-DPS-033 — Node inspection in the context of the network

`coupling::inspectNode` reports one node, from the description, a solved steady state and a run.
Whatever is not available is reported as such. The sections are:

- **Context:** its physical neighbours, its information sources and destinations, its relation
  to every other node, its role in the coordination. The map keeps showing the whole network
  while a node is inspected.
- **Geometry:** the interfaces at their world positions, and the references with their
  resolution in the project.
- **Materials:** material references, and the material ports with their solved state.
- **Internal state:** by origin. Simulated, measured and estimated values are kept apart.
- **Constitutive configuration:** each port model with its parameters, implementation, status
  and limits, and the boundaries.
- **Sensors:** characteristics, the solved value, and the run's true, measured and estimated
  values.
- **Actuators:** limits, the solved input and power, the run's command and output.
- **Local controller:** policy, law, rate, sends, failure behaviour, clock, the run's mode and
  decisions.
- **Objectives:** its own and the network's.
- **Communication:** channels in and out with the run's statistics, and the message flow.
  Messages only, never power.
- **Physical coupling:** the incident couplings with their length, delay, phase, attenuation,
  transfer and power. Power only, never messages.
- **Energy balance:** its ports' injected, radiated and absorbed power and shunt power, with the
  remainder named (the numerical residual, or what passes into ducts); over a run, the absorbed
  energy.
- **Fidelity:** the node's, its ports' and its couplings' models and statuses, and what the
  network did not compute.

### RES-DPS-034 — Operating the network

- **One epoch at a time:** `coupling::CoordinationEngine` executes the coordination run of
  RES-DPS-017 epoch by epoch. `runCoordination` is that engine stepped to its end: a run stepped
  through, paused and resumed gives the record of the batch run, bit for bit.
- **Changes during a run:** faults (every kind of RES-DPS-026), moves, changes of the medium
  (density, sound speed, attenuation, temperature in their SI units) and operating states can be
  scheduled. Each takes effect at the first epoch at or after its time, which must not lie before
  the next epoch: what was simulated is never rewritten.
- **What a change of the medium acts on:** the true physics only. The nodes are not told,
  model-phase keeps the system as described, and wave-mediated channels keep the transfer of the
  medium the run started in. A temperature alone does not change a medium whose density and sound
  speed are stated, and is refused.
- **The session:** `coupling::NetworkOperation` has the states idle, initialized, running,
  paused and stopped. Its actions are initialize, start, pause, step, resume, stop, reset (back
  to 0 s with the initialized system and options; the changes are dropped and kept in the log),
  run until a time, and extend. Transitions that do not apply are refused.
- **Two clocks, never mixed:** simulated time (epochs times the epoch) and wall-clock time (what
  computing the epochs took), with their ratio.
- **Edits during a run:** edits of the system (nodes, couplings, channels, objectives, the
  coordination target) act from the next initialization. The session states this.
- **Comparing strategies** (`compareStrategies`): variants of the system (edits) and of the run
  (options) on the same measures - efficiency against the coherent optimum, control and
  communication energy, messages, detections, the run's energy statement - with each variant's
  edits listed, because an edit of the physics changes more than the strategy. The stage-5
  optimization comparison (RES-DPS-029) is offered as `compareOptimization`.

### RES-DPS-035 — Network analysis

`coupling::analyzeNetwork` answers from one solved steady state, and from a run when one is given.
It reports how large the problem is and what it costs, so that the views stay usable for small
research models and for larger systems.

| View | What it reports |
|---|---|
| Physical connectivity | couplings as edges, the components, the degrees |
| Information connectivity | directed reachability over the channels |
| Coupling strength | transfer, attenuation, power both ways, dissipation, band |
| Signal paths | physical: H(output, input) of the coupled network and the scattering orders at each output; information: the lowest-latency route of a 64-bit message |
| Propagation delay | the couplings' travel time; the channels' stated and nominal latency |
| Node health | declared modes, and from a run the time in each mode and the detections with their latency |
| Synchronization | the clocks, the stability of the reference loop and of consensus (RES-DPS-020) for the run's gain and step, and the spread a run reached |
| Energy transfer | the network ledger's exchanges between nodes and its statement |
| Objective performance | the target's pressure against the coherent optimum, and a run's efficiencies |
| Fault impact | criticality recalculated on the network (RES-DPS-028) |

A drive names what the actuators do in the analysed steady state:

- **maximum:** every actuator at its declared maximum, in phase;
- **focused:** phased to add coherently at an output (the coherent optimum of RES-DPS-019);
- **none:** no input;
- explicit phasors.

### RES-DPS-036 — Visualization by the visualization engine

`coupling::distributedScene` builds datasets of the visualization data model (RES-VIS) from a
solved network and a run, grouped by domain:

- **Network:** nodes by operating state and kind; couplings as lines with their travel time and
  direction; channels as lines from the source to each destination with their stated latency and
  transport.
- **Wave:** on a plane, the pressure phasor (harmonic, peak, e^{+j omega t}); the particle
  velocity from the momentum equation of each monopole; the time-averaged intensity; the
  interference of the inputs (coherent over incoherent); the field the passive apertures
  re-radiate. The objective regions are outlined. Points within 2 % of a wavelength of an
  aperture are masked.
- **Material:** at the material ports, the modulus, loss factor, stiffness and voltage of the
  layer, and a switching history on its own time axis.
- **Control:** series on the run's simulated-time axis, one axis shared by every series so they
  play back together - the target's true, reported and optimal pressure, the efficiency, every
  node's actuator output and phase, its true, measured and estimated pressure, its
  synchronization error and its operating state - and the channels' measured latency.
- **Energy:** every node's injected, radiated and absorbed power, the power each coupling
  carries, and the energy pathway (Sankey bands) of the network ledger, with the control
  overhead outside the physical balance.

Information datasets carry seconds, counts or categories and physical datasets carry power or
travel time: neither is drawn in the other's terms. Every dataset names the nodes, couplings or
channels of its points and cells, so a selection links the views. The studio registers the
datasets in the visualization workspace and shows one as a layer, or plots a series. The plane's
samples span its whole extent (the grid's axes are its edges); without a stated plane it is the
horizontal plane at the lowest node's height covering the nodes with a margin, so every node stands on
or above it. The pressure carries one colour scale for every drive: from zero to the pressure the
cooperating actuators make together at the coordination target at their maxima, phased to add there
(the coherent optimum); the cells next to the apertures, where the field grows as 1/r, lie above it and
saturate. The layer's name states the scale and its meaning. A value known only at its points (a
node's, a material port's) is drawn on a small cube around each point coloured by it, the cube's size
in the layer's name, and the studio's colour maps under it are dimmed; nothing is interpolated between
the points. A dataset of lines is refused in the viewport (it is drawn on the map)
(REQ-AUTO-20261206-006).

**Not shown, stated:**

- anisotropy and material orientation (a lumped strip has none);
- reflection from walls (not modelled);
- the field between epochs (each epoch is a steady state).

### RES-DPS-037 — Automation and MCP

`DistributedSystemService` (`proto/resonant/v1/distributed/distributed_service.proto`) offers
seven RPCs:

| RPC | What it does |
|---|---|
| GetDistributedCatalog | the kinds, models, edits, evaluations, operations and limitations |
| ListDistributedSystems | the systems the project keeps |
| EvaluateDistributed | every evaluation; nothing changes |
| SetDistributedSystem | stores a system, as an undoable change |
| DeleteDistributedSystem | removes a system, as an undoable change |
| EditDistributedSystem | one edit, as an undoable change |
| OperateDistributedNetwork | the actions of RES-DPS-034, and the run's status, record, inspection, analysis and datasets |

- **Same rules as the studio:** the service and the studio use the same core functions, so
  automation cannot bypass a rule.
- **Permissions:** reading the operation's status, record and views needs Read; changing the run
  needs Modify.
- **Clients:** the Python client reaches the RPCs through the contract. **Stated gap:** the seven
  MCP tool rows (`get_distributed_catalog`, `list_distributed_systems`, `evaluate_distributed`,
  `set_distributed_system`, `delete_distributed_system`, `edit_distributed_system`,
  `operate_distributed_network`) are not yet in `python/resonant_api/mcp.py`: the file was held by
  another request while this stage was published, and the rows follow with the next stage that can
  change it. Until then an MCP client does not offer these RPCs.
- **Reproducible studies:** a study is exported (format `resonant.distributed-study`) with:
  - the system document and the inputs (frequency, drive phasors, run options with their seeds,
    shunts);
  - the model versions, a content key and the results.

  `replay` runs it again and reports the largest relative difference.
- **Validation results:** `validation` reports the description's rules, the unresolved
  references, the energy balance with the far-field integral, the reduced-order statement, and
  on request the full-wave reference.

An operation is held by the service for the session (it is a run, not project data). Deleting
its system ends it.

**Verification (RES-DPS-032..037):** `tests/core/test_distributed_studio.cpp`
(`DistributedStudio`), `tests/app/test_distributed_panel.cpp` (`DistributedPanelTest`),
`python/tests/test_distributed_api.py`.

## Stage 7: the laboratory, CAN-1 and Demo U (REQ-CHAT-20261128-179, ADR-000319)

Code: `src/core/coupling/DistributedLaboratory.{h,cpp}`, `src/core/coupling/DistributedCan1.{h,cpp}`, the
laboratory's hooks (`coupling/LaboratoryModels`, `coupling/LaboratoryStudies`, `laboratory/Laboratory`,
`services/LaboratoryServices`), the evaluations `can1` and `laboratory`, the studio's **CAN-1 study** and its
Demo Studio actions. Documents: `docs/distributed/EXPERIMENTAL_VALIDATION.md`, `CAN_1_REFERENCE_STUDY.md`,
`DEMO_U.md`.

### RES-DPS-038 — Measurements of several nodes: association, alignment, records kept apart

A measurement record names its node, interface and sensor, its source and label, and keeps the node's own
clock; `associate` checks each against the system. `align` estimates each node's clock offset from a
shared acoustic event every node recorded (a pulse from a stated position): the event's lag in the node's
record against the reference node's (cross-correlation, refined by a parabola), less the difference of the
propagation delays (distance / c), with its uncertainty from the sampling and the stated position
uncertainty. The alignment records its method, reference, source position and sound speed. Records are
never merged into a synchronized dataset: each keeps its node, source and times, and an alignment is
applied only where an analysis is asked to use it. Files go through the laboratory's import, which keeps
each original under its digest.
*Verification:* `DistributedLaboratory.NodeClocksAreAlignedFromASharedEventAndTheRecordsStaySeparate`
(every offset within three of its uncertainties of the campaign's truth).

### RES-DPS-039 — Comparisons, calibration, validation and reports

- `nodes`: measured phasors at the nodes' sensors against the coupled network model and the isolated one
  (each output's direct paths alone), each node's phase corrected by its offset, E_n = |m - p| / (2u) with
  the alignment's uncertainty as a phase uncertainty; which model explains the data.
- `field`: measured magnitudes at field points against the network's field.
- `channels`: a message log's latency (the senders' and receivers' offsets removed) and loss against each
  channel's model, each judged against two of its sampling spreads.
- The laboratory model `distributed.node-transfer` (a node's transfer from an actuator to a sensor over
  frequency, by the network operator) has the ports' parameters, the nodes' positions and the sound speed
  as parameters; a kept calibration applied creates a revision `<system>-cal-<id>` (revision + 1, its
  parent the original, the fitted values in its provenance) beside the unchanged original; validation on
  the calibration's own data is refused (the laboratory's rule). A model link of kind `distributed-system`
  makes a study stale when the system changes.
- `report`: sections for node behaviour, physical coupling, communication and cooperative performance, each
  with its status, basis and data labels; synthetic data are said to verify the method only.
- `synthetic`: a campaign from a stated built network (clock offsets, port parameters or positions, sound
  speed, noise, seed): event records, phasors, a message log and transfer files, all labelled synthetic.
*Verification:* `DistributedLaboratory.ChannelsFieldPointsAndTheValidationReport`,
`-ANodeParameterIsCalibratedIntoANewSystemRevisionAndValidated` (node N2 2 cm off found within 2 mm).

### RES-DPS-040 — CAN-1, the Cooperative Acoustic Network

A reusable, parameterized study (`runCan1`, options for every experiment) on a stored system;
`examples/distributed/can-1.resonant` is the reference network: four nodes, each a driver and microphone at
its mouth, a piston on a shunted PZT-5A strip (its resonant structure and field-programmable region), a
policy and a radio; a target microphone, a quiet-zone monitor and a coordinator. Experiments A
(independent), B (centralized), C (decentralized, with latency and loss swept), D (material states chosen
per node and jointly against fixed open ones, for the target and for the quiet zone, with each port's
chain from shunt to stiffness to field), E (the most critical node shut down, then its radio lost) and F
(clock offsets and drift, with and without synchronization) run on copies of the system with the
architecture, policies, channels, clocks and faults the experiment sets. Each reports the target and
quiet-zone pressures, the regions' mean squares, a map around the target with the spot's widths, its
concentration and largest sidelobe, the energy injected, radiated and dissipated with the residual, a
frequency sweep, and as it applies the efficiency, convergence time, messages, latency, communication and
control energy, synchronization error, detection latency, degradation and recovery. An experiment the
models cannot carry is marked deferred with its reason. The conclusions are sentences formed from the
numbers; an improvement is claimed only when a run shows it.
*Verification:* `Can1.EveryExperimentIsCalculatedFromTheDistributedModels` (every field's energy balance,
F's efficiency against the coherence its offsets predict), `-IndependentOperationIsItsClosedFormAndOptionsChangeTheStudy`.

### RES-DPS-041 — Demo U, the studio and automation; limitations

- `EvaluateDistributed` offers `can1` (`{"system", "options"}`) and `laboratory` (`{"analysis", ...}`); the
  catalog lists them and CAN-1 with its options. The studio's Analysis section runs **CAN-1 study** on the
  selected system and shows its conclusions, table, experiments and limitations.
- Demo U, A Cooperative Physical Network (`demos/sequences/demo-u-cooperative-physical-network.json`, 21
  steps): the network, a node inspected, independent and coordinated fields, CAN-1's experiments, local
  information, latency and synchronization, the membranes' material state, a failing node, the energy and
  the analysis; Demo Studio actions `run` `distributed.evaluate` and `show` `panel: distributed` with a
  `section`, `node` or `dataset`; the study exported beside the run manifest. Every dataset a step shows
  is drawn in the viewport: the pressure on the plane around the nodes, and the membranes' stiffness on
  each node. Independent operation is CAN-1's experiment A drive (the four cooperating drivers at their
  maximum, phase zero; the target's pilot silent), and both fields are seen from above the nodes towards
  the target on the same colour scale (REQ-AUTO-20261206-006).
- **Limitations:** the network operator's free field (no room or directivity), quasi-static coordination
  epochs, point-like membranes, modelled clocks, channels and faults; CAN-1 has not been built and the
  repository holds no measurement of a distributed system, so nothing is experimentally validated; the MCP
  tool rows of RES-DPS-037 remain open.
*Verification:* `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults/demo_u_cooperative_physical_network`,
`DistributedPanelTest.TheCan1StudyRunsInTheAnalysisSection`, `DistributedPanelTest.TheScenesFieldAndItsPointValuesAreDrawn`;
the demonstration's views checked on 1920 x 1080 frames of its own steps.

**Verification (RES-DPS-038..041):** `tests/core/test_distributed_laboratory.cpp`, `tests/core/test_distributed_can1.cpp`,
`tests/app/test_distributed_panel.cpp`, `tests/app/test_demo_studio.cpp` (Demo U).


## Stage 8: numerical integrity and model fidelity (REQ-CHAT-20261128-180, ADR-000321)

### RES-DPS-042 — Numerical integrity, model cards and the milestone's verification

- **Model cards:** every model the framework runs - each available coupling and port model of the
  catalogues, the network operator, the full-wave reference, the coordination run, sensing and
  estimation, digital and wave-mediated channels, clocks, material transitions, faults, optimization,
  the energy ledger and the laboratory's alignment - states its governing equations, assumptions,
  boundary conditions, spatial and temporal resolution, solver, coupling method, stability constraints,
  convergence criteria, fidelity and known limitations, with the integrity checks and tests that enforce
  it (`coupling::distributedModelCards()`, the catalogue's `modelCards`).
- **Integrity checks of a run** (`coupling::checkDistributedIntegrity`, the evaluation `integrity`), each
  verified, failed, assumed, not applicable or not evaluated with its value, limit, method and statement:
  time-step compatibility (the epoch against 5 x the longest propagation delay and 5 x the slowest decay
  of a resonant port, the update periods on the epoch grid, a whole number of epochs), coupling stability
  (no port delivers power; the clock-correction loop's roots), numerical energy drift (the run's books
  epoch by epoch with the ducts' wall losses), synchronization of the subsystems (each latency as the
  epoch grid represents it), propagation-delay accuracy (each free-field delay against the path over the
  speed of sound), accumulated approximation error (the share of the run in which the field had not
  settled after a change of the drive), the linear solve (relative residual, reciprocal condition), the
  frequency-domain network's linearity, stationarity and coupling (stated), and independent checks (the
  far field integrated over a sphere against the radiated power; the errors of independent responses and
  single scattering).
- **The run states what its epochs do not resolve:** an epoch short against the ports' ringing
  (`portDecayTimes`: 2 M / R of a Helmholtz port, 2 m / c of a membrane or mechanical port), a duration
  that is not a whole number of epochs, a policy's or a slower sensor's period off the epoch grid, and
  every warning of the network solved in an epoch (once, with its first time) are warnings of the run;
  the record keeps the duct loss, the worst epoch's energy residual and the solves' residual and
  condition. The run's energy statement books the ducts' wall losses.
- Every test item of the milestone (core, physics, integration, GUI, regression) is mapped to its test
  and reference in `docs/distributed/NUMERICAL_INTEGRITY.md`, with the definition of done classified.
*Verification:* `DistributedIntegrity.EachDelayIsItsPathOverTheSpeedOfSound` (r / c), `DistributedIntegrity.AResonantPortRingsForTheReciprocalOfPiTimesItsBandwidth` (2 M / R against 1 / (pi df) of the swept resonance), `DistributedIntegrity.TheNetworkSolveIsConditionedAndItsFarFieldIsItsRadiatedPower` (W1 + W2 + 2 sqrt(W1 W2) sinc(kd) cos(dphi)), `DistributedIntegrity.TheRunsBooksCloseEpochByEpochWithDucts`, `DistributedIntegrity.TheClockLoopIsCheckedWhereItsRootsSayItIsStable` (0 < g < 2 at d = 0, 0 < g < 1 at d = 1), `DistributedIntegrity.ARunStatesWhatItsEpochsDoNotResolve`, `DistributedIntegrity.EveryModelHasACardWithEveryFieldAndTheServiceRunsTheChecks`, `DistributedPanelTest.TheEditedNetworkIsKeptWithTheProjectFile`.
