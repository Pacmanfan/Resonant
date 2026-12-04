# Programmable Structure Verification, Fidelity and Acceptance

**Status:** current (REQ-CHAT-20261128-142, stage 10 of Prompt 35). **Requirement:** RES-PGM-045, with the
requirements it verifies, RES-PGM-001..044 (`docs/requirements/programmable_structures.md`). **Decision:**
ADR-000258 (no architecture change in this stage).

This is the verification catalogue, the fidelity classification and the acceptance record of the
programmable structures milestone (programmable matter and reconfigurable wave structures). Every row
names the automated test that performs the check and the reference it is compared with: a closed form
computed in the test from the inputs, a tabulated value, an exact count, or a second formulation of the
same physics. Where a row checks behaviour (a refusal, an undo, a state kept) rather than a number, it
says so. Two runs of the same model are never called independent.

Tests are in `tests/core/` unless they name `ProgrammablePanelTest` or `DemoStudioTest` (GUI,
`tests/app/`) or a Python method (`python/tests/test_programmable_api.py`). "Added" marks the checks
this stage added (`tests/core/test_programmable_verification.cpp` and one GUI case); the others existed
from stages 1 to 9.

## 22.1 Geometry and configuration

| Item | Reference | Test |
|---|---|---|
| Configuration creation | the design's default state (joints at the end of their range nearest zero, connections and materials in their first state); one revision per accepted edit | `ProgrammableStructure.ADesignIsBuiltFromComponentsJointsConnectionsAndMechanisms`, `ProgrammableStructure.ConfigurationsAreSavedRestoredAndComparedByTheirPhysicalChanges` |
| Configuration serialization | the document round-trips exactly (equal JSON, equal design key); a newer schema is refused; versions 1 and 2 migrate | `ProgrammableStructure.TheDocumentRoundTripsAndANewerSchemaIsRefused`, `ProgrammableGeometry.AVersionOneDocumentIsMigratedToTheCurrentSchema`, `ProgrammableTransitions.AVersionTwoDocumentGainsJointFriction` |
| Configuration restoration | the restored state equals the saved one; a stale configuration cannot be restored | `ProgrammableStructure.ConfigurationsAreSavedRestoredAndComparedByTheirPhysicalChanges`, `ProgrammableStructure.ADesignEditMakesOldConfigurationsStaleInsteadOfRewritingThem` |
| Component identity preservation | the same id at another pose (moved by exactly the joint change, 0.08 m to 1e-15); retired ids never reused; a replaced component keeps its provenance | `ProgrammableStructure.ComponentIdentitySurvivesConfigurationChangesAndIdsAreNeverReused` |
| Geometry validity | GJK distances against closed forms (spheres, boxes, capsules, cylinders), box intersections against the separating-axis test, configuration validity | `ProgrammableGeometry.ConvexDistancesAgreeWithClosedForms`, `ProgrammableGeometry.BoxIntersectionsAgreeWithTheSeparatingAxisTest`, `ProgrammableGeometry.ImpossibleConfigurationsAreRefused` |
| Joint constraints | forward kinematics in closed form (1e-15); the four-bar against Freudenstein's equation; the slider-crank against its closed form; distance, angle, slider and contact constraints as stated | `ProgrammableStructure.ForwardKinematicsFollowsTheJointTree`, `ProgrammableGeometry.AFourBarLinkageClosesAsTheFreudensteinEquationPredicts`, `ProgrammableGeometry.ASliderCrankClosesOnItsClosedFormAndALoopOutsideItsLimitsIsReported`, `ProgrammableGeometry.DistanceAngleSliderAndContactConstraintsAreEvaluatedAsStated` |
| Configuration comparison | differences by category with the mechanism that causes each (the gate moved 0.1 m, the cover's chord 2 cm x sqrt 2); a change no mechanism causes is reported unexplained | `ProgrammableStructure.ConfigurationsAreSavedRestoredAndComparedByTheirPhysicalChanges`, `ProgrammableStructure.AChangeThatNoMechanismCausesIsReportedUnexplained`, `ProgrammablePanelTest.TheStructureItsConfigurationsAndTheirPhysicalDifferences` |
| Invalid configuration rejection | a joint beyond its limits, a missing coordinate, an unknown state, a stowed component without a mechanism, NaN; an interfering or broken configuration; the refused edit leaves the document byte-identical | `ProgrammableStructure.InvalidStatesAreRefused`, `ProgrammableStructure.EditsThatBreakTheDesignAreRefusedAndChangeNothing`, `ProgrammableGeometry.ImpossibleConfigurationsAreRefused` |

## 22.2 Connectivity and topology

| Item | Reference | Test |
|---|---|---|
| Connection creation | one design revision; a switchable connection starts in its first state (added) | `ProgrammableVerification.AConnectionAddedAndRemovedChangesTheGraphAndTheConfigurationsThatNamedIt` |
| Connection removal | the edge leaves every state, the id is retired, the configuration that named it is stale with the reason and is not rewritten, and cannot be restored (added); removing what is in use is refused naming its users | the test above; `ProgrammableStructure.EditsThatBreakTheDesignAreRefusedAndChangeNothing` |
| Switchable connection states | the graph follows the states: 3 edges and 3 components open, 5 edges and 2 components engaged | `ProgrammableGeometry.TheConnectivityGraphFollowsTheConnectionStates` |
| Connectivity graph correctness | exact counts of nodes, edges, loops (cycle rank), bridges, degrees, shortest chains, edge-disjoint paths (Menger) | `ProgrammableGeometry.TheConnectivityGraphFollowsTheConnectionStates` |
| Connected-component analysis | the components and the parts detached from the ground in each state; the bonded groups that move as one body | the test above; `ProgrammableVerification.AConnectionAddedAndRemovedChangesTheGraphAndTheConfigurationsThatNamedIt` |
| Topology changes | activated edges, newly attached parts, components before and after | both tests above |
| Algebraic connectivity | the path graph's closed form `2 (1 - cos(pi / n))` for n = 5 and (added) n = 4, independent of the springs' stiffness | `ProgrammableGeometry.AlgebraicConnectivityOfAChainIsThePathGraphsClosedForm`, `ProgrammableVerification.AConnectionAddedAndRemovedChangesTheGraphAndTheConfigurationsThatNamedIt` |
| Mechanical interpretation of connection states | each engagement's element (none, unilateral constraint or spring, spring-damper, rigid constraint, actuator force); switching: momentum kept, the plastic-impact loss `mu v^2 / 2`, released and supplied spring energy `k x^2 / 2`; a resonator pair's modes `sqrt(k / m)` and `sqrt((k + 2 k_c) / m)` per state | `ProgrammableGeometry.EachConnectionStateHasItsMechanicalElement`, `ProgrammableGeometry.SwitchingAConnectionConservesMomentumAndAccountsForEnergy`, `ProgrammableGeometry.AResonatorNetworkChangesWithItsConnections` |

## 22.3 Reconfiguration mechanics

| Item | Reference | Test |
|---|---|---|
| Joint movement | the trapezoid's midpoint position and speed (1e-12); the four-bar's path stays on its branch | `ProgrammableTransitions.APlanIsTimedFromTheActuatorsLimitsAndSequencesItsSwitches`, `ProgrammableGeometry.AFourBarPathFollowsItsBranchAndCannotJumpToTheOther` |
| Actuator travel | the stroke, speed and acceleration of the stated limits; a triangle `2 sqrt(d / a)` for a short stroke | `ProgrammableTransitions.APlanIsTimedFromTheActuatorsLimitsAndSequencesItsSwitches` |
| Actuator limits | a model without a stated limit is refused; peak force `m a + F_c` = 3 N; `2 (g + a)` lifting; `m g L + I alpha` for a rotary drive; a 20 N drive cannot lift 2 kg at 1 m/s^2 (needs 21.6 N) | `ProgrammableTransitions.AnActuatorStatesItsLimitsOrIsRefused`, `ProgrammableTransitions.TheForcesAndWorkOfAHorizontalMoveFollowFrictionAndInertia`, `ProgrammableTransitions.LiftingWorksAgainstGravityAndAWeakActuatorCannotReachTheTarget`, `ProgrammableTransitions.ARotaryDriveLiftsAnArmByItsPotentialEnergy` |
| Transition feasibility | limits, strained latches, the followed path's interference, settling | `ProgrammableTransitions.ALatchedPairCannotBeMovedAndASettledLatchEngagesWithoutImpact`, `ProgrammableTransitions.LiftingWorksAgainstGravityAndAWeakActuatorCannotReachTheTarget` |
| Collision detection | the path checked between its samples by conservative advancement (a tunnelling motion is caught) | `ProgrammableGeometry.APathIsCheckedBetweenItsSamplesNotOnlyAtThem`, `ProgrammablePlanning.AnUnreachableTargetIsReachedThroughCheckedIntermediateConfigurations` |
| Transition timing | `d / v + v / a` = 0.7 s plus the switch times = 0.8 s; a lagging actuator settles several time constants later | `ProgrammableTransitions.APlanIsTimedFromTheActuatorsLimitsAndSequencesItsSwitches`, `ProgrammableTransitions.ALaggingActuatorDelaysTheEngagementUntilItSettles` |
| Transition energy | friction `F_c d`; motoring and braking work; `m g h`; the four-bar's potential change computed from the angles; the balance's residual below 1e-3 of the work | `ProgrammableTransitions.TheForcesAndWorkOfAHorizontalMoveFollowFrictionAndInertia`, `ProgrammableTransitions.AFourBarTransitionClosesItsEnergyBalance` |
| Invalid intermediate states | a path through an obstacle refused, the sequence through checked intermediates found; a four-bar cannot jump branches | `ProgrammablePlanning.AnUnreachableTargetIsReachedThroughCheckedIntermediateConfigurations`, `ProgrammableGeometry.AFourBarPathFollowsItsBranchAndCannotJumpToTheOther` |

## 22.4 Structural physics

One cantilever (1 m, 20 mm square steel section, twenty consistent-mass Euler-Bernoulli elements) in
five configurations of switchable connections (added). Cubic Hermite elements are exact at the nodes
for point loads, so the static checks hold to 1e-8; the frequency equations are solved in the test by
bisection and the tabulated roots (1.8751040687, 4.7300407449) check the bisection.

| Item | Reference | Test |
|---|---|---|
| Static response in multiple configurations | cantilever `P L^3 / (3 E I)`; tip spring `P / (k + 3 E I / L^3)`; held at both ends, mid-span load `P L^3 / (192 E I)` (added); a pin-jointed truss `P L / (2 E A sin^2 t)`; the portal's brace force `P sqrt 2` and equilibrium | `ProgrammableVerification.ACantileverFollowsTheEulerBernoulliClosedFormsInEveryConfiguration`, `FrameReleases.APinJointedTrussCarriesAxialForcesOnly`, `ProgrammableMechanics.TheBraceChangesTheLoadPathAndTheComparisonSaysWhy` |
| Modal response | the first roots of `1 + cos cosh = 0` (cantilever), `cos cosh = 1` (both ends clamped), the tip-mass and tip-spring equations, to 1e-5 (added); the tip-mass Rayleigh estimate; the closed plate of PWS-1 `(pi / 2 L^2) sqrt(E I / (rho A))` | `ProgrammableVerification.ItsModesAndForcedResponseFollowTheFrequencyEquationsOfEachConfiguration`, `FrameReleases.ATipSpringAndATipMassAreDiscreteElementsOfTheFrame`, `Pws1.TheStudyComputesWhatEachConfigurationDoesAndWhetherItCanBeReached` |
| Forced response | the exact tip receptance `L^3 / (E I lambda^3) (sin cosh - cos sinh) / (1 + cos cosh)` below and above the first mode, and with the weight's `-M w^2`, to 1e-4 (added); the static limit at low frequency | `ProgrammableVerification.ItsModesAndForcedResponseFollowTheFrequencyEquationsOfEachConfiguration`, `ProgrammableMechanics.TheForcedResponseTendsToTheStaticOneAtLowFrequency` |
| Configuration-dependent stiffness | `3 E I / L^3` against `k + 3 E I / L^3` (added); the brace's tenfold sway stiffness; an aluminium brace between 70/200 and 1 of the steel one | `ProgrammableVerification.ACantileverFollowsTheEulerBernoulliClosedFormsInEveryConfiguration`, `ProgrammableMechanics.TheBraceChangesTheLoadPathAndTheComparisonSaysWhy`, `ProgrammableMechanics.AMaterialStateChangesTheStiffnessNotTheGeometry` |
| Configuration-dependent mass | `rho A L` and `rho A L + M` with the weight hooked on, the static stiffness unchanged (added); the lighter material state | `ProgrammableVerification.ACantileverFollowsTheEulerBernoulliClosedFormsInEveryConfiguration`, `ProgrammableMechanics.AMaterialStateChangesTheStiffnessNotTheGeometry` |
| Stress and strain | the root stress `P L c / I`, `(P - k d) L c / I` with the spring, `P L c / (8 I)` held at both ends; the strain energy `P^2 L^3 / (6 E I)` and `P d / 2` (added); the truss's axial stress; the brace over its allowable stress | `ProgrammableVerification.ACantileverFollowsTheEulerBernoulliClosedFormsInEveryConfiguration`, `FrameReleases.APinJointedTrussCarriesAxialForcesOnly`, `ProgrammableMechanics.TheBraceChangesTheLoadPathAndTheComparisonSaysWhy` |
| Boundary-condition changes | an elastomer root mount `P / k_t + P L^2 / k_r + P L^3 / (3 E I)` against the clamp, the reactions `P` and `P L` clamped, `P / 2` each held at both ends (added); Euler loads of the column `pi^2 E I / (4 L^2)`, `pi^2 E I / L^2`, `4 pi^2 E I / L^2`; the folded portal between the sway bounds; a frame without supports refused | `ProgrammableVerification.ACantileverFollowsTheEulerBernoulliClosedFormsInEveryConfiguration`, `FrameReleases.ColumnsBuckleAtTheEulerLoads`, `ProgrammableMechanics.ColumnBucklingOfTheFrameDependsOnTheConfiguration`, `ProgrammableMechanics.AStructureThatCannotCarryTheLoadIsReportedAndContactIsNotLinear` |

## 22.5 Wave physics

All wave results are the plane-wave network of one configuration in the frequency domain
(`acoustics/DuctNetwork`).

| Item | Reference | Test |
|---|---|---|
| Transmission changes | a gate retracted: three equal channels at a junction, `T = 4/9` to each branch; shut: `T = 4 cot^2(k l) / (1 + 4 cot^2(k l))` to the through branch, zero to the side, to 1e-9, lossless (added); a step's and a junction's closed-form split; the shunt formula of a Helmholtz resonator | `ProgrammableVerification.AGateThatShutsABranchTurnsItIntoAQuarterWaveStub`, `DuctNetwork.AnAnechoicDuctTransmitsEverythingAndAStepReflectsItsShare`, `DuctNetwork.AJunctionSplitsThePowerBetweenItsBranches`, `DuctNetwork.HelmholtzResonatorsAgreeWithTheShuntFormulaAndTheIndependentCellModel` |
| Reflection changes | `R = 1/9` retracted, `1 / (1 + 4 cot^2)` shut (added); the area step `((S1 - S2) / (S1 + S2))^2` | the tests above |
| Frequency-response changes | the closed forms at five frequencies from 0.35 to 2 times the quarter-wave frequency (added); the routing router's band transmission per configuration | `ProgrammableVerification.AGateThatShutsABranchTurnsItIntoAQuarterWaveStub`, `ProgrammableWaves.TheGatesRouteTheSoundAndTheCoversSwitchTheResonators` |
| Configuration-dependent resonance | the shut stub's quarter-wave stop `c / (4 l)` (T below 1e-12) and its transparent half wave (added); a closed side branch's quarter wave; a telescoping neck's stop at the lumped Helmholtz frequency of the joint-driven neck, to 0.2 % | `ProgrammableVerification.AGateThatShutsABranchTurnsItIntoAQuarterWaveStub`, `DuctNetwork.AClosedSideBranchStopsItsQuarterWaveFrequency`, `ProgrammableWaves.ATelescopingNeckRetunesTheResonatorItsJointDrives` |
| Waveguide routing | the dominant port per configuration; a closed gate passes nothing (below 1e-12); the equal split of an open T (added) | `ProgrammableWaves.TheGatesRouteTheSoundAndTheCoversSwitchTheResonators`, `ProgrammableVerification.AGateThatShutsABranchTurnsItIntoAQuarterWaveStub`, `Pws1.TheStudyComputesWhatEachConfigurationDoesAndWhetherItCanBeReached` |
| Metamaterial dispersion | the Bloch dispersion of a resonator cell (infinite periodic approximation, labelled) against the finite structure's stop band; no gap with the covers closed | `ProgrammableWaves.TheCellsDispersionPredictsTheFiniteStructuresStopBand`, `DuctNetwork.HelmholtzResonatorsAgreeWithTheShuntFormulaAndTheIndependentCellModel` |
| Energy conservation | reflected + transmitted + absorbed = incident, residual below 1e-10; absorption never negative; zero without losses (added) | `ProgrammableWaves.TheGatesRouteTheSoundAndTheCoversSwitchTheResonators`, `ProgrammableVerification.AGateThatShutsABranchTurnsItIntoAQuarterWaveStub`, `ProgrammableEnergy.AnOperatingLedgerAccountsForEveryWattOfTheWaveguide`, `DuctNetwork.AperturesWallLossesAndOpenEndsAreAccounted` |
| Limits of the model | the square channel's cut-off `c / (2 W)` stated; unmapped ports refused; a lossless duct of an exact number of half wavelengths refused with the reason (its two-port is singular there: the verification's frequencies avoid them) | `ProgrammableWaves.ThePlaneWaveModelStatesItsLimitsAndRefusesWhatItCannotMap`, `DuctNetwork.ThePlaneWaveModelStatesItsCutOffAndTheFieldAlongADuct` |

