# ADR-000314: Field-programmable computational networks, programmable operations and adaptive physical computing

**Status:** ACCEPTED
**Date:** 2026-12-04
**Request:** REQ-CHAT-20261128-166 (Prompt 37 stage 4: sections 5, 10 and 12)
**Requirements:** RES-PHC-082..087 (`docs/requirements/physical_computing.md`)
**Builds on:** ADR-000244 (adaptive systems: passive, active and computational adaptation), ADR-000259 (physical computing), ADR-000294 (programmable physical computing), ADR-000304 (the Studio's modules)

## Context

Prompt 37 asks that a computational network change its physical transfer behaviour through
controlled local material states, that the mapping control input -> material state -> constitutive
response -> physical network response be computed stage by stage, that a physical operation be
described by its task, mechanism, material, structure, encoding, controls, range, measurement,
decoder, reference, fidelity and limitations, that the configuration-dependent operations be
calculated outcomes with a feasibility assessment before optimization, and that a physical computing
system adapt to measured inputs with passive, active and computational adaptation kept apart and a
digital controller labelled hybrid. The audit found:

- the material chain (`programConfiguration`) stopped at the element parameter: the network-response
  stage was named but not reported;
- nothing stated which of the ten changes of section 5 a device's materials can produce, and with
  which range; anisotropy and orientation are not produced by the implemented mechanisms;
- operations were run and compared on configurations (RES-PHC-022), but no record described an
  operation on a device, classified what a configuration actually performs, or assessed whether the
  device's material states reach an operation (inverse design checks only the structure, RES-PHC-064);
- transitions (RES-PHC-023) are computed between two configurations, but no sequence of
  configurations was checked for reproducibility;
- the adaptive systems (`coupling/AdaptiveLoop`) adapt energy harvesters (`AdaptivePlant`), not
  computing networks; the tracker, the sensors and the three adaptation kinds are reusable.

## Decision

1. **Two analysis modules in `coupling`, no new physics.** `ComputingReconfiguration` (sections 5 and
   10) and `ComputingAdaptive` (section 12) compute everything through the existing stages: the
   material stage and the programmed elements (`ComputingMaterialState`, `ComputingProgrammable`),
   the backends' models, transfers and modes (`ComputingBackends`), the operation library, the
   transition model (`ComputingTopology`, `oscillators::TunableNetwork`), the tracker and the sensors
   (`control/`). Ranges are computed by programming temporary configurations with the states the
   materials can take, never by assigning a parameter.
2. **Four request kinds and one extended kind.** `programmability`, `operation-profile`, `switching`
   and `adaptive` join the request entry (RES-PHC-036) and the Studio's modules (C Material
   Programming: programmability, switching, adaptive; A Task Designer: operation-profile); `program`
   gains the network-response stage. The protobuf contract does not change (requests are JSON);
   MCP reaches them through `run_physical_computing`.
3. **Calculated outcomes, not labels.** What a configuration performs is classified from its computed
   transfer magnitude (asymptotic slopes at the ends of a grid spanning its modes, its largest
   response and -3 dB band, the realized weights with several inputs). The feasibility verdict is
   achieved, reachable or not achievable by the material states, with the computed range.
4. **Adaptation only through states the materials produce.** An adaptive run's candidates must differ
   only in their material states (no network parameter, coupling or channel differences), so every
   switch is a change a mechanism makes. A shunt switches at once (RES-PHC-058); the network carries
   the transient. The controller is a digital part: a run with one is labelled hybrid with both
   records; without one, nothing adapts. Passive adaptation is stated absent for the implemented
   mechanisms.
5. **Stated, not claimed.** Anisotropy and orientation changes are unsupported (interfaces in the
   catalogue; the strips' axis is the device's geometry); a coupling switched off is structural; the
   switch's electrical side is a stated energy per cell; stability is assessed by stated sufficient
   criteria and counted reversals, not proven; adaptive runs are computed for mechanical lumped
   networks only (the transient of a tunable network).

## Consequences

- A field-programmable network is followed from its control input to its network response in one
  report, and what its materials can change is a computed table, not a promise.
- An operation the device's materials do not reach is said to be unreachable, with the range, before
  any optimization; one network is shown to perform several operations through computed outcomes.
- Adaptive physical computing is simulated end to end in time and labelled hybrid; nothing of the
  controller is counted as physical computation.
- Acoustic (Helmholtz) devices are profiled, assessed and switched (keys and responses), but their
  switching transient and adaptive runs are not computed: the transition model is the mechanical
  tunable network's.
