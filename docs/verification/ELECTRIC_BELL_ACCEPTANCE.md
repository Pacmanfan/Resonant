# The Electric Bell: acceptance (Milestone 30)

**Requirement:** RES-BELL-034 (REQ-CHAT-20261128-073). **Requests:**
REQ-CHAT-20261128-057..073 (Prompt 30) and the struck hand bell,
REQ-CHAT-20261129-006, -009, -011.

Each acceptance criterion of Prompt 30 with the requirement that owns it, the
tests that verify it and what remains open. A criterion is met only when its
tests pass in the t2 run of the request that closes it; the demonstration video
alone meets nothing. Requirements: `docs/requirements/electric_bell.md`
(RES-BELL) and `docs/requirements/electric_bell_demonstration.md` (RES-BELLDEMO).

| # | Criterion | Owner | Verification | Status |
|---|---|---|---|---|
| 1 | A reusable acoustic-to-mechanical-to-piezoelectric-to-electrical conversion architecture | RES-BELL-011 (ADR-000247) | `Transduction.*`; the same transduction drives the struck bell's cantilever behind its resonator (`HandBell.TheResonatorAndTheCantileverInTimeMatchTheSteadySolution`) | met |
| 2 | A reference Electric Bell configuration is operational | RES-BELL-002, -003 | `ElectricBell.TheReferenceSystemIsValidAndSurvivesItsJsonForm`, `BellAcceptance.TheReferenceChainIsVerifiedAcrossFrequenciesAndLoads` | met |
| 3 | Acoustic excitation produces a physically meaningful mechanical response | RES-BELL-004..008 | `ElectricBell.TheReferenceSourceLoadsTheFaceAsCalculatedByHand`, `ElectricBellResponse.TheReferenceMatchesTheChainWrittenOutByHand`, `HandBell.TheStruckBellRingsHeardAtTheListenerAndDrivesTheChain` | met |
| 4 | The mechanical response produces electrical output through a piezoelectric model | RES-BELL-009, -018 | `ElectricBellSpatial.TheStaticStressAndPotentialFollowTheBeamFormulas`, `ElectricBellSpatial.TheFieldsInTheLayersAgreeWithTheTerminalsAndTheFrame`, `PiezoelectricSolid.*` | met |
| 5 | The electrical loading influences the response wherever two-way coupling is claimed | RES-BELL-011, -012, -028 | `Transduction.TheElectricalLoadActsBackOnTheStructure`, `ElectricBellResponse.OpenAndShortCircuitDifferAndBoundTheLoadedResponse`, `BellAcceptance.TheElectricalLoadActsBackOnTheResonance`; the cantilever acts back on the Helmholtz cavity (`HandBell.TheStruckBellRingsHeardAtTheListenerAndDrivesTheChain`) | met; one-way where stated: the air does not act back on the source or the struck bell |
| 6 | The electrical output is connected to a real modelled circuit or load | RES-BELL-010 | `ElectricBell.TheDefinitionsCircuitIsTheLoadNetwork`, `ElectricBellAccounting.ARectifierStoresEnergyAndTheLedgerSaysHowWellItCloses` | met |
| 7 | Energy transfer is accounted for across the modelled domains | RES-BELL-014, -015, -028 | `ElectricBellAccounting.*`, the struck bell's junctions (`HandBell.TheStruckBellRingsHeardAtTheListenerAndDrivesTheChain`) | met |
| 8 | Conservation residuals are calculated and reported | RES-BELL-015 | `ElectricBellAccounting.DiagnosticsGiveTheBalancesTermsAndTheToleranceWithItsReason`, `BellAcceptance.TheTransientReachesTheHarmonicSolutionWithAClosedLedger` | met |
| 9 | Analytical reference tests pass | RES-BELL-016, -017, -024, -025 | `ElectricBellValidation.TheReferencePassesEveryCheckWithItsNumbers`, `HandBell.TheRevolvedMeshRingsLikeAThinRing`, `HandBell.TheClappersStrikeFollowsHertzAndItsEnergyIsAccountedFor` | met |
| 10 | Numerical convergence is demonstrated for the applicable models | RES-BELL-013, -016, -024, -026 | `ElectricBellResponse.TheModalSolutionAddsHigherResonancesAndConvergesWithItsModes`, `Transduction.TheTransientSettlesToTheHarmonicSolutionAndItsBalanceConvergesWithTheStep`, `HandBell.TheReferenceBellsModesAreClassifiedAndConverge`; the struck bell's radiated numbers carry their change between two resolutions as their uncertainty | met |
| 11 | The visualization engine displays actual physical fields | RES-BELL-029, -030; RES-BELLDEMO-002, -003 | `ElectricBellVisualization.*`, `ElectricBellDemo.ThePresentationDrawsTheCalculatedState` | met |
| 12 | The Electric Bell workspace is integrated into the application | RES-BELL-031 | `ElectricBellServices.*`, `ElectricBellPanelTest.*`, `python/tests/test_electric_bell_api.py` | met |
| 13 | Parameter exploration is operational | RES-BELL-020..023 | `ElectricBellStudies.*`, `ElectricBellOptimization.*` | met |
| 14 | The demonstration runs through Demo Studio | RES-BELLDEMO-001, -005 | `ElectricBellDemo.TheDemonstrationRunsToCompletionAndEveryNarratedNumberAgrees` | met |
| 15 | A complete demonstration video can be generated | RES-BELLDEMO-007 (RES-DEMO-014) | the recording command; the kept recording | met by the demonstration track's recording; the test suites do not render a video |
| 16 | The exported video has a reproducibility manifest | RES-BELLDEMO-007 (RES-DEMO-015) | the kept recording's run manifest (build, steps, voice, numbers) | met by the demonstration track's recording |
| 17 | Experimental comparison is supported where suitable measurements exist | RES-BELL-032, -033 | `BellLaboratory.*` | supported and tested on synthetic data labelled so; no measured bell exists, so no comparison with a real measurement is claimed |
| 18 | Scientific limitations and model fidelity are visible to the user | RES-BELL-003, -031; RES-BELLDEMO-003 | `ElectricBell.TheFidelityLabelsAreDistinctAndOnlyTheLastClaimsEverything`, `ElectricBellOperations.ResultsAreThoseOfTheModelsWithTheirFidelityLabels`, `ElectricBellDemo.ThePresentationDrawsTheCalculatedState` | met |
| 19 | Existing regression tests pass | every request's t2 | the t2 run of each request (work records, `evidence/`) | met per request |
| 20 | Documentation and evidence are complete | RES-BELL-034 | this page; `docs/physics/ELECTRIC_BELL.md`; `docs/verification/ELECTRIC_BELL_VALIDATION.md`; the help (`ui.electric-bell`, `ui.electric-bell-panel`); the VER records | met |

## Limitations (all stated where the numbers are shown)

- The source is prescribed; the air does not act back on it, nor on the struck
  bell. The fully coupled spatial multiphysics fidelity is listed as not
  available.
- The coupled chain is reduced-order or modal; the finite-element resonator
  confirms it in the steady state and in its fields, not in time.
- The Helmholtz resonator is lumped; its losses are taken at its own resonance.
- The struck bell's profile and constants are illustrative; no measured bell
  exists, and its radiated numbers carry a 14 to 21 % two-resolution
  uncertainty at the default grid.
- Calibration and validation are tested on synthetic data only.
- The demonstration video is produced by the demonstration track's recording
  command, not by the test suites.