## 22.6 Control and actuation

| Item | Reference | Test |
|---|---|---|
| Configuration selection | the supervisor switches to the resonators' configuration after the latency; the optimizer chooses the redirect configuration and the gate positions | `ProgrammablePlanning.TheSupervisorSelectsAConfigurationFromTheMeasuredFrequency`, `ProgrammablePlanning.TheOptimizerChoosesConfigurationsOnTheirComputedResponses` |
| Transition planning | releases before and engagements after the motion; the cheapest feasible chain through intermediate configurations | `ProgrammableTransitions.APlanIsTimedFromTheActuatorsLimitsAndSequencesItsSwitches`, `ProgrammablePlanning.AnUnreachableTargetIsReachedThroughCheckedIntermediateConfigurations` |
| Actuator command generation | the trapezoidal and triangular profiles from the limits; the command model (range, rate limit) | `ProgrammableTransitions.AnActuatorStatesItsLimitsOrIsRefused`, `ProgrammableTransitions.APlanIsTimedFromTheActuatorsLimitsAndSequencesItsSwitches` |
| Constraint enforcement | joint limits, actuator force limits, strained latches, minimum dwell, energy budget, the safety monitor's hold | `ProgrammableStructure.InvalidStatesAreRefused`, `ProgrammableTransitions.ALatchedPairCannotBeMovedAndASettledLatchEngagesWithoutImpact`, `ProgrammableTransitions.TheSchedulerFiresOnSignalsCommandsAndTimeWithinItsLimits`, `ProgrammablePlanning.TheSupervisorSelectsAConfigurationFromTheMeasuredFrequency` |
| Sensor feedback | a measured frequency with its uncertainty and latency; a vague estimate weakens the robust gain and stops the switch; signal triggers with hold times | `ProgrammablePlanning.TheSupervisorSelectsAConfigurationFromTheMeasuredFrequency`, `ProgrammableTransitions.TheSchedulerFiresOnSignalsCommandsAndTimeWithinItsLimits` |
| Transition completion | completion at the end of the motion (within 3 time steps) or after the lagging drive settles; the structure at the target with a dynamic record (added: the record kept with the project) | `ProgrammableTransitions.TheForcesAndWorkOfAHorizontalMoveFollowFrictionAndInertia`, `ProgrammableTransitions.ALaggingActuatorDelaysTheEngagementUntilItSettles`, `ProgrammableVerification.AFailedTransitionChangesNothingAndACompletedOneIsKeptWithTheProject` |
| Failed transition handling | a drive below `m a + F_c` = 3 N: infeasible with the reason, refused when performed, the structure's document unchanged (added); a refused transition is never started by the scheduler and recorded once; the same result cannot be performed twice | `ProgrammableVerification.AFailedTransitionChangesNothingAndACompletedOneIsKeptWithTheProject`, `ProgrammableTransitions.TheSchedulerFiresOnSignalsCommandsAndTimeWithinItsLimits`, `ProgrammableTransitions.ALatchedPairCannotBeMovedAndASettledLatchEngagesWithoutImpact` |
| Safe fallback behavior | a fault sends the structure to its fallback configuration and holds every other rule; the gain schedule's passive fallback keeps both configurations stable | `ProgrammableTransitions.TheSchedulerFiresOnSignalsCommandsAndTimeWithinItsLimits`, `ProgrammablePlanning.TheSupervisorSelectsAConfigurationFromTheMeasuredFrequency`, `ProgrammablePlanning.AControllerStableInOneConfigurationIsUnstableInAnotherAndTheScheduleFallsBack` |

