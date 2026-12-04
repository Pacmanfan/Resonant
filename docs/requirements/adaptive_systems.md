# Adaptive Resonant Systems: Nonlinear Dynamics, Resonance Tracking, Feedback Control and Adaptive Energy Capture

**Owner of:** `RES-ADS-001..036`
**Source:** REQ-CHAT-20261128-123 (Prompt 34, "Adaptive Resonant Systems"); its parts REQ-CHAT-20261128-124..132 extend this document; REQ-CHAT-20261128-053 (Demonstration N, the Resonant Pendulum) adds RES-ADS-033..036
**Refines:** `resonance.md` RES-RSN-004 (lumped networks), RES-RSN-010 (Duffing and Mathieu interfaces); `accounting.md` (energy ledgers of lumped networks)
**Decisions:** ADR-000244, ADR-000300 (Demonstration N)
**Documents:** `docs/architecture/ADAPTIVE_SYSTEMS_ARCHITECTURE.md` (audit, capability matrix, architecture), `docs/physics/NONLINEAR_DYNAMICS.md`, `docs/physics/NONLINEAR_RESONANCE.md`, `docs/physics/NONLINEAR_COUPLED_RESONATORS.md`, `docs/physics/RESONANCE_TRACKING.md`, `docs/physics/FEEDBACK_CONTROL.md`, `docs/physics/ADAPTIVE_SYSTEMS.md`, `docs/physics/ADAPTIVE_ENERGY_HARVESTING.md`, `docs/optimization/ADAPTIVE_SYSTEM_OPTIMIZATION.md`, `docs/physics/ADAPTIVE_SYSTEM_VIEWS.md`, `docs/physics/ARS_1_REFERENCE_STUDY.md`, `docs/demos/RESONANT_PENDULUM_DEMO.md`
**Status:** normative; implementation status in `IMPLEMENTATION_STATUS.md`.

### RES-ADS-001 — Audit and reuse

The milestone starts from an audit of what the application computes, made by
reading the sources and their tests: time integration, nonlinear models,
state-space representations, parameter sweeps, eigenvalue analysis, signal
filtering, feedback primitives, sensitivity and uncertainty. The capability
matrix (implemented and reusable, implemented but extended, missing and
required, deferred) is kept in `docs/architecture/ADAPTIVE_SYSTEMS_ARCHITECTURE.md`.
Existing functionality is extended, not duplicated: nonlinear networks are the
lumped networks of RES-RSN-004 with nonlinear elements added.
*Verification:* `tools/check_layering.py` (the dynamics module includes no physics domain; oscillators include no domain), `NonlinearNetwork.WithoutNonlinearElementsItIsTheLinearNetwork`.

### RES-ADS-002 — One state-evolution model

A dynamic system is described as dx/dt = f(x, u, p, t), y = g(x, u, p, t)
with named variables that carry a unit and a role: physical state, model
parameter, external excitation, control input, measured output, derived
observable. A model whose variable has a unit that does not parse into SI
dimensions, a duplicate name or no derivative is refused. Second-order
systems M q'' + C q' + K q + f_nl(q, q') = F(t) are expressed in this form by
the lumped networks.
*Verification:* `Dynamics.AStateModelDeclaresItsVariablesWithUnitsAndRoles`, `NonlinearNetwork.TheNetworkIsAStateModelWithItsInputsAndOutputs`.

### RES-ADS-003 — Time integration, diagnostics and convergence

Two integration methods, chosen for the equations at hand: the classical
fourth-order Runge-Kutta method with a fixed step (energies integrated with
the same stages), and the Dormand-Prince 5(4) embedded pair with error
control for transients whose time scales change. Each run reports its
method, step sizes (smallest, largest), tolerances, accepted and rejected
steps, restarts at discontinuities, failures, warnings (a step collapsing
towards the minimum is reported as stiffness, not hidden) and run time. A
step-convergence study repeats a run at halved steps and reports each
quantity's observed order and estimated error; a quantity that still changes
with the step is reported as not converged. Implicit, Newmark, generalized-α
and symplectic methods are not implemented and are stated as such.
*Verification:* `Dynamics.RungeKuttaConvergesWithItsFourthOrder`, `Dynamics.TheAdaptivePairMeetsItsToleranceAndReportsItsSteps`, `Dynamics.AStepConvergenceStudyReportsOrderAndError`, `Dynamics.AStiffSystemIsReportedNotIntegratedSilently`.

