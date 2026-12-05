# Numerical Integrity and Model Fidelity of Distributed Physical Systems

**Status:** current (REQ-CHAT-20261128-180, Prompt 38 sections 19 to 21 and 23). **Requirement:**
RES-DPS-042 (`docs/requirements/distributed_physical_systems.md`). **Decision:** ADR-000321. **Code:**
`src/core/coupling/DistributedIntegrity.h` (model cards and checks), with additions to
`DistributedNetwork`, `DistributedCoordination`, `DistributedResilience` and `DistributedOperations`.

Local models, physical coupling, communication and control interact in a distributed run. This report
states what each model computes and how far it can be trusted, the checks that enforce it, the
numerical validation of the milestone and its test coverage. It follows the computing milestone's
integrity report (`docs/computing/NUMERICAL_INTEGRITY.md`): the same statuses, and nothing is reported
verified that was not computed. A visually impressive result is not evidence: every number below comes
from a test that computes its reference independently.

## Statuses

| Status | Meaning |
|---|---|
| verified | computed, and within the stated limit |
| failed | computed, and outside the limit: the result is not to be trusted there |
| assumed | the model's stated assumption, not checked by a computation |
| not-applicable | the model has nothing to check here, and the reason is given |
| not-evaluated | the check could not be computed (or the run was not requested), and the reason is given |

## Model cards

`coupling::distributedModelCards()` (the catalogue's `modelCards`, through `GetDistributedCatalog`,
Python and MCP) holds one card per model, each with its governing equations, assumptions, boundary
conditions, spatial and temporal resolution, solver, coupling method, stability constraints,
convergence criteria, fidelity, limitations, and the checks and tests that enforce it. Every coupling
and port model the catalogues offer as available has a card (checked by a test).

| Card | Covers | Solver | Temporal resolution | Fidelity |
|---|---|---|---|---|
| network-operator | the acoustic network | direct LU of the modified nodal system | none: steady state at one frequency | reduced-order network (compact monopoles, free field) |
| free-field-coupling | `acoustic.freefield.point` | closed form `e^{-jkr} e^{-alpha r} / r` | none | analytical |
| duct-coupling | `acoustic.duct.plane-wave` | exact plane-wave two-port, Kirchhoff wall losses | none | analytical (plane-wave) |
| full-wave-reference | `acoustic.fdtd` | explicit FDTD, 12 cells per wavelength, Courant 0.95 | `dt = 0.95 dx / (c sqrt 3)` | full-wave (reference only, one resolution) |
| helmholtz-port | `acoustic.helmholtz` | lumped closed form | none | lumped |
| impedance-port | `acoustic.impedance`, `acoustic.rigid` | stated impedance | none | lumped (stated) |
| material-port | `acoustic.piezo-membrane`, `mechanical.piezo-shunted` | constitutive chain, first-order transitions | transitions `1 - e^{-t / tau}` | lumped constitutive chain |
| mechanical-network | `mechanical.lumped`, `mechanical.spring`, `mechanical.damper` | direct LU of `K - w^2 M + j w C` | none | lumped |
| coordination-engine | the coordination run | operator splitting per epoch | the epoch (fixed) | quasi-static control simulation, not a transient wave simulation |
| sensing | instruments, Kalman filter | closed form, Kalman predict and update | one reading per epoch at most | instrument model |
| digital-channel | digital channels | event list | latency rounded up to the epoch grid (one epoch at least) | protocol model |
| wave-channel | acoustic and mechanical channels | M-FSK closed form | symbol durations | physical-layer model |
| clocks | clocks and synchronization | closed form | corrections at the synchronization period | analytical |
| faults | the fault models | the run recalculated | as the run's | recalculated physics |
| optimization | centralized and decentralized optimization | Nelder-Mead, SPSA (fixed budgets) | iterations | compared with the closed-form optimum |
| energy-ledger | network and run accounting | sums in the accounting framework | the epochs | accounting |
| laboratory | measurements of several nodes | alignment, least squares | the records' sampling | comparison with measurements |