A failure in the middle of a motion (a drive that stalls part-way) is not modelled: feasibility is decided
before the motion starts, from the whole commanded motion.

## 22.7 Energy accounting

| Item | Reference | Test |
|---|---|---|
| Actuator energy | electrical input `motoring / eta + P_h T`; the drive's and switches' stated energies (3 x 0.1 J; 2 (f d / eta + P_h T) + 0.3 J) | `ProgrammableTransitions.TheForcesAndWorkOfAHorizontalMoveFollowFrictionAndInertia`, `ProgrammableLaboratory.ThePredictionsAreTheStructuresModelsAgainstClosedForms` |
| Mechanical work | net work `F_c d` = 0.1 J, motoring 0.12 J, braking 0.02 J; `m g h`; `m g L` | `ProgrammableTransitions.TheForcesAndWorkOfAHorizontalMoveFollowFrictionAndInertia`, `ProgrammableTransitions.LiftingWorksAgainstGravityAndAWeakActuatorCannotReachTheTarget`, `ProgrammableTransitions.ARotaryDriveLiftsAnArmByItsPotentialEnergy` |
| Dissipation | friction, drive losses `input - recovered - work`, impact losses, the resonators' viscous loss in the operating ledger | `ProgrammableTransitions.TheForcesAndWorkOfAHorizontalMoveFollowFrictionAndInertia`, `ProgrammableEnergy.ATransitionLedgerBalancesInTheAccountingFramework`, `ProgrammableEnergy.AnOperatingLedgerAccountsForEveryWattOfTheWaveguide` |
| Stored energy changes | potential energy of the four-bar computed from the angles; nothing stored by a horizontal move | `ProgrammableTransitions.AFourBarTransitionClosesItsEnergyBalance`, `ProgrammableEnergy.ATransitionLedgerBalancesInTheAccountingFramework` |
| Recovered energy | half the braking work returned (`0.5 x 0.02 J`) | `ProgrammableTransitions.TheForcesAndWorkOfAHorizontalMoveFollowFrictionAndInertia` |
| Net useful energy | a reconfigurable harvester's useful output in steady state (the force supplies what the dampers absorb), the holding cost, break-even dwell | `ProgrammableEnergy.AReconfigurableHarvesterIsJudgedOnItsNetUsefulEnergy`, `ProgrammableEnergy.KeepingAConfigurationCostsWhatItsDrivesAndSwitchesDraw` |
| Conservation residual | the work balance below 1e-3 of the work; the ledger's first law in the accounting framework | `ProgrammableTransitions.TheForcesAndWorkOfAHorizontalMoveFollowFrictionAndInertia`, `ProgrammableEnergy.ATransitionLedgerBalancesInTheAccountingFramework` |

