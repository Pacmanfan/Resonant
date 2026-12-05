# REH-1: verification and completion

**Request:** REQ-CHAT-20261128-122 (Prompt 33 step 9, the last step of REQ-CHAT-20261128-114).
**Requirements:** RES-REH-046, RES-REH-047 (`docs/requirements/energy_harvester.md`).
**Tests:** `tests/core/test_harvester_verification.cpp` (`HarvesterVerification.*`, new) and the
suites named below. **Device:** REH-1 (`HarvesterDevice::reference()`,
`examples/conversion/energy-harvester.resonant`).

The milestone verified as an engineering system: each item of the request's section 19 with the
test that checks it and what that test compares against. A test that only finds a non-empty result
is not counted as verification. What remains open is listed at the end.

Test files (core): EH `test_energy_harvester.cpp`, EHR `test_energy_harvester_response.cpp`, HA
`test_harvester_accounting.cpp`, HD `test_harvester_designs.cpp`, HO `test_harvester_optimization.cpp`,
HL `test_harvester_laboratory.cpp`, HS `test_harvester_study.cpp`, HSc `test_harvester_scene.cpp`, HV
`test_harvester_verification.cpp`, EB `test_electric_bell.cpp`, BR `test_bell_response.cpp`, PM
`test_piezo_materials.cpp`, PS `test_piezoelectric_solid.cpp`, TR `test_transduction.cpp`; (app) Panel
`test_energy_harvester_panel.cpp`, Demo `test_energy_harvester_demo.cpp`. REH-1's cantilever is the
Electric Bell's reference resonator, so the bell's tests cover it.

## Section 19: the tests