## The checks of a run

`checkDistributedIntegrity(system, options)` and the evaluation
`{"operation": "integrity", "system", "options": {run options}, "run": true}`:

| Check | What is computed | Limit |
|---|---|---|
| time-step-compatibility | max(longest coupling delay, slowest port decay) / epoch; each policy's and slower sensor's period against the epoch grid; the duration in epochs | 1/5 of the epoch; on the grid; a whole number |
| coupling-stability | every port's absorbed power at the operating tone; the clock loop: reference `z^{d+1} - z^d + g` with d the correction's delay in synchronization periods, consensus `eps lambda_max(L)` | no port delivers power; spectral radius below 1 |
| energy-drift | (injected - radiated - absorbed - duct loss) / injected over the run, and the worst epoch | 1e-9 |
| solver-synchronization | each sensor's and channel's latency as the epoch grid represents it against its stated value | 10 % |
| propagation-delay | each free-field coupling's delay against its declared path (the straight line, or through its waypoints) over the speed of sound | 1e-9 relative |
| accumulated-error | changes of the drive x (longest delay + slowest decay) / simulated duration | 5 % of the run |
| linear-solve | `||A T - B|| / ||B||` and the LU's reciprocal condition, at the start and in the worst epoch (pressures and flows share one matrix, so the estimate also reflects their scaling: two monopoles give about 7e-8 with a residual of 1e-16) | 1e-10; 1e-12 |
| frequency-domain | linearity, stationarity and coupling, stated (one-way and missing couplings counted) | assumed |
| independent-check | the far field integrated over a sphere (48 x 96 points, 50 wavelengths or 10 x the system) against the radiated power; the errors of independent responses and single scattering | 1 % |

### Coupled transient simulation

The coordination run is not a transient wave simulation: each epoch is the steady state of its drive.
What section 19 asks about such runs is answered as follows.