## 22.8 GUI and automation

| Item | Check | Test |
|---|---|---|
| Structure creation | through the service: a structure stored from its document as one undoable step, a broken one refused and nothing stored (added); through Python and MCP: `set_programmable_structure` | `ProgrammableVerification.TheServiceCreatesAndDeletesAStructureThroughTheCoresChecksAsUndoableSteps`, `test_mcp_offers_programmable_structures`. The panel itself creates no new structure (see the limitations) |
| Configuration editing | save a configuration with its intent, an id in use refused; restore and undo | `ProgrammablePanelTest.TheDesignAndItsConfigurationsAreEditedThroughTheCoresChecks`, `ProgrammablePanelTest.TheStructureItsConfigurationsAndTheirPhysicalDifferences` |
| Joint editing | a joint's friction edited as one undoable step; inverted limits refused by the core | `ProgrammablePanelTest.TheDesignAndItsConfigurationsAreEditedThroughTheCoresChecks` |
| Transition execution | simulated, played back on its samples, performed only when feasible and from the state the structure is in | `ProgrammablePanelTest.ATransitionIsSimulatedPlayedBackAndPerformedOnlyWhenFeasible`, `ProgrammableServices.ATransitionMovesTheStructureOnlyWhenItIsFeasible` |
| Wave analysis | the configurations' responses drawn from their numbers, one curve each | `ProgrammablePanelTest.TheWaveResponsesAreDrawnFromTheirNumbers` |
| Configuration comparison | the physical differences with their mechanisms | `ProgrammablePanelTest.TheStructureItsConfigurationsAndTheirPhysicalDifferences` |
| Project persistence | the state, a saved configuration and the dynamic transition record equal after saving and reopening the project file (added); the project extension round-trips | `ProgrammablePanelTest.TheStateConfigurationsAndTransitionHistoryAreKeptWithTheProjectFile`, `ProgrammableStructure.TheProjectKeepsItsStructuresThroughSaveAndLoad`, `ProgrammableVerification.AFailedTransitionChangesNothingAndACompletedOneIsKeptWithTheProject` |
| Automation and MCP workflows | the catalog, evaluations that change nothing, undoable state changes, refusals, the MCP tools and their permission levels | `ProgrammableServices.*` (4 cases), `test_the_catalog_and_evaluations_that_change_nothing`, `test_a_restore_is_undoable_and_a_transition_moves_only_when_feasible`, `test_the_core_refuses_what_it_must`, `test_mcp_offers_programmable_structures` |
| Export | STEP with the components named per configuration, closed faceted solids with their volumes (2 %), what the format loses; from the panel | `ProgrammableMechanics.AConfigurationIsExportedWithItsComponentsAndWhatTheFormatLoses`, `ProgrammablePanelTest.TheWaveResponsesAreDrawnFromTheirNumbers` |
| Demo Q execution from a clean state | the demonstration runs from a new application state with real results | `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults` (Demo Q) |