| Item | Test | Compared against |
|---|---|---|
| 19.1 Plane-wave pressure and intensity | EH `ThePlaneWaveRelationGivesTheIntensityOnlyForAPlaneWave` | I = p_rms^2 / (rho c) to 1e-12; the dipole's near-field ratio worked by hand |
| Units and scaling | EHR `TheMostPowerfulLoadIsFoundAndItsValidityIsStated`; EH `TheAperturesAvailablePowerIsTheSimpleSourcesAbsorptionLimit` | twice the amplitude gives four times the power; I lambda^2 / 2 pi against the bell's F^2 / 8R (a second model) |
| Reflection and transmission | HV `ADuctReflectsNothingIntoItsOwnImpedanceEverythingAtARigidEndAndPassesItsPower` (new); HSc `TheLinkedViewsReadOneStateAcrossTheDomains`; HD `HarvesterStructures.EachTwoPortIsTheAcousticModelsOwn` | reflection coefficient 0 into Zc = rho c / S at three frequencies; no inflow at a rigid end; inflow = outflow; the rigid wall's standing wave 2A cos kd |
| Energy at acoustic boundaries | EHR `EveryStageBalancesAndEveryJoinHolds`, `NoPassiveDesignTakesMoreThanTheAvailablePower`; HD side-branch losses | the aperture's work against the sum of what leaves it, to 1e-9 |
| Frequency-response consistency | EHR `TheCollectorAndTheCantileverResonateTogetherNotAtTheirOwnFrequencies`, `ABandOfNoiseDeliversTheSpectrumWeightedPower`, `BehindTheHelmholtzResonatorItIsTheCavityChainsSteadyState` | the coupled modes' product by hand; a band against single tones; the hand bell's cavity chain to 1e-9 (cross-model) |
| 19.2 Modal frequencies | EB `TheReferenceResonatorMatchesTheBeamClosedForm`; PS `TheUnimorphsModesAgreeWithTheLumpedReference`; HV `TheResonatorsScaleAsTheirClosedFormsSay` (new) | Euler-Bernoulli to 1e-4; the Euler-Bernoulli frequency as 1/L^2 (ratio 1.44 for 1.2 L) and the Helmholtz resonance as 1/sqrt(V) (doubled cavity: 1/sqrt 2), to 1e-9 |
| Forced response | EHR; BR `TheReferenceMatchesTheChainWrittenOutByHand` | the chain written out by hand |
| Damping, dissipation | HV `TheStructuralLossIsTheDampersWork`, `TheCouplingEnergyMovesTheResonanceAsTheLumpedEquationsSay` (new); EHR balances; TR `AFreeDecayFollowsTheDampedOscillator` | c = 2 zeta sqrt(K m); the structural loss = c |v|^2 / 2 at three frequencies, to 1e-6 |
| Mass and stiffness sensitivity | HV `TheResonatorsScaleAsTheirClosedFormsSay`; HS sensitivity entries | the closed-form scaling laws above |
| 19.3 Open and short circuit | HV `OpenAndShortedTerminalsFollowTheLumpedTransducer` (new); BR `OpenAndShortCircuitDifferAndBoundTheLoadedResponse` | at 1 GOhm, V = theta x / C; at 10 mOhm, I = omega theta x, to 1e-3; both deliver under 1 % of a matched load |
| Load-dependent output | EHR load sweep; HL `TheModelIsTheDevicesCoupledSolution`; EB | an interior maximum; the terminal impedance against the sweep's optimum within 1 %; R = 1 / (omega C) |
| Constitutive tensor orientation | PM `TheCatalogConvertsToThePublishedStressChargeTables`, `ABendingLayerUsesTheUniaxialReductionNotTheClampedTensor`, `PolingAndConnectionDecideWhetherTwoLayersAddOrCancel`; PS `AFreePlateUnderVoltageStrainsByItsD33AndD31`, `AnOpenCircuitPlateUnderPressureShowsMinusG33PT` | published tables; d33, d31 and -g33 p t |
| Voltage, charge, current, power | HL; HSc; HV (P = V^2 / 2R = Re(V I*) / 2 to 1e-9) | I = V / R, P = V^2 / 2R; jω∫D3 dA = I within 2 % |
| Coupling energy | HV `TheCouplingEnergyMovesTheResonanceAsTheLumpedEquationsSay` (new); EB; PM reciprocity | k^2 = theta^2 / (K C); f_sc = sqrt(K/m) / 2 pi and f_oc = sqrt((K + theta^2/C) / m) / 2 pi; the device's cantilever open over shorted = sqrt(1 + k^2), to 1e-9 |
| 19.4 Acoustic to mechanical, mechanical to electrical | EHR (cross-model); HA ledger | the cavity chain; transferred = load + other electrical loss |
| Coupling direction and signs | HV `ReversedPolingReversesTheVoltageAndNothingElse` (new); EHR mode shift; TR `TheElectricalLoadActsBackOnTheStructure` | reversed poling: V' = -V, the same deflection and power, to 1e-9 |
| Energy conservation, no double counting | HA `TheLedgerHasOneInputAndEveryTransferOnce`, `AFailingCheckStopsTheResultBeingPresented`; EH `TheControlVolumeIsDefinedBeforeAnyEfficiency` | residual below 1e-9; an injected double input caught |
| Interval integration | EHR `InTimeTheDeviceSettlesOnItsSteadyStateAndKeepsItsLedger`; HA | the transient's settled power against the steady state within 1 %, residual below 1e-6 |
| Numerical stability | HV `TheTransientIsResolvedWhateverStepIsAskedFor` (new) | the settled power the same to 1e-6 whether 25, 50, 100 or 800 steps per period are asked for (the circuit's time constant bounds the step), residual below 1e-6 |
| 19.5 Objective evaluation | HO `TheAdapterOffersTheDeviceAndItsFiguresOfMerit` | the evaluation equals the frequency response's peak power |
| Constraint enforcement, feasible and infeasible | HV `AVoltageLimitIsEnforcedByTheOptimizationRun` (new); HO `AnInvalidCandidateIsRejectedWithTheReason` | candidates on both sides of a voltage limit; each feasible exactly when it meets it; the best kept meets it and gives less than the unconstrained best |
| Reproducibility | HO; HS | the same optimum to 1e-9; identical run ids |
| Sensitivity to parameters | HO `ARobustEvaluationIsNotTheNominalOne`; HS | minimum below nominal below maximum (direction only) |
| Independent check of the optimum | HO `TheOptimumIsFoundAndAnIndependentSweepAgrees`; Demo (new) | the engine's load against a direct sweep (a separate code path, the same model) within 5 %; in Demo O's study, the engine's power never above the sweep's |
| 19.6 Laboratory | HL `SyntheticMeasurementsAreComparedCalibratedValidatedAndApplied`; LI | SHA-256 and metadata; zeta and d31 recovered within 3 sigma; validation on the calibration run refused; a new revision with provenance; the CSV byte-identical; generic unit conversions |
| 19.7 Device creation and editing, simulation, comparison | Panel `TheWorkflowRunsFromTheDeviceToItsComparison` | the changed load in the project; a different power; the comparison's gain factors |
| Configuration persistence | Panel `AnEditedDeviceAndItsRevisionSurviveSavingAndReopening` (new); EH save and load | the load, the revision and its label after saving and reopening in a fresh window; the same steady-state power to 1e-12 |
| Result visualization | HSc | the scene's datasets from one state (core) |
| Optimization workflow | Panel (problem added); Demo O runs it; HO | as above |
| Report export | HS `TheReportAndTheExportsNameTheRevisionAndTheRun`; Demo O | the report and exports name the revision and the run |
| Demo O from a clean state | Demo `DemoORunsFromACleanStateAndWritesItsReport` (extended); `DemoStudioTest/.../demo_o_energy_harvester` | 100 dB is p_rms = 2 Pa and I = 9.680e-3 W/m2 (computed in the test); every ledger check passes; the engine's optimum is not above the sweep's |
| Video export and manifest | the Demo Studio recording tests (`DEMO_REGRESSION_TESTING.md`); the run manifest of every Demo O run | as for every demonstration |

Independent or cross-model comparisons: the hand bell's cavity chain (to 1e-9), the bell's F^2 / 8R,
the coupled modes by hand, a band against tones, the transient against the steady state, the
duct's two-port against its characteristic impedance, the lattice law, the terminal impedance
against the load sweep.

## Section 22: documentation

| Item | Where |
|---|---|
| Architecture | `docs/architecture/ENERGY_HARVESTER_ARCHITECTURE.md` |
| Device and component models, equations, solver fidelity, assumptions and limits | `docs/physics/ENERGY_HARVESTER.md` (its "Fidelity" and "Limits" sections) |
| User guide, engineering workflow | `help/src/ui/energy-harvester-panel.md` (the nine sections in the order of the engineering process), `help/src/ui/energy-harvester-demo.md` |
| Reference study | `docs/physics/REH_1_REFERENCE_STUDY.md` |
| Demo O | `docs/demos/ENERGY_HARVESTER_DEMO.md`; the catalog `docs/demos/DEMO_CATALOG.md` |
| Feature coverage | `demos/coverage.json` (`energy-harvester`), `docs/demos/DEMONSTRATION_COVERAGE.md` |
| Status | `IMPLEMENTATION_STATUS.md` (the rows of REQ-CHAT-20261128-114 to -122) |
| Decisions | the ADRs of steps 1 to 8; this step changes no architecture |

## Section 24: completion criteria

| # | Criterion | Met by |
|---|---|---|
| 1 | REH-1 configured and saved | EH save and load; Panel persistence (new) |
| 2 | The acoustic input physically defined | the plane-wave tests; Demo O's incident wave |
| 3 | The mechanical resonator modeled | EB, PS, HV scaling |
| 4 | The piezoelectric stage genuinely coupled | EHR open-circuit mode shift; TR back-action; HV coupling energy and poling |
| 5 | The electrical load modeled | EHR, HL, HV open and short circuit |
| 6 | Useful electrical output calculated | the load sweep; HL |
| 7 | The energy ledger operational | HA |
| 8 | Conservation diagnostics tested | HA, including injected faults |
| 9 | Frequency response | EHR |
| 10 | Conventional and engineered designs compared | HD, Panel |
| 11 | Optimization on actual device parameters | HO, HV constraint run |
| 12 | Material architecture and supported metamaterial designs evaluated | HD: graded and lattice layers (`ALatticeLayerIsHomogenizedByItsFamilysLawAndSaysSo`), ducts, horns, the locally resonant duct (`resonator-duct`) and fluid layers; a structure it cannot represent, such as a metasurface, is refused (`AStructureRefusesWhatItCannotRepresent`) |
| 13 | The integrated workspace usable | Panel |
| 14 | Visualization from simulation data | HSc |
| 15 | Laboratory measurements imported and compared | HL (synthetic data only) |
| 16 | Calibration and validation distinct | HL |
| 17 | Demo O from a clean state | Demo, the per-demonstration case |
| 18 | Reports and exports keep their provenance | HS |
| 19 | Core, GUI, CMake build, CTest, audits | the request's t2 run (core, GUI, audits); the CMake build and CTest are the lead's periodic run on master (t3), not this request's |
| 20 | The T2 gate | the request's gate record |
| 21 | ADR, WORK, VER, documentation | WORK and VER of this request; no ADR (no architecture change); this document |
| 22 | Committed and pushed | the request's commit on master |

## What is open

- The laboratory has synthetic data only: no measured REH-1 exists, so the device is reported as
  unvalidated against experiment.
- The workspace has no report export of its own; the report and exports come from the reference
  study (`harvester.study`, Demo O).
- Units: the harvester's laboratory files are SI; conversions are tested generically by the
  laboratory's import tests, not with a harvester file in other units.
- Sensitivity: the study's normalized sensitivities are checked for direction and presence, not
  against a finite difference.
- Demo O's profile has no numerical verification criteria of its own: its numbers are read from the
  study's export, which the criteria format does not name by a fixed file; the Demo O test checks them.
  The coverage report therefore still lists Demo O as "shown, not checked numerically".
- In the reference study the optimization's agreement with the direct sweep is reported, not bounded:
  in the recorded run the engine's load was 18.8 kOhm against the sweep's 29.9 kOhm (6 % less power)
  after 40 evaluations.
