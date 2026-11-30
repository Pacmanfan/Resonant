# ADR-000259: Physical information processing — a domain-independent computing data model, backends on the existing solvers, and five kinds of computation kept apart

**Status:** ACCEPTED
**Date:** 2026-11-29
**Type:** architecture
**Requirements:** `docs/requirements/physical_computing.md` RES-PHC-001..006 (the stages REQ-CHAT-20261128-144..152 add to it)
**Request:** REQ-CHAT-20261128-143
**Builds on:** ADR-000222 (lumped oscillator networks), ADR-000227 (laboratory), ADR-000228 (content-keyed revisions of architected matter), ADR-000241 (metastructure fidelity classes), ADR-000244 (dynamics, control, studies as JSON), ADR-000248 (visualization data model), ADR-000216 (services)

## Context

Prompt 36 asks for physical systems that process information through wave propagation,
interference, resonance and coupling, compared with a digital reference, and it insists that
actual physical computation, simulated physical computation, reduced-order models, digital
computation and hybrids are never confused. The application already computes everything the
first operations need - lumped resonator networks with their transfer functions and energy
ledgers, Helmholtz resonators, free-field superposition, the propagation matrix, a full-wave
FDTD solver, nonlinear dynamics, sensor and actuator models, signal processing, uncertainty
propagation and the laboratory's calibration and validation - but it has no description of a
computational task, of a physical network as a processing system, of an encoding, of a readout
chain, or of the kind of computation a result is. The audit is in
`docs/architecture/PHYSICAL_COMPUTING_ARCHITECTURE.md`.

## Decisions

1. **A data model without physics** (`src/core/computing`): the task (representations,
   operations, sequences) apart from the device; devices with a backend, a physical network
   (nodes, couplings, channels) and the encodings they declare with their limits;
   configurations; encodings, excitations, readouts, calibration, noise and uncertainty
   models, digital references, benchmarks with an explicit system boundary, validation
   records. It includes no physics domain, no lumped network, no coupling and nothing of the
   experiment framework (`tools/check_layering.py`).
2. **Backends, not engines.** A backend (registered in `src/core/coupling` from REQ-145 on)
   turns a configuration into a model of an existing solver (`oscillators`,
   `manipulators::Helmholtz`, `acoustics::FieldEvaluator`, `fdtd`) and its output into a
   computation record. No second solver is written for what one already computes; where no
   solver exists (frequency-domain finite elements, branched duct networks, tunable
   inertance) the limitation is stated and nothing is substituted.
3. **One catalog, open for kinds.** Every kind carries its parameters with SI units and ranges
   and its status: implemented (with its independent reference) or specified (with the
   request that executes it). New kinds - Prompt 37's material-state encodings and
   field-programmable networks among them - extend the catalog without changing the format.
   Parameters are quantities with units, converted or refused by `foundation/Dimensions`.
4. **Five computation classes and the data labels** (RES-PHC-004) are part of every result:
   a record that claims more than its class allows is refused. The model fidelity of a backend
   reuses `metastructure::Fidelity`; the data provenance at the visualization boundary maps onto
   `visualization::Provenance`.
5. **Strict, versioned, content-keyed documents.** The design is JSON with a format and a
   version, read strictly (unknown fields refused); content keys are the SHA-256 of the
   canonical document without names and provenance (as ADR-000228's revisions); revisions
   chain by parent key.
6. **A graph edge is not a wave path.** Couplings are physical elements of a domain or
   abstract connectivity; no backend builds an element from an abstract edge, and a physical
   element between nodes of another domain is refused.
7. **One service, one studio.** `PhysicalComputingService` starts with Describe and Validate;
   later stages add runs (as jobs where they are long), stored designs and the Physical
   Computing Studio. Prompt 37 extends them.

## Consequences

- A result can always say what computed it, from which configuration (by key), and which
  kind of computation it is.
- Adding an operation means adding a catalog kind and its execution in a backend with an
  independent reference; the data model and the service contract stay.
- The data model refuses more than a permissive one would (unknown fields, undeclared
  encodings): documents must be written against the catalog, which the service describes.
- This stage executes nothing physical; every kind is "specified" until its stage lands.