- **Time-step compatibility:** the steady state of an epoch is right only when the epoch is long against
  the time the field needs to get there, the propagation delays and the ringing of the resonant ports.
  Both are checked (the ringing was not before this request, although the engine's header said so).
- **Coupling stability:** the network is solved monolithically in each epoch, so there is no iteration
  between subsystems to diverge; the loops that close over epochs (clock corrections, phase-stepping)
  are the ones whose stability is checked, by their roots.
- **Numerical energy drift:** quasi-static epochs store nothing, so each epoch's books close to rounding
  and the rectangle rule is exact for their constant powers; the run's books are summed epoch by epoch
  and compared with the injection.
- **Synchronization of subsystem solvers:** every subsystem advances on one epoch grid in a fixed order
  (actuators with their exact first-order lag, the field, sensors, messages received, laws, clock
  corrections applied together); latencies are rounded up to the grid and a message takes one epoch at
  least. The check reports how far each latency is from its stated value.
- **Propagation-delay accuracy:** within an epoch a delay appears only as the phase `-k r` of the steady
  state; the delays themselves are checked against the geometry, and their ratio to the epoch is part
  of the compatibility check.
- **Accumulated approximation error:** the actuators' lag is integrated exactly and the clocks are closed
  forms, so neither accumulates an error; what accumulates is the settling each change of the drive
  leaves out, reported as a share of the run.

### Frequency-domain network models

- **Linearity:** every port and coupling model is linear in the drive; a material port enters with its
  shunt in its actual state; no amplitude dependence is modelled (the membrane's voltage envelope is
  warned).
- **Stationarity:** each solve is the steady state at one frequency; within a run the medium is constant
  within an epoch and changes in steps between epochs; nodes that move change the next epoch's network.
- **Coupling:** reciprocal unless a coupling is one way (then the balance is not guaranteed and the far
  field is not compared); only the pairs that a coupling joins interact; the acoustic and mechanical
  networks are solved apart (no transduction).

## Independent checks against simpler models

| Check | Reference | Test |
|---|---|---|
| two monopoles | `W1 + W2 + 2 sqrt(W1 W2) sinc(kd) cos(dphi)`; the field by hand | `DistributedNetwork.TwoMonopolesRadiateTheClosedFormPowerAndField`, `DistributedIntegrity.TheNetworkSolveIsConditionedAndItsFarFieldIsItsRadiatedPower` |
| the far field of the solution | the radiated power, integrated over a sphere | the integrity check `independent-check`; `DistributedStudio.TheExampleIsAValidNetworkAndEveryEvaluationAnswers` |
| two scatterers | the symmetric Foldy solution | `DistributedNetwork.TwoIdenticalScatterersFollowTheSymmetricFoldySolution` |
| a matched monopole | the unitary limit `lambda^2 / (4 pi)` | `DistributedNetwork.AMatchedMonopoleAbsorbsTheUnitaryLimitLambdaSquaredOverFourPi` |
| a Helmholtz port | `R_v rho c / (R_v + R_rad)^2` at resonance; its decay `2 M / R` against `1 / (pi df)` of its swept resonance | `DistributedNetwork.AHelmholtzPortAbsorbsTheClosedFormShareAtItsResonance`, `DistributedIntegrity.AResonantPortRingsForTheReciprocalOfPiTimesItsBandwidth` |
| a duct | the duct-network solver of the acoustics domain | `DistributedNetwork.TheDuctCouplingMatchesTheDuctNetworkSolver` |
| two masses | Cramer's rule on the 2 x 2 system | `DistributedNetwork.MechanicalCouplingsFollowTheTwoMassClosedForm` |
| the whole network | the full-wave FDTD run: 4 % and 0.05 rad at the field points | `DistributedNetwork.TheFullWaveRunAgreesWithTheNetwork` |
| independent operation | `|sum A_i H_i|` at the target | `Can1.IndependentOperationIsItsClosedFormAndOptionsChangeTheStudy` |
| simpler network models | the errors of adding independent responses and of single scattering, reported with every solution | `DistributedNetwork.TheNetworkAnswersInterferencePathsAndInfluence` |

Convergence: the network and mechanical solves are direct (their residual and condition are reported,
not iterated); the full-wave reference runs at one resolution (no grid study: a stated limitation);
the optimizers run fixed budgets and report the iteration at which 95 % of the final value was reached.
Conservation: each solve's balance, the network ledger in the accounting framework, and the run's
books epoch by epoch.

## Found and fixed by this request

- The coordination engine's header said the epoch was checked against the propagation and settling
  times; only the delays were. The ringing of the resonant ports is now computed (`portDecayTimes`) and
  an epoch short against it is a warning of the run and a failed check.
- The run's energy statement left out the ducts' wall losses (the record did not keep them), so a run
  with ducts could never balance. The record keeps them and the statement books them.
- The network's warnings in each epoch (a coupling used outside its band, a one-way coupling, apertures
  too close) were dropped from the run. They are warnings of the run now, each once with its first time.
- A duration that is not a whole number of epochs lost its remainder silently; a policy whose period is
  not a whole number of epochs ran at another rate silently. Both are warned.
- No residual or condition of the linear solves was reported; both are, per solve and as the run's worst.
- The run record's document left out the radiated and absorbed energies; it holds them and the duct loss.
- A free-field coupling that declares waypoints (a path around an obstacle) is computed along the
  straight line: the model noted it on the coupling, but the delay and phase of the declared path were
  never compared. The propagation-delay check now fails such a coupling and gives the error of its delay
  (28 % for the path in `DistributedIntegrity.EachDelayIsItsPathOverTheSpeedOfSound`). This is stated,
  not changed: a path around an obstacle needs diffraction, which the free-field model does not have.
