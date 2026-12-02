# ADR-000286: Distributed sensing, messaging, clocks and coordination execute on the network operator

**Status:** ACCEPTED
**Date:** 2026-11-30
**Request:** REQ-CHAT-20261128-175 (Prompt 38, stage 3 of 8)
**Requirements:** RES-DPS-014..020 (`docs/requirements/distributed_physical_systems.md`)
**Builds on:** ADR-000281 (the description), ADR-000283 (the network operator), ADR-000244
(sensors, estimators and loops of `control/`), ADR-000259 (encodings and detection of `computing/`)
**Method:** `docs/physics/DISTRIBUTED_CONTROL.md`

## Context

Stage 3 asks for:

- local sensing with realistic instruments, local estimation, and true, measured and
  estimated state kept apart;
- four coordination architectures that are real execution models;
- local policies that declare what they need;
- measurable cooperative objectives;
- communication through the wave field as well as digital messages, with one protocol;
- clocks, synchronization and the consequences of timing error;
- stability where it can be established.

The existing pieces are:

- `control::Sensor` (gain, bias, noise, saturation, quantization, calibration, latency,
  dropouts), `control::KalmanFilter` and `ExtendedKalmanFilter`;
- `computing`'s noncoherent detection probabilities;
- the network operator of stage 2.

Missing: drift, bandwidth and failure of a sensor; clocks per node; messages; channels;
multi-node coordination.

## Decision

1. **Instruments are declared with their characteristics** on the sensor declaration (optional;
   none is an ideal instrument, stated). `coupling::PhasorSensor` reads a complex amplitude
   through the node's clock, the bandwidth, the drift, two `control::Sensor`s and the failure.
   `control::Sensor` is used as it is (the drift enters as a bias before it), not changed.
2. **Local estimation uses `control::KalmanFilter`** on a phasor random walk. No unscented filter
   is added: no model of this stage needs one.
3. **One protocol, several channels** (`coupling::MessageNetwork`). Digital channels are data.
   A wave-mediated channel is M-FSK on the field the network operator computes, detected
   with `computing`'s noncoherent error probability; its energy is the sender's injected
   power.
4. **Every node has a clock**; ideal time only when a run asks for it. Synchronization is by
   messages (reference or consensus), time-stamped at arrival.
5. **The coordination engine is quasi-static over control epochs** on the network operator. The
   four architectures differ in which node runs which law from which information, and the
   message flow of a run shows it.
6. **Laws are a catalogue in the description** (`coordinationLaws()`, each of one policy kind).
   They are executed in `coupling`. A learned policy has no law.
7. **Stability statements are limited to what is established:**
   - the delayed correction loop (exact roots);
   - linear consensus (eigenvalues);
   - local linearization of an iteration.

   Each carries its scope.

## Consequences

- A run is reproducible from its seed and states its assumptions. It is quasi-static: no
  transient of the wave field within an epoch.
- The control laws are phase control of acoustic actuators at one frequency (focusing). Other
  objectives (suppression, capture, material states) come with stages 4 and 5. They will use
  the same engine, messages and clocks.
- Stage 5 adds faults and recovery beyond sensor failures and node moves, distributed
  optimization and the network ledger. Stage 6 shows the runs in the studio.
