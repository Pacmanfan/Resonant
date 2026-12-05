# WORK-000183: Programmable structures stage 9: PWS-1, its study, laboratory models and Demo Q

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-19-experimental-validation-int-req-chat-20261128-141.md
**Requirements:** RES-PGM-041, RES-PGM-042, RES-PGM-043, RES-PGM-044
**Decision:** ADR-000258
**Evidence:** VER-000190
**Test-Suites:** core, app, layering, audits
**Test-Run:** 20261202T135955-695073

## Scope

REQ-CHAT-20261128-141, stage 9 of 10 of Prompt 35: experimental validation (section 19), the
flagship application PWS-1 and its reconfiguration study (section 20), and Demo Q, Matter That
Reconfigures (section 21).

## Implementation

- `src/core/coupling/Pws1.{h,cpp}`: PWS-1 (frame on rubber mounts, aluminium channels, sliding
  steel gates with linear drives, three resonators behind solenoid covers; configurations A
  direct, B attenuate, C redirect) and `pws1Study` (per configuration: geometry, connectivity,
  materials, boundary conditions, resonance, transmission, reflection, absorption, the operating
  ledger, the closed gate plates' frame model, holding power, limitations, fidelity; transitions
  A -> B -> C -> A with duration, work, energy, mount transient and wave change; reachability; the
  manifest); the service evaluation `referenceStudy`; `examples/programmable/pws-1.resonant`.
- `src/core/coupling/ProgrammableLaboratory.{h,cpp}`: the laboratory models
  `programmable.transmission`, `programmable.joint-trajectory`, `programmable.transition-energy`;
  the configuration state recorded with a measurement and checked before a comparison; the
  programmable-structure model link. Wired into `coupling/LaboratoryModels.cpp`,
  `coupling/LaboratoryStudies.cpp` and `laboratory/Laboratory.{h,cpp}`; references registered in
  `tests/core/test_reference_results.cpp` and `docs/verification/REFERENCE_RESULTS.md`.
- `coupling/ProgrammableNetworks`: massless components with nothing elastic attached are left out
  of a lumped network.
- Demo Q: `demos/sequences/demo-q-matter-that-reconfigures.json`, its profile, presenter notes and
  manifest entry; the panel's Study tab and its views for Demo Studio (`runReferenceStudy`,
  `showView`); `src/app/DemoController.cpp` runs `programmable.study` and shows panel
  `programmable` views.

## Tests

- Core: `Pws1.*` (2 cases: the valid reference design; the study - routing, attenuation at the
  resonance, the closed plate against 5 F L^3 / (384 E I) and (pi / 2 L^2) sqrt(E I / (rho A)),
  reachability, reproducibility), `ProgrammableLaboratory.*` (2 cases: the transfer-matrix
  transmission of configuration A, the drive's trapezoid, the covers' 3 x 0.1 J and the gates'
  2 (f d / eta + P_h T) + 0.3 J; comparisons refused without or with another recorded state, a
  synthetic trace compared over its time history and labelled synthetic, the model link's
  staleness).
- GUI: `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults` runs Demo Q.
- The scripts/run_tests.py run is linked below as **Test-Run:**.

## Regression impact and documentation

- Additive: three laboratory models, one model link kind, one demonstration, one panel tab.
- Documentation: RES-PGM-041..044, `docs/programmable/PWS_1_REFERENCE_STUDY.md`,
  `docs/demos/DEMO_CATALOG.md`, the help page, `docs/requirements/requirements.txt`,
  `docs/README.md`, `IMPLEMENTATION_STATUS.md`.

## Limitations

- Illustrative dimensions and actuators; plane-wave and lumped models; the covers are switch
  characteristics (Demo Q captions scene 6 as idealized); a simulation, nothing measured, not
  experimentally validated.

## Traceability

REQ-CHAT-20261128-141 -> RES-PGM-041, RES-PGM-042, RES-PGM-043, RES-PGM-044 -> WORK-000183 -> evidence (pending)

## Transitions

- 2026-12-01T00:49:07.176920+00:00 created in active by agent-dev-20261129104852-c8369e
- 2026-12-02T19:09:33.322542+00:00 active -> completed by agent-dev-20261129104852-c8369e