- The wave channel's header gave the interference as an rms amplitude in a formula written for a peak
  amplitude (`N0 = 2 (sigma^2 + a_i^2 / 2) / f_s`); the code and the physics document use the peak
  amplitude, and the header now says so.

## What the checks say about the examples

Run on the shipped examples at 1 kHz with 50 ms epochs over 3 s (CAN-1's own epoch is 50 ms):

| Check | cooperative-focusing | CAN-1 |
|---|---|---|
| time-step-compatibility | failed: the target's 50 Hz pilot policy runs once per epoch (20 Hz); delays (6 ms) and the Helmholtz port's decay (15 ms) are within a fifth of the epoch | failed: the membranes ring for 0.74 s with their shunts open (2 m / (c + R_rad S^2), m = 35 g, c = 0.05 N s/m), fifteen epochs; and the pilot's period |
| energy-drift | verified (4.5e-16) | verified (5.8e-16) |
| solver-synchronization | failed: a 2.3 ms radio latency is represented as one 50 ms epoch | the same |
| propagation-delay, linear-solve, independent-check | verified (far field within 0.1 %) | verified (far field within 0.14 %) |
| accumulated-error | verified (5 changes x 21 ms in 3 s) | failed (5 changes x 0.75 s in 3 s) |

So CAN-1's coordinated runs do not resolve its membranes' ringing: the steady state of an epoch that
follows a change of the drive is reached only some fifteen epochs later. Its results are unchanged by
this request (they are the record of the stage-7 study); its runs now say so in their warnings, and its
integrity report fails the two checks. A shunted membrane rings for less (its loss is counted from the
solved layer).

## Test coverage (section 20)

Added by this request: `tests/core/test_distributed_integrity.cpp` (`DistributedIntegrity.*`, 7 cases) and
`DistributedPanelTest.TheEditedNetworkIsKeptWithTheProjectFile`. Every other row existed (stages 1 to 7).

| Item | Test |
|---|---|
| Node identity and lifecycle | `DistributedArchitecture.AFourNodeNetworkIsDescribedAndKeptInTheProject`, `DistributedStudio.AnOperatorsModeChangeSilencesANodeFromItsTime`, `DistributedResilience.AShutdownIsDetectedIsolatedReconfiguredAroundAndRecovered` |
| Physical network construction | `DistributedArchitecture.ACouplingIsComputedByAPhysicalModelNeverByAFreeGain`, `DistributedNetwork.PortModelsAreValidatedAndKeptWithTheirInterface` |
| Information network construction | `DistributedControl.MessagesFollowTheProtocolOnADigitalChannel`, `DistributedArchitecture.PhysicalCouplingAndInformationExchangeAreSeparateRelations` |
| Separation of physical and informational relationships | `DistributedArchitecture.PhysicalCouplingAndInformationExchangeAreSeparateRelations`, `DistributedStudio.ViewsFilterThePhysicalAndTheInformationRelationApart`, `DistributedStudio.TheSceneKeepsPhysicalAndInformationDatasetsApart` |
| Coupling-model behaviour | `DistributedNetwork.*` (free field, duct, Helmholtz, impedance, mechanical), `DistributedArchitecture.TheCouplingCatalogueNamesWhatComputesEachModel` |
| Node state propagation | `DistributedNetwork.TheNetworkAnswersInterferencePathsAndInfluence` (a port's state through the network) |
| Local sensing | `DistributedControl.ASensorMeasuresThroughItsClockAndItsCharacteristics` |
| State estimation | `DistributedControl.TheLocalEstimateIsNotTheMeasurementAndItsErrorIsMeasured` |
| Local controller operation | `DistributedArchitecture.LocalControlDeclaresOnlyWhatTheNodeHas`, `DistributedControl.PhaseConjugationFocusesWithoutMessagesAndLosesWhatTheClocksPredict`, `DistributedControl.PoliciesDeclareTheirExecutableLawsAndALearnedOneHasNone` |
| Cooperative objectives | `DistributedControl.CentralPhaseSteppingMeasuresThroughTheOffsetsThatDefeatTheOpenLoopModel`, `DistributedControl.HierarchicalGroupsStepUnderTheirSupervisor`, `DistributedControl.TheHybridSupervisorOrdersAPilotWhenTheEnvironmentChanges` |
| Synchronization | `DistributedControl.SynchronizationConvergesWhereTheLoopAnalysisSaysItDoes`, `DistributedIntegrity.TheClockLoopIsCheckedWhereItsRootsSayItIsStable` |
| Communication latency | `DistributedControl.MessagesFollowTheProtocolOnADigitalChannel`, `DistributedIntegrity.TheClockLoopIsCheckedWhereItsRootsSayItIsStable` (latency on the epoch grid) |
| Message loss and stale information | `DistributedControl.MessagesFollowTheProtocolOnADigitalChannel`, `DistributedControl.AReliableMessageIsRepeatedAndTheDuplicateDropped`, `DistributedResilience.FaultsChangeTheRunAsTheirModelsSay` |
| Fault detection; recovery | `DistributedResilience.AShutdownIsDetectedIsolatedReconfiguredAroundAndRecovered` |
| Distributed optimization | `DistributedResilience.CentralizedDecentralizedAndIndependentOptimizationAreCompared` |
| Energy accounting | `DistributedResilience.TheNetworkLedgerBooksEveryTransferOnceAndBalances`, `DistributedIntegrity.TheRunsBooksCloseEpochByEpochWithDucts` |
| Model-fidelity reporting | `DistributedNetwork.TheNetworkStatesWhatItDoesNotComputeAndRefusesWhatItCannot`, `DistributedStudio.ANodeIsInspectedInTheContextOfTheNetwork`, `DistributedIntegrity.EveryModelHasACardWithEveryFieldAndTheServiceRunsTheChecks`, `DistributedIntegrity.ARunStatesWhatItsEpochsDoNotResolve` |
| Acoustic propagation between nodes | `DistributedNetwork.TwoMonopolesRadiateTheClosedFormPowerAndField`, `DistributedNetwork.AFreeFieldCouplingStatesItsDelayPhaseAttenuationAndBand`, `DistributedIntegrity.EachDelayIsItsPathOverTheSpeedOfSound` |
| Phase-sensitive interference | `DistributedNetwork.TwoMonopolesRadiateTheClosedFormPowerAndField` (`cos dphi`), `DistributedStudio.TwoEqualInPhaseInputsInterfereFullyOnTheirSymmetryPlane` |
| Coupled resonator behaviour | `DistributedNetwork.TwoIdenticalScatterersFollowTheSymmetricFoldySolution`, `DistributedNetwork.MechanicalCouplingsFollowTheTwoMassClosedForm`, `DistributedIntegrity.AResonantPortRingsForTheReciprocalOfPiTimesItsBandwidth` |
| Frequency-dependent coupling | `DistributedNetwork.AFreeFieldCouplingStatesItsDelayPhaseAttenuationAndBand` (phase `-k r`, band), `DistributedIntegrity.AResonantPortRingsForTheReciprocalOfPiTimesItsBandwidth` (a sweep through a resonance) |
| Material-state-dependent propagation | `DistributedMaterials.AMembraneShuntRetunesAnAcousticScatterer`, `DistributedMaterials.TheChainRunsFromTheCommandThroughTheMaterialToTheNetwork` |
| Conservation across connected nodes | `DistributedNetwork.TwoMonopolesRadiateTheClosedFormPowerAndField` (residual 1e-12), `DistributedResilience.TheNetworkLedgerBooksEveryTransferOnceAndBalances`, `DistributedIntegrity.TheRunsBooksCloseEpochByEpochWithDucts` |
| Isolated-node versus coupled-network comparisons | `DistributedResilience.EmergenceIsAssessedAgainstIsolatedNodesNotClaimed`, the independent-response error of every solution |
| Four-node CAN-1 construction; independent operation | `Can1.EveryExperimentIsCalculatedFromTheDistributedModels`, `Can1.IndependentOperationIsItsClosedFormAndOptionsChangeTheStudy` |
| Centralized and decentralized coordination; material-state cooperation; fault recovery; synchronization sensitivity; energy accounting | CAN-1's experiments B to F (`Can1.EveryExperimentIsCalculatedFromTheDistributedModels`), with the core tests above |
| Experimental Laboratory data association | `DistributedLaboratory.NodeClocksAreAlignedFromASharedEventAndTheRecordsStaySeparate`, `DistributedLaboratory.ChannelsFieldPointsAndTheValidationReport`, `DistributedLaboratory.ANodeParameterIsCalibratedIntoANewSystemRevisionAndValidated` |
| Automation and MCP operations | `DistributedStudio.TheServiceEditsUndoablyAndOperatesTheNetwork`, `python/tests/test_distributed_api.py` (4 cases); the MCP tool rows remain open (RES-DPS-037, -041) |
| Demo U execution | `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults/demo_u_cooperative_physical_network` |
| GUI: network creation, node editing, connection creation | `DistributedPanelTest.NodesAreAddedCoupledConnectedMovedAndUndone` |
| GUI: physical versus informational display | `DistributedPanelTest.TheMapDrawsCouplingsAndChannelsApartAndFiltersThem` |
| GUI: node inspection; local and global objectives | `DistributedPanelTest.ANodeIsInspectedInTheNetworksContext` (its objectives section), `DistributedPanelTest.StrategiesAnalysisAndTheVisualizationEngine` (objective performance) |
| GUI: simulation controls; fault injection | `DistributedPanelTest.TheNetworkIsOperatedWithItsTwoClocksApart` |
| GUI: network analysis; visualization synchronization | `DistributedPanelTest.StrategiesAnalysisAndTheVisualizationEngine`, `DistributedPanelTest.TheCan1StudyRunsInTheAnalysisSection`, `DistributedStudio.TheSessionKeepsItsStatesAndItsTwoClocksApart` |
| GUI: save and reload | `DistributedPanelTest.TheEditedNetworkIsKeptWithTheProjectFile` (added) |
| Regression | the t2 tier runs every affected core, GUI and demonstration group; no test was weakened or deleted. `Jobs.RunningJobIsCancelledPromptly` was investigated: its flakiness (a wait that returned before the listeners were told) was fixed by REQ-CHAT-20261128-003 (`c95753e5`), and it did not fail in this request's runs |

## Definition of done (section 23)

Criteria 1 to 15 are met by stages 1 to 7 (RES-DPS-001..041): the framework, physical coupling and
information modelled apart, identifiable nodes, physical interaction, sensing and estimation,
centralized against decentralized coordination, latency and synchronization with consequences,
material states in cooperation, faults recalculated, network energy accounting, optimization against
its baselines, the studio, CAN-1 reproducible, Demo U from CAN-1's results, and the automation
interface (its MCP tool rows open, RES-DPS-041). Criterion 16 (numerical and physical validation
documented) is this report. Criteria 17 to 20 are this request's t2 gate, records, status and commit.
Nothing is experimentally validated: CAN-1 has not been built and no measurement of a distributed
system exists.

## Limitations

- The coordination run is quasi-static: no transient of the field within an epoch. The integrity checks
  say when that is a poor approximation; they do not replace a transient simulation.
- The decay times leave out coupling dampers (they make the decay shorter, so the check errs on the safe
  side); a material port's shunt loss is counted from the solved layer (`Im k_layer / w`).
- The full-wave reference runs at one resolution; no grid convergence study.
- Mechanical energy is not part of a coordination run's books (the run drives acoustic actuators).
- The free-field coupling follows the straight line: declared waypoints are not modelled (the check says so).