### RES-ADS-004 — Nonlinear model components

Nonlinear behaviour is built from reusable elements attached to a coordinate
or between two coordinates of a lumped network: polynomial stiffness
(linear - which may be negative, giving two wells - quadratic, cubic, quintic), a pendulum's gravity torque, piecewise stiffness
with a gap (a dead zone followed by a stop), a saturating spring, quadratic
drag, amplitude-dependent damping and regularized Coulomb friction. Each
component states its mathematical definition, its parameters with units, its
stored energy or dissipated power, its applicable range and its limitations;
parameters outside the range, unknown parameters and unknown kinds are
refused. There are no free-form expressions. The energy ledger of RES-RSN-004
extends to these elements: supplied = Δstored + dissipated, by mechanism and
by element, to integration accuracy, and a conservative element's work
equals the change of its stored energy. Hysteretic elements with internal
state (Bouc-Wen, Preisach) are not provided in the lumped networks.
*Verification:* `NonlinearNetwork.EveryComponentStatesItsDefinitionUnitsRangeAndLimits`, `NonlinearNetwork.EachComponentsForceIsTheDerivativeOfItsEnergyOrDissipates`, `NonlinearNetwork.TheEnergyLedgerClosesByElement`, `NonlinearNetwork.InvalidElementsAreRefused`, `DimensionalConsistency.*`.

### RES-ADS-005 — Duffing and pendulum reference models

The Duffing oscillator m x'' + c x' + k x + α x³ = F cos(ω t) — hardening,
softening and the linear limit; free, forced, transient and steady-state
response — and the pendulum with its full gravity torque are networks with
one nonlinear element. Their free periods are verified against the exact
elliptic-integral periods, the linear limit against the closed-form
response, and the forced steady state against the harmonic-balance
amplitudes of RES-RSN-010. A softening oscillator that leaves its potential
well is reported as escaped, not integrated to overflow. The steady state is
detected (the first-harmonic amplitude and phase settle within a tolerance
over a window of periods) and reported as not reached otherwise; it is not
assumed unique.
*Verification:* `NonlinearNetwork.DuffingFreePeriodMatchesTheEllipticIntegral*`, `NonlinearNetwork.ThePendulumPeriodMatchesTheEllipticIntegral`, `NonlinearNetwork.TheLinearLimitIsTheClosedFormResponse`, `NonlinearNetwork.ForcedSteadyStateLiesOnTheHarmonicBalanceBranches`, `NonlinearNetwork.ASofteningOscillatorLeavingItsWellIsReported`.

### RES-ADS-006 — Studies, service and clients

Adaptive-system studies are JSON documents (a kind, a model, an excitation, a
solver configuration) run by `AdaptiveSystemsService` (`DescribeAdaptiveSystems`,
`RunAdaptiveStudy`), available to the Python client and as MCP tools. A
result carries the study, the solver configuration, the initial conditions,
the excitation, the diagnostics and the metrics, so that it can be run again
from itself. Nothing of the project is changed and nothing drives a hardware
output. The first kind, `nonlinear-transient`, integrates a nonlinear network
with its energy ledger and optional step-convergence study.
*Verification:* `AdaptiveStudies.*`, `AdaptiveServices.*`, `python/tests/test_adaptive_api.py`.

### RES-ADS-007 — Nonlinear frequency and amplitude response

The response amplitude of a nonlinear network over the drive frequency (at a
constant force) and over the force (at a constant frequency) is computed in
three ways that are reported together: stepped sweeps up and down by time
integration, each point starting from the final state of the previous one;
the linear prediction of the network without its nonlinear elements; and the
branch of periodic responses by continuation. Hysteresis is the interval
where the up and the down sweep differ, with its area. A jump between two
neighbouring sweep points is reported as an observation of the sweep, not as
a bifurcation. The steady state is not assumed unique; a point that did not
settle is marked.
*Verification:* `NonlinearResponse.UpAndDownSweepsShowHysteresisBetweenTheHarmonicBalanceFolds`, `NonlinearResponse.AnAmplitudeSweepAboveResonanceIsHysteretic`, `NonlinearResponse.ALinearOscillatorHasOneStableBranchAndNoHysteresis`, `AdaptiveResponseStudies.*`.

### RES-ADS-008 — Stability, stated as local