## 23. Fidelity classes

The service's catalog (`GetProgrammableCatalog`, `programmableCatalog()`) lists every capability's
classes and model under `fidelityClasses`, the vocabulary under `fidelityVocabulary`, and the classes
no capability claims under `notClaimed`; `ProgrammableVerification.EveryCapabilityStatesItsFidelityClassAndWhatItDoesNotClaim`
checks that every class is either claimed or disclaimed and that the classes agree with what the
models report.

| Capability | Class | What it is, and what it is not |
|---|---|---|
| Configurations, kinematics, constraints, interference | geometric configuration only | the joint tree's poses, closed loops by Gauss-Newton, exact convex distances; no forces |
| A state set or restored by the designer | geometric configuration only | recorded as idealized: no path, force or energy is claimed |
| Switching a connection | graph-level connection change; idealized switch | the graph's edge, the mechanical element of the state and the switch's stored energy, impulse and plastic-impact loss; the mechanism's stated switch time and energy. The contact itself (its forces in time) is not modelled. PWS-1's resonator covers are such switches (Demo Q captions them as idealized) |
| A manual motion | kinematic transition | the path only; no force, work or energy |
| An actuated motion | dynamic mechanical transition | rigid-body Lagrange dynamics along the commanded motion within the actuators' limits, with gravity, friction, damping and springs; the mount transient of a compliant base as a staged one-way approximation. Flexible members, contact forces and the wave field during the motion are not simulated: it is not a fully simulated transition |
| Structural response of a configuration | finite-structure model | linear Euler-Bernoulli frame of one configuration: static, modal, forced, buckling |
| Wave response of a configuration | static wave analysis; configuration-dependent wave analysis; finite-structure model | the plane-wave network of one configuration in the frequency domain below the channels' cut-off. Two configurations are two static solutions: no time-dependent wave field during a reconfiguration is computed |
| Reconfigurable cell | explicit unit-cell model | the Bloch dispersion of one resonator cell (an infinite periodic approximation, labelled), checked against the finite structure |
| Laboratory comparison | the wave and transition models' classes | predictions compared with a measurement recorded in the same state; synthetic data stay labelled synthetic |
| Not claimed by any capability | quasi-static reconfiguration; fully simulated transition; time-dependent wave analysis; homogenized material model; experimentally calibrated; independently validated | there is no quasi-static transition model, no simulation of the elastic structure or wave field during a motion, no homogenized material of a reconfigurable lattice, and no measurement of a built structure. The checks of this catalogue are verifications against closed forms, not validation against experiments |

