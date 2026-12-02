# WORK-000189: Distributed physical systems: cooperative field-programmable materials (Prompt 38 stage 4)

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-8-cooperative-field-programmab-req-chat-20261128-176.md
**Requirements:** RES-DPS-021, RES-DPS-022, RES-DPS-023, RES-DPS-024, RES-DPS-025
**Decision:** ADR-000288
**Evidence:** VER-000181
**Test-Suites:** core, audits
**Test-Run:** 20261202T121822-4151867

## Scope

Stage 4 of 8 of Prompt 38 (REQ-CHAT-20261128-176): field-programmable materials in the nodes of a
distributed system, acting on the network only through the chain control input -> material state
-> constitutive response -> network response, with their costs, limits and uncertainty, and the
stage's principal question: do coordinated material states improve the network against
independently chosen ones?

The second of a batch of three (175, 176, 177) applied together and covered by one full t2 (ADR-000277);
this request's own run reuses the heavy groups of that run. The description's material fields
(`PortModel::material`, `PortModelSpec::material`, the two port models in the catalogue) are in
`DistributedSystem.*`, committed with REQ-CHAT-20261128-175.

## Implementation

- `src/core/coupling/DistributedNetwork.{h,cpp}`: the layer of a material port from
  `coupling::evaluateMechanism` (piezoelectric.shunt-stiffness) at the port's actual shunt; the
  mechanical port's stiffness and damping and the membrane's device impedance from it; per port the
  modulus, layer stiffness, loss factor, shunt power and layer voltage; `NetworkOptions::materials`
  and `shunts`.
- `src/core/coupling/DistributedMaterials.{h,cpp}` (new): `networkMaterials` (from the project's fpcm
  workspace), `materialChain` (the four links with costs and limits), `actualShunt` and
  `switchingHistory` (transitions by the material's law; threshold and hysteresis refused),
  `objectiveSpread` (Monte Carlo through the chain), `compareMaterialCoordination` (independent
  against cooperative, measured on the network).
- Requirements RES-DPS-021..025, ADR-000288, `docs/physics/DISTRIBUTED_MATERIALS.md`, rows in
  `requirements.txt`, `decisions.txt`, `DECISIONS.md`, `docs/README.md`, `IMPLEMENTATION_STATUS.md`,
  and the architecture's status (`docs/architecture/DISTRIBUTED_ARCHITECTURE.md`).

## Tests

- `tests/core/test_distributed_materials.cpp` (new, 6 cases), each against an independent value: the
  mass on its shunted strip by hand and the open-to-short ratio 1 / (1 - k31^2); the resistive
  shunt's loss peak k31^2 / (2 sqrt(1 - k31^2)) and supplied = shunt + damper power; the membrane's
  impedance read back as p / q and the network's energy balance; the first-order transition and the
  refused laws; the voltage outside the validated range, the spread of d31 through the chain and the
  refusals; the exhaustive cooperative optimum against every single-node change (protected mass:
  independent 2.5e-9 m, cooperative 1.4e-9 m; two harvesters: 14.5 uW against 19.5 uW).
- `tests/core/test_reference_results.cpp`: registry entries for `port:mechanical.piezo-shunted` and
  `port:acoustic.piezo-membrane`.
- t2 run 20261202T121822-4151867 (this request): PASS - core/unit reused from the batch run
  20261202T114533-3781997 on the same binaries and inputs (1639 cases PASS there, these six among them),
  app/gui 206 and gui-demos 14 PASS, drift, doc integrity, invariants, repository, structure, layering PASS.

## Regression impact and documentation

- **Impact.** The network operator gains two port models and two optional options; systems without
  material ports solve as before (the stage-2 tests pass with initializers for the new fields only).
- **Documentation.** The requirement section, ADR-000288, the physics document, the indexes and the
  status rows.
- **Limitations stated.** One mechanism (linear passive shunts on a piezoelectric strip); thermal
  effects, fatigue and degradation not modelled; the cooperative choice is computed from the model at
  one place, not executed through the coordination engine's messages.

## Traceability

REQ-CHAT-20261128-176 -> RES-DPS-021, RES-DPS-022, RES-DPS-023, RES-DPS-024, RES-DPS-025 -> WORK-000189 -> evidence (pending)

## Transitions

- 2026-12-02T17:10:38.389902+00:00 created in active by agent-dev-20261129232431-8704f6
- 2026-12-02T17:26:10.259390+00:00 active -> completed by agent-dev-20261129232431-8704f6