Equilibria are found by Newton's method and classified by the eigenvalues of
the Jacobian (node, focus, saddle, stable or unstable; inconclusive when an
eigenvalue has a zero real part). Periodic responses are found by shooting
and classified by their Floquet multipliers, including unstable responses
that time integration does not reach; limit cycles of autonomous systems are
found with their period. Every stability result states that it is local: it
holds for the linearization about the solution and gives neither a basin of
attraction nor stability under large disturbances. Global stability is not
computed.
*Verification:* `Stability.EquilibriaOfADoubleWellHaveTheirClosedFormEigenvalues`, `Stability.ShootingFindsTheUnstableResponseTimeIntegrationCannotReach`, `Stability.TheVanDerPolLimitCycleMatchesItsPerturbationSeries`, `NonlinearResponse.ASnapThroughElementHasTwoWellsAndASaddle`.

### RES-ADS-009 — Bifurcations with their evidence, by continuation

Periodic responses are followed in one parameter by pseudo-arclength
continuation, around turning points. A bifurcation is reported only with
the computed evidence: a saddle-node where the branch turns back and a real
multiplier crosses +1; a period doubling where a real multiplier crosses −1;
a Neimark-Sacker bifurcation where a complex pair crosses the unit circle; a
Hopf bifurcation of an equilibrium where a complex pair of eigenvalues
crosses the imaginary axis. A turning point without the multiplier evidence,
and a real crossing that the analysis cannot decide, are reported as such.
Branch switching, isolated branches and chaos measures are not provided.
*Verification:* `NonlinearResponse.ContinuationFollowsTheBranchThroughItsTwoSaddleNodes`, `Stability.MathieuMultipliersCrossMinusOneAtTheEdgesOfTheFirstTongue`, `Stability.AHopfBifurcationIsReportedWithItsEvidenceAndARealCrossingIsNotCalledOne`.

### RES-ADS-010 — Coupled nonlinear resonators

Two or more resonators are one network when a spring, a damper, a nonlinear
element or a mass term joins them; coupling elements may be nonlinear
(amplitude-dependent coupling). The energy of each resonator (kinetic plus
its own stored energy), of the coupling (counted once), the dissipation by
mechanism and the external work are reported over time and balance to
integration accuracy. Resonators that are not connected are independent
systems: analysing them as a coupled array is refused. Beams and membranes
enter as their modal masses and stiffnesses (RES-RSN-005); distributed
nonlinear coupling is not modelled.
*Verification:* `EnergyTransfer.IdenticalLinearResonatorsExchangeEverythingInHalfABeat`, `EnergyTransfer.DetuningAndVanishingCouplingLimitTheTransfer`, `EnergyTransfer.ACubicCouplingTransfersMoreAtLargerAmplitude`, `EnergyTransfer.DrivenAndDampedTheLedgerAccountsForTheExternalWork`.

### RES-ADS-011 — Energy transfer, localization and modes

The transfer between two resonators is measured from the ledger: the largest
fraction that arrives, when, what remains, the exchange period, and whether
the energy stayed localized. The modes, their splitting and their shapes are
those of the network linearized about a stated position, and are labelled as
such. Reference cases: the beat of identical linear resonators, the
coupled-mode transfer under detuning, the uncoupled limit, and the
self-trapping threshold of two coupled Duffing oscillators. Internal
resonance and synchronization are observable in the transients but are not
analysed by a dedicated method.
*Verification:* `EnergyTransfer.CoupledDuffingOscillatorsSelfTrapAboveTheDimerThreshold`, `EnergyTransfer.LinearizedModesSplitAsTheClosedFormSays`, `EnergyTransfer.TheCoupledResonatorStudyReportsEnergiesTransferAndModes`.

### RES-ADS-012 — Resonance tracking: what each method estimates

A tracker estimates a frequency from a sampled response, window by window,
and states which frequency: `spectral-peak` gives the frequency the response
oscillates at (under a tone drive, the excitation frequency); `phase` (with
the excitation and the mode's damping ratio), `response-fit` (with a
broadband excitation) and `ring-down` (with the excitation off) give the
system's natural frequency. A change of the excitation frequency and a
change of the system's resonance are different events and are told apart.
The tracker belongs to the control module and acts on signals: it sets
nothing.
*Verification:* `ResonanceTracker.TheResponseFrequencyIsNotTheNaturalFrequency`, `ResonanceTracker.BroadbandExcitationGivesTheNaturalFrequencyByFittingTheResponse`, `ResonanceTracker.AnInterruptedExcitationIsTrackedByItsRingDown`.