## 25. Documentation

| Asked for | Where |
|---|---|
| Programmable structure architecture | `docs/architecture/PROGRAMMABLE_STRUCTURES_ARCHITECTURE.md` |
| Configuration data model | `CONFIGURATION_MODEL.md` |
| Joint and connection model | `JOINTS_AND_CONNECTIONS.md` |
| Reconfiguration mechanics; actuator model | `RECONFIGURATION_MECHANICS.md` (its "Actuators" section) |
| Transition energy accounting | `RECONFIGURATION_ENERGY.md` |
| Reconfigurable metamaterials; programmable waveguides | `PROGRAMMABLE_WAVEGUIDES.md` (its "Unit cells" section); material states in `RECONFIGURABLE_STRUCTURES.md` |
| Manufacturing and assembly | `RECONFIGURABLE_STRUCTURES.md` ("Manufacturing", "Export") |
| Fidelity and limitations | this document (section 23) and the "Limitations" section of each document |
| PWS-1 reference study; Demo Q | `PWS_1_REFERENCE_STUDY.md`; `docs/demos/DEMO_CATALOG.md` (generated) |
| Feature coverage reports | `docs/demos/DEMONSTRATION_COVERAGE.md` and `docs/help/DOCUMENTATION_COVERAGE.md` (generated; programmable structures are listed with Demo Q) |
| Workspace and automation | `WORKSPACE_AND_AUTOMATION.md` |
| Implementation status; roadmap | `IMPLEMENTATION_STATUS.md` (milestone 35); `docs/architecture/roadmap.md` (M35 with its deferred capabilities) |

