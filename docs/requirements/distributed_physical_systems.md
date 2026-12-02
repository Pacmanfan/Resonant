# Distributed physical systems (RES-DPS)

**Owner of:** `RES-DPS-001..031`

**Requests:** REQ-CHAT-20261128-173 (Prompt 38, distributed physical intelligence and
cooperative wave systems: the audit, the architecture and the network foundation),
REQ-CHAT-20261128-174 (stage 2: physical coupling between nodes, the network operator),
REQ-CHAT-20261128-175 (stage 3: sensing, messages, clocks and coordination),
REQ-CHAT-20261128-176 (stage 4: cooperative field-programmable materials),
REQ-CHAT-20261128-177 (stage 5: resilience, distributed optimization and network energy). The
stages REQ-CHAT-20261128-178..180 extend this requirement file.
**Decisions:** ADR-000281, ADR-000283, ADR-000286, ADR-000288, ADR-000289. **Architecture:** `docs/architecture/DISTRIBUTED_ARCHITECTURE.md`.
**Physics:** `docs/physics/DISTRIBUTED_NETWORK.md` (stage 2 on), `docs/physics/DISTRIBUTED_CONTROL.md` (stage 3), `docs/physics/DISTRIBUTED_MATERIALS.md` (stage 4), `docs/physics/DISTRIBUTED_RESILIENCE.md` (stage 5).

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