### RES-ADS-013 — Uncertainty, quality, latency and lock

Each update reports the estimate, its standard uncertainty, the
signal-to-noise ratio, a confidence indicator, the latency (half the window
plus the modelled processing time), the drift and the lock state. The
uncertainty of the spectral peak is the Cramér-Rao bound of a tone in white
noise with the measured signal-to-noise ratio, and the estimator attains it.
An estimate the window does not support — too few cycles, a
signal-to-noise ratio below the limit, an excitation that does not cover
the resonance, a phase outside the model's range, an excitation that is on
during a ring-down — is invalid with the reason, never a number. The lock
is acquired after consistent estimates and its loss is an event.
*Verification:* `ResonanceTracker.AStationaryToneIsEstimatedAtTheCramerRaoBound`, `ResonanceTracker.DriftAmplitudeChangesAndNoiseAreFollowedOrRefused`, `ResonanceTracker.AnAbruptChangeLosesTheLockAndTwoTonesAreFlagged`.

### RES-ADS-014 — Tracking studies on supplied and simulated signals

The `resonance-tracking` study runs a tracker on a supplied signal or on the
sampled output of a lumped model with seeded noise. A simulated signal is
labelled synthetic; for it the tracking error against the model's truth, the
coverage of the stated uncertainty and the time to lock are reported. For a
supplied signal no error is stated.
*Verification:* `AdaptiveTrackingStudies.*`.

### RES-ADS-015 — A control architecture of separate parts, acting on models

The control module (`src/core/control`) keeps apart the plant (a state model),
the sensors, the state estimator, the controller, the actuator, the operating
constraints and the performance record. Continuous plants are integrated
between the instants of a discrete controller. The module includes no physics
domain and nothing of the experiment framework: a controller acts on a model
and cannot reach an instrument or a hardware output; a simulated controller
enables no hardware actuation.
*Verification:* `tools/check_layering.py`, `ClosedLoop.*`.

### RES-ADS-016 — Controllers with their formulations

PID control (proportional, integral, derivative on the measurement with a
filter, output limits, anti-windup by conditional integration or
back-calculation, setpoint changes, a feedforward term); state-space models
with linearization of a state model about an operating point, zero-order-hold
discretization, controllability and observability by rank, pole placement for
one input (Ackermann) and observer gains by duality; a reference prefilter.
Feedforward adds to feedback and does not replace it. Not provided: LQR, MPC,
multi-input placement, gain scheduling, automatic tuning.
*Verification:* `LinearSystem.*`, `Controllers.*`.

### RES-ADS-017 — Sensors and state estimation

A sensor is an explicit measurement model: sampling rate, scale error, bias,
noise, quantization, range, latency, calibration, dropouts, location, and the
standard uncertainty its random terms imply; readings carry their time stamps
and validity. Estimators: a Luenberger observer, a discrete Kalman filter that
fuses measurements of different rates and variances and grows its covariance
when measurements are lost, its steady state, and an extended Kalman filter
for a nonlinear state model. Each states its assumptions; an estimated state
is reported apart from a measured one. No unscented or particle filter.
*Verification:* `Sensors.*`, `Estimators.*`.

### RES-ADS-018 — Closed-loop performance and stability, with their scope

A closed-loop simulation records setpoint, output, measurement, estimate,
controller output, actuator state, error and saturation, and reports rise
and settling time, overshoot, steady-state error, error integrals, control
effort, saturation time, control energy and actuator travel. Stability of the
loop linearized about an operating point is given by its closed-loop poles
and by gain, phase and delay margins that include the sampling and the
delays; these agree with the simulation at the margins. Every such result
states that it holds for the linearized loop: saturation, rate limits and the
plant's nonlinearity are not in it, and no global stability is claimed.
*Verification:* `ClosedLoop.*`, `LinearSystem.TheMarginsOfAThirdOrderLoopAndOfAnIntegratorWithADelay`.

### RES-ADS-019 — Operating constraints, kept apart from hardware safety

Actuator range, rate limit, lag and backlash; envelopes on named signals with
a hold-off; fault, sensor-invalid, shutdown and disabled states with their
events; behaviour on loss of measurement (the command is held) and on a fault
(the actuator goes to its safe value). These are model-level operating
constraints of a simulation. They are not a hardware safety function, and the
documentation and the results say so.
*Verification:* `Actuators.*`, `ClosedLoop.*`.