## 27. Completion criteria

| # | Criterion | Status | Where |
|---|---|---|---|
| 1 | A reusable programmable structure data model | met | `src/core/programmable`, RES-PGM-002..008 |
| 2 | Configuration states created and saved | met | RES-PGM-005, 22.1 |
| 3 | Component identity survives configuration changes | met | RES-PGM-003, 22.1 |
| 4 | Supported joints and connections modeled | met | fixed, revolute, prismatic joints; five engagements; contact and controlled connections are not linear elements of the frame model and are refused there |
| 5 | Configuration validity checked | met | RES-PGM-011, 22.1 |
| 6 | Switchable connectivity operational | met | RES-PGM-013, -014, 22.2 |
| 7 | Supported actuators change physical configurations | met | linear, rotary and switch actuators; `performTransition` only when feasible (RES-PGM-015..018) |
| 8 | Transition feasibility evaluated | met | 22.3 |
| 9 | Transition energy calculated where modeled | met | dynamic transitions; manual (kinematic) motions claim none (RES-PGM-017, -035) |
| 10 | Multiple configurations simulated independently | met | each configuration's frame model and wave network assembled on its own (RES-PGM-021, -028) |
| 11 | Configuration-dependent structural response | met | 22.4 |
| 12 | Configuration-dependent wave response | met | 22.5 (frequency domain) |
| 13 | Reconfigurable metamaterial behaviour where supported | met for resonator cells | the explicit cell's Bloch dispersion; no homogenized material model |
| 14 | A configuration comparison workflow | met | core, service, panel (22.1, 22.8) |
| 15 | Reconfiguration controlled through the existing control architecture | met | scheduler and supervisor with the control module's safety states; gain scheduling (RES-PGM-020, -033, -034) |
| 16 | Optimization evaluates configuration choices | met | the `programmable` adapter (RES-PGM-031) |
| 17 | Energy accounting includes reconfiguration costs | met | RES-PGM-035..037, 22.7 |
| 18 | Manufacturing constraints integrated | met | RES-PGM-025, -026; service life not assessed (stated) |
| 19 | Persistence preserves configuration and transition history | met | 22.8 (checked through the project file in this stage) |
| 20 | Visualization displays actual configuration and simulation data | met | RES-PGM-038 datasets, the scene display |
| 21 | PWS-1 reproducible | met | `Pws1.TheStudyComputesWhatEachConfigurationDoesAndWhetherItCanBeReached` (two runs equal) |
| 22 | Demo Q executes from a clean state | met | `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults` |
| 23 | Core, GUI, CMake build, CTest and audits pass | met in the t2 run of this stage for core, GUI and audits (`evidence/`); the CMake build and CTest run in the t3 tier and the periodic master check (ADR-000277), not in this stage's t2 | `tests/core/CMakeLists.txt` and `core_tests.pro` both collect the new test file |
| 24 | The formal t2 completion gate passes | this stage's gate record | `evidence/gates/` |
| 25 | ADR, WORK, VER and documentation | met | ADR-000258; the WORK and VER records of stages 1 to 10; this document |
| 26 | Committed and pushed | by this stage's commit | |

## Limitations and deferred capabilities

Deferred, and listed in the roadmap (M35): a time-dependent wave field during a reconfiguration; a
fully simulated transition (flexible members, contact forces, the structure's vibration during the
motion, a drive that stalls part-way); contact and controlled connections as nonlinear elements of the
structural model; a quasi-static reconfiguration model; homogenized effective materials of
reconfigurable lattices; experimental calibration and validation against a built structure; creating a
new structure in the Programmable Structures panel (structures come from project files, the service,
Python and MCP; the panel edits them); service life and wear in the manufacturing report.
