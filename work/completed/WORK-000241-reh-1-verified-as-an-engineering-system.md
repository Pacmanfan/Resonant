# WORK-000241: REH-1 verified as an engineering system: independent checks of every model and Demo O's numbers

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-19-scientific-verification-and-req-chat-20261128-122.md
**Requirements:** RES-REH-046, RES-REH-047
**Evidence:** VER-000242
**Test-Suites:** core, app

## Scope

Prompt 33 step 9 (REQ-CHAT-20261128-114, the Resonant Energy Harvester REH-1), the milestone's
verification and completion: automated tests of the acoustic, mechanical and piezoelectric models,
the integrated chain, the optimization, the laboratory and the GUI and Demo Studio (section 19),
each against analytical references or an independent model, never only a non-empty result; the
documentation and governance (section 22); the completion criteria (section 24), reported
honestly where partial. No architecture change: no ADR.

### Audit: what existed and what was added

The audit of the existing tests (steps 1 to 8: EH, EHR, HA, HD, HO, HL, HS, HSc and the bell's EB,
BR, PM, PS, TR, LI; Panel and Demo) is in `docs/physics/REH_1_VERIFICATION.md`, item by item. Most
of section 19 existed with independent references (the plane-wave relation, the available power
against the bell's F^2/8R, the cavity chain to 1e-9, the coupled modes by hand, the ledger's
residual with injected faults, the transient against the steady state, the optimum against a
direct sweep, the laboratory's calibration and validation, the published piezoelectric tables).
Added where the audit found only a direction, a non-empty check or nothing:

| Item | Before | Added |
|---|---|---|
| Reflection and transmission | standing wave, two-port reciprocity | a duct into its characteristic impedance reflects nothing, a rigid end admits nothing, power passes |
| Modal scaling, mass and stiffness sensitivity | sensitivity sign only | Euler-Bernoulli 1/L^2, Helmholtz 1/sqrt(V) to 1e-9 |
| Damping and dissipation | balance only | c = 2 zeta sqrt(K m), structural loss = c |v|^2 / 2 at three frequencies |
| Open and short circuit | bell behind a baffle | the device: V = theta x / C, I = omega theta x; P = V^2/2R = Re(V I*)/2 |
| Coupling energy | bell level | k^2 = theta^2/(K C), f_sc and f_oc from the lumped equations, open/shorted = sqrt(1+k^2) |
| Coupling sign | modes only | reversed poling: V' = -V, the same deflection and power |
| Numerical stability | the diagnostic passes | the settled power independent of the step asked for, to 1e-6 |
| Constraint enforcement, feasible and infeasible | a violation counted per evaluation | an optimization run under a voltage limit: feasibility exactly when the limit is met, the best feasible kept, at a cost in power |
| Configuration persistence | core save and load | the workspace: an edited device and its revision through save and reopen, the same steady state |
| Demo O | steps done, no digits in captions, files written | the study's incident wave against 100 dB computed in the test, every ledger check, the engine's optimum not above the sweep's |

## Implementation

- No application code changed: this step verifies the device.
- `tests/core/test_harvester_verification.cpp` (new), `tests/app/test_energy_harvester_panel.cpp`, `tests/app/test_energy_harvester_demo.cpp`.
- `docs/physics/REH_1_VERIFICATION.md` (new): sections 19, 22 and 24 item by item and what is open.

## Tests

- `HarvesterVerification.*` (8 cases): `OpenAndShortedTerminalsFollowTheLumpedTransducer`, `TheCouplingEnergyMovesTheResonanceAsTheLumpedEquationsSay`, `TheResonatorsScaleAsTheirClosedFormsSay`, `ReversedPolingReversesTheVoltageAndNothingElse`, `TheStructuralLossIsTheDampersWork`, `TheTransientIsResolvedWhateverStepIsAskedFor`, `ADuctReflectsNothingIntoItsOwnImpedanceEverythingAtARigidEndAndPassesItsPower`, `AVoltageLimitIsEnforcedByTheOptimizationRun`.
- `EnergyHarvesterPanelTest.AnEditedDeviceAndItsRevisionSurviveSavingAndReopening` (new).
- `EnergyHarvesterDemoTest.DemoORunsFromACleanStateAndWritesItsReport` (extended: numbers checked).

**Test-Run:** 20261204T121204-3294446 (t2 PASS: core 1915 cases, app/gui 294, app/gui-demos 39, audits, layering)

## Regression impact and documentation

- Tests and documentation only.
- Documentation: RES-REH-046..047 (`docs/requirements/energy_harvester.md`, `requirements.txt`), `docs/physics/REH_1_VERIFICATION.md`, `IMPLEMENTATION_STATUS.md`, `docs/README.md`.

## Limitations

- Section 24, criterion 19: the CMake build and CTest run on master in the lead's periodic t3 run, not in this request's t2.
- The laboratory has synthetic data only; REH-1 stays unvalidated against experiment.
- The workspace has no report export of its own; the reference study writes the report and exports.
- The harvester's laboratory files are SI; unit conversion is tested generically, not with a harvester file in other units.
- Sensitivities are checked for direction, not against a finite difference.
- Demo O's profile has no numerical criteria of its own (the study's export has no fixed file name for the criteria format); its test checks the numbers, and the coverage report still lists it as shown, not checked numerically.
- The reference study's optimum (40 evaluations) is 6 % below the direct sweep's power in the recorded run; the agreement is reported, not bounded.

## Traceability

REQ-CHAT-20261128-122 -> RES-REH-046, RES-REH-047 -> WORK-000241 -> evidence (pending)

## Transitions

- 2026-12-04T16:53:35.808068+00:00 created in active by agent-dev-20261204070859-e0e9ee
- 2026-12-04T17:32:48.476769+00:00 active -> completed by agent-dev-20261204070859-e0e9ee