### RES-ADS-020 — Tunable resonators with the energy of tuning

A resonator's stiffness or damping can be set by a control input within the
range of the tunable element (`oscillators::TunableNetwork`); a command
outside the range stops the simulation instead of running on a coefficient the
element cannot have. Changing a strained spring's stiffness does parametric
work, (x²/2) dk: the ledger reads external work + parametric work = change of
stored energy + dissipation, and closes to integration accuracy. A slowly
tuned free oscillator keeps E/ω. A tunable mass is not provided.
*Verification:* `TunableNetwork.*`, `AdaptivePlant.TuningMovesTheResonanceAndTheLedgerCountsTheParametricWork`.

### RES-ADS-021 — Tuning mechanisms and actuators with their limits

A tuning mechanism maps a physical actuator variable to a stiffness inside
the range where its model holds: the axial preload of a pinned beam,
k = k0 (1 + T/P_E), bounded by buckling and by the allowable stress; a
capacitive shunt of a piezoelectric transducer, k = k_sc + θ²/(C_p + C_s),
between its short-circuit and open-circuit values. The actuator in front of
it has a range, a rate limit, a response time, backlash and an energy
account; no parameter changes instantly or for free. A stiffness changed
without a mechanism is an idealized control input and is labelled so in every
result that uses it. Moved masses, variable geometry and material-state
tuning are not modelled.
*Verification:* `TuningMechanisms.*`, `Actuators.*`, `AdaptiveLoop.APreloadedBeamTunesTheResonatorThroughItsTensionAndAShuntCannotGoNegative`, `AdaptiveLoop.ActuatorLimitsBoundWhatTheLoopCanFollow`.

### RES-ADS-022 — The tracking and retuning loop; passive, active and computational adaptation

