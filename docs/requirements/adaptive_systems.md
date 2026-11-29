# Adaptive Resonant Systems: Nonlinear Dynamics, Resonance Tracking, Feedback Control and Adaptive Energy Capture

**Owner of:** `RES-ADS-001..006`
**Source:** REQ-CHAT-20261128-123 (Prompt 34, "Adaptive Resonant Systems"); its parts REQ-CHAT-20261128-124..132 extend this document
**Refines:** `resonance.md` RES-RSN-004 (lumped networks), RES-RSN-010 (Duffing and Mathieu interfaces); `accounting.md` (energy ledgers of lumped networks)
**Decisions:** ADR-000244
**Documents:** `docs/architecture/ADAPTIVE_SYSTEMS_ARCHITECTURE.md` (audit, capability matrix, architecture), `docs/physics/NONLINEAR_DYNAMICS.md`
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