The loop acquires a sensor signal, estimates the excitation frequency with
its uncertainty and lock state, compares it with the resonance the plant has,
adjusts only when the estimate is usable and the difference exceeds a dead
band, limits the command to the mechanism's range, lets the actuator follow,
and compares the mean output power before and after each adjustment: an
adjustment is recorded as improved or not. Without a usable estimate, or
during a sensor dropout, the loop holds its command and says so; a stale
estimate is not acted on. Passive adaptation (the plant's nonlinearity),
active adaptation (an actuator changes a parameter) and computational
adaptation (the controller changes its target or its choice of resonator) are
named separately. A study compares the adaptive system with the same plant
without the loop and states whether the selected objective improved; when it
did not, it says so. For a lattice, a tunable band gap is computed from the
dispersion relation and the response of a finite chain for each stiffness,
and is labelled a static parameter variation.
*Verification:* `AdaptiveLoop.*`, `AdaptiveSystemStudies.*`.

### RES-ADS-023 — REH-1A on the existing harvester model

The adaptive harvester is the single-mode piezoelectric cantilever of
`mechanics/PiezoelectricBeam.h` written in the time domain, with a cubic
stiffness, a tuning spring and coupling springs added. Its fixed mode
reproduces that model's steady harmonic power. REH-1 of Prompt 33 is not part
of the application; the baseline's layers and sizes are stated with every
result. The acoustic field is not modelled: the base acceleration is the
environment.
*Verification:* `AdaptivePlant.TheTimeDomainHarvesterReachesTheSteadyHarmonicSolution`, `AdaptiveHarvester.TheBaselineIsTheExistingCantileverHarvester`.

### RES-ADS-024 — Operating modes under one environment

Fixed, passive nonlinear, actively tuned, multi-resonator and adaptive
multi-resonator operation each use their own physical model and run under the
same base excitation, duration and energy boundary. An array's resonators
have 1/N of the single harvester's material each; an array is called coupled
only when coupling springs are modelled. Environments: drift and abrupt
changes of the excitation frequency, amplitude variation, several components,
a broadband component, and a drift of the resonators' stiffness.
*Verification:* `AdaptiveHarvester.TheArrayUsesTheSameMaterialAndSaysWhetherItIsCoupled`, `AdaptiveHarvester.TheModesAreComparedOnNetEnergyUnderOneEnvironment`.

### RES-ADS-025 — Net useful energy

Gross electrical output and control consumption are separate numbers. Control
consumption is the sum of the sensor, the electronics, standby, the actuator
and the parametric work the actuator supplied; the boundary — which terms
count, and the conditioning efficiency — is configurable and written into the
result. Net energy = conditioned gross output − control consumption, and net
average power over the interval. A mode is better than the fixed baseline
only on net energy; a mode that generates more and nets less is reported as
not better, with the numbers.
*Verification:* `AdaptiveHarvester.AdaptationThatCostsMoreThanItGainsIsReportedAsWorse`, `AdaptiveSystemStudies.AnAdaptiveHarvesterIsComparedWithItsFixedSelfAndTheVerdictIsStated`.

### RES-ADS-026 — Joint physical and control optimization on the complete model

The optimization framework's adapter `adaptive` evaluates a complete
adaptive study — plant, sensor, tracker, actuator, mechanism, loop and
environment — for every candidate; no simplified objective stands in for it.
Design variables are numbers of the study, physical (mass, stiffness,
damping, load, coupling, tuning range) and control (control period, dead
band, confidence limit, tracker window and update, actuator rate, time
constant and stroke, sensor rate), offered only where the study has them.
Objectives and constraints are quantities of the run: net and gross energy,
net average power, control energy, absorbed energy, response error, the use
of the operating bandwidth, peak displacement, actuator activity, saturation
time and the number of adjustments. Constraints are checked on the model's
outputs; a combination the model refuses is an invalid design with the
model's reason. Peak stress, strain, control voltage and current,
manufacturing constraints and stability margins are not quantities of this
adapter.
*Verification:* `AdaptiveOptimization.TheAdapterEvaluatesTheCompleteStudy`, `AdaptiveOptimization.APhysicalAndAControlVariableAreOptimizedTogetherUnderAConstraint`.

### RES-ADS-027 — Scenario, worst-case and probabilistic evaluation kept apart

With a list of stated scenarios (each an environment and optional changes of
the plant or the loop: a drift, another damping, sensor noise, a slower
actuator) every candidate runs in every scenario; each quantity is reported
per scenario, as the mean over the scenarios and as the worst case over
them. Optimizing the mean is scenario optimization and optimizing the worst
case is worst-case optimization over that finite set; neither is called a
probability. Probabilistic evaluation is the framework's robust settings on
the design variables, with their distributions documented there.
*Verification:* `AdaptiveOptimization.ScenariosGiveMeanAndWorstCaseAndAreNotCalledProbabilities`.

### RES-ADS-028 — Plot data of adaptive studies, from the result's own numbers

For each result of an adaptive study the application offers the views the
result supports, each a set of curves taken from the result: time histories,
phase portraits with an optional Poincaré section (one drive period; refused
for an excitation without one), response curves with the linear prediction,
both sweeps and the continued branch split by its computed stability,
energy exchange between resonators, tracking with valid estimates only and
the model's truth labelled as such, setpoint, true and measured output,
controller output and actuator state, and useful, control and net energy.
Markers are events the result lists. A view the result cannot support is
not offered; nothing is drawn that was not computed. Time-based views share
one time axis, and every time-based signal can be read at one time by
interpolation between samples, never beyond them. The views are data for
the existing line plot: no renderer is added, and geometry, fields, stress,
strain and mode shapes in step with the plots are not provided.
*Verification:* `AdaptiveViews.EveryStudyKindHasARunnableExampleWithViewsFromItsOwnNumbers`, `AdaptiveViews.TheSweepViewDrawsTheBranchByItsComputedStability`, `AdaptiveViews.APhasePortraitAndItsPoincareSectionComeFromTheTrajectory`, `AdaptiveViews.TimeBasedViewsShareOneTimeAxis`, `AdaptiveViews.InvalidEstimatesAndFailedRunsDrawNothingInvented`.

### RES-ADS-029 — The adaptive-systems workspace

The Adaptive Systems panel starts a study of any kind from the kind's
runnable example, runs it, shows its views with one shared time and a
read-out of every time-based signal at it, and shows the result's metrics,
verdict, warnings and limitations as stated by the result, with the
statement that the result is computed. Studies are kept in the project
extension `adaptive`; setting and deleting one are single undoable steps and
are available through the automation interface with the list of stored
studies and the views of a result. A study that cannot run shows the
model's message and no view of an earlier run. The study is edited as JSON;
the panel runs it in the calling thread.
*Verification:* `AdaptivePanelTest.AStudyFromTheExampleIsRunAndDrawnFromItsOwnNumbers`, `AdaptivePanelTest.TimeBasedViewsShareOneTime`, `AdaptivePanelTest.AStudyIsKeptInTheProjectAndAFailedRunShowsNothing`, `AdaptiveServices.StudiesAreKeptInTheProjectAndViewsComeFromAResult`.

### RES-ADS-030 — ARS-1, the reference study, computed when it runs

The study kind `ars-1` runs REH-1A as a fixed linear, a passive nonlinear,
an actively tuned and an adaptive coupled-array harvester under one
documented environment (a steady interval, a drift, an abrupt change with
an amplitude step, a seeded broadband component) and reports for each case
the tracking error, the peak displacement, the useful, control and net
energy, the time in band, adjustments, losses of lock, saturation time and
the ledger residual. Every number of the table is a metric of that case's
run; nothing is entered by hand. Case D is refused without coupling between
its resonators. Peak stress is not computed and is given no number. The
result states that it is a simulation without measurement and not
experimentally validated.
*Verification:* `AdaptiveReferenceStudy.TheFourCasesShareOneEnvironmentAndTheTableIsTheRunsOwn`.

### RES-ADS-031 — The study's answers follow from its numbers

The answers to the study's questions are built from the run: nonlinear
against fixed and tuned against fixed on net energy, the cost of adaptation
as the tuned case's control energy by term, the adaptive designs against the
passive baseline, each stated either way. A loop that costs more than it
gains yields "no". Stability is reported as what the simulated record shows
and says that no margin is computed and nothing is claimed beyond the
conditions simulated. Questions that need the sweeps are stated as not
evaluated when the sweeps were not run.
*Verification:* `AdaptiveReferenceStudy.TheAnswersFollowFromTheNumbers`, `AdaptiveReferenceStudy.ACostlyLoopTurnsTheAnswerAndRefusalsAreStated`.

### RES-ADS-032 — Sensitivity, drift rate and break-even of ARS-1

At depth `full` the study repeats the four cases under stated variations
of damping, stiffness and sensor noise, one at a time, and reports each
case's range of net energy as a sensitivity over a finite set, not a
probability; covers the drift span in decreasing times and reports the
fastest drift rate that met a stated criterion; and finds, among stated
drift spans, the smallest at which the tuned harvester nets more than the
fixed one, together with the control power above which it nets less. With
no drift the tuned harvester is reported as not worthwhile.
*Verification:* `AdaptiveReferenceStudy.TheFullDepthAddsSensitivityDriftRateAndBreakEven`.

## Demonstration N: the Resonant Pendulum (REQ-CHAT-20261128-053, ADR-000300)

### RES-ADS-033 — The resonant pendulum's apparatus and its model

The apparatus of Demonstration N is kept in the project extension
`resonantPendulum` (`{"version": 1, "apparatus": {...}}`): two identical
pendulums - solid spheres on arms of a stated length - clamped a stated
distance apart on one torsion rod of a stated diameter, the materials of the
spheres, the rod and the air by their ids in the project's library, a drag
coefficient, gravity, the release angle, the pivot damping, the drive's torque
and the runs' durations and sampling. Unknown fields, missing materials and
inconsistent geometry (touching spheres, a rod thicker than a sphere, a release
angle beyond the horizontal) are refused. The model's parameters follow from
the apparatus and the materials, each with its stated source: the sphere's
mass from its volume and density, its inertia as a point mass on a massless arm,
the coupling as the torsional stiffness G J / s of the rod's free piece
(G = E / (2 (1 + ν)), J = π d⁴ / 32), the air's quadratic drag
ρ C_d (π r²) L³ / 2. The model is a nonlinear lumped network (RES-ADS-004) with
two angle coordinates: each pendulum's full gravity torque (a `pendulum`
element), the rod as a linear spring between the two angles - the only coupling
the model has - and, in the damped and driven runs only, a viscous damper at
each pivot, a quadratic-drag element on each bob, and a harmonic torque on
pendulum 1. The rod's inertia, bearing friction and the arms' drag are not
modelled, and nothing is measured.
*Verification:* `ResonantPendulum.TheModelFollowsFromTheGeometryAndTheMaterials`, `ResonantPendulum.TheExampleHoldsTheApparatusAndTheReportCarriesEveryQuantity`.

### RES-ADS-034 — The demonstration's calculation, verified against independent references

One calculation (`coupling::computeResonantPendulum`) provides everything the
demonstration shows: the modes of the network linearized about rest, equal to
their closed forms √(g/L)/2π and √(g/L + 2κ/(mL²))/2π, and the beat period
between them; the lossless release of pendulum 1 with pendulum 2 held hanging
(both held, so the rod starts twisted), and each mode on its own; a damped
release; a stepped-sine sweep of the steady swing under a torque on
pendulum 1 with the losses on, with the network's linearized response beside
it; the steady states at the two peaks with the drive's mean power and the mean
dissipated power; and the build-up from rest at each peak. Each run carries the
network's energy ledger - each pendulum's kinetic and gravity energy, the rod's
twist energy counted once, the supplied work, the dissipation by damper and by
drag element - and its residual. The in-phase mode is the exact pendulum (its
period equals the elliptic-integral period), the energies recomputed from the
states equal the ledger's, almost all of the energy reaches pendulum 2 after
about half a beat period, the dampers' and the drag's dissipation equal
independent quadratures of c ω² and c₂ |ω|³, the peaks lie at the modes and the
steady power balances. Every number is available by key and in a report
(format `resonant.resonant-pendulum-report`) with the apparatus, the model and
the source of each value.
*Verification:* `ResonantPendulum.ModesMatchTheClosedForms`, `ResonantPendulum.EachModeOnItsOwnKeepsItsShapeAndTheInPhaseModeIsTheExactPendulum`, `ResonantPendulum.TheReleaseMovesTheEnergyThroughTheRodAndTheLedgerCloses`, `ResonantPendulum.TheDampedLedgerAccountsForEveryJoule`, `ResonantPendulum.TheDrivenPairResonatesAtItsModesAndTheSteadyPowerBalances`, `ResonantPendulum.StatesBetweenSamplesFollowTheCubicThroughAnglesAndRates`.

### RES-ADS-035 — The pendulums animated in the viewport from the calculated motion

When a project holding the apparatus is opened, the calculation runs in the
background. The presentation takes the viewport over and draws the apparatus at
its true size - the base, the bearing posts, the rod, the clamps, the arms and
the spheres - with each pendulum at the angle of the shown run at the shown time
(between stored samples, the cubic through the stored angles and rates), the
rod's twist as ticks turned by the rod's angle along its free piece, the
spheres' trajectories over the last seconds, the dampers in the runs that have
them and the drive's torque as an arc that follows it. A painted overlay shows,
for each scene, a table of the result's numbers and plots from the same run at
the same time: the angles against time, the energies of the ledger, the phase
portraits with the current state, the resonance curve with its cursor. A
segment plays a run's time, or moves the drive's frequency along the sweep, over
a stated playback duration with an eased camera move; on the recording's frame
clock it moves frame by frame. Nothing is drawn that the result does not hold,
and a project without the apparatus shows nothing.
*Verification:* `ResonantPendulumDemo.ThePendulumsAreDrawnAtTheCalculatedAnglesWithTheRodAndTheirPaths`, `ResonantPendulumDemo.ASegmentPlaysARunsTimeWithACameraMoveOnTheWallClockOrFrameByFrame`, `ResonantPendulumDemo.AProjectWithoutTheApparatusShowsNothingAndItsStepsFail`.

### RES-ADS-036 — Demonstration N in Demo Studio

Demonstration N (`demo-n-resonant-pendulum`) follows the owner's ten steps in
order - the geometry, the initial state, the excitation (the release), the
motion, the coupled response (each mode, then the release as both), the energy
transfer, resonance (the sweep and the build-up at each peak), phase-space
trajectories, damping and the energy dissipation - through the step action
`pendulum` (`prepare`, `show`, `play`, `export`, `close`) and the profile
capability `resonant-pendulum`. It runs unattended from a clean application,
narrates every scene without stating numbers, captions every calculated scene
with its provenance, meets its profile's verification criteria (the modes, the
transfer, the steady balance, the ledgers) and writes its report into the run
folder with its SHA-256 in the manifest. It claims only the coupling the model
represents: the rod's twist.
*Verification:* `ResonantPendulumDemo.TheDemonstrationRunsUnattendedWithItsChecksMetAndItsReport`, `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults`, `DemoNarration.EveryBundledDemonstrationIsNarratedHonestly`.
