# Nonlinear Dynamics

**Status:** current (REQ-CHAT-20261128-123, RES-ADS-002..006, ADR-000244). Architecture and
audit: `docs/architecture/ADAPTIVE_SYSTEMS_ARCHITECTURE.md`. Requirements:
`docs/requirements/adaptive_systems.md`.

Everything here is a lumped model computed by the application. Nothing is measured, and no
study drives a hardware output.

## The state model

A dynamic system is written as

    dx/dt = f(x, u, p, t)        y = g(x, u, p, t)

(`src/core/dynamics/SystemModel.h`). Every variable has a name, an SI unit and a role:

| Role | Meaning |
|---|---|
| state | a physical state variable (a displacement, a velocity) |
| parameter | a model parameter, listed with its value |
| excitation | an external input the environment imposes |
| control | an input a controller sets |
| measured | an output a sensor may observe |
| derived | an observable computed from the state (an energy) |

A model with a unit that does not parse, a duplicate name or a variable in the wrong list
is refused. Second-order systems `M q'' + C q' + K q + f_nl(q, q') = F(t)` take this form
with the state `(q, q')`: `oscillators::stateModel` builds it from a network.

## Nonlinear components

A nonlinear network (`src/core/oscillators/NonlinearNetwork.h`) is a linear lumped network
with elements attached to a coordinate or between two. `x` and `v` are the element's
relative displacement and velocity; `f` is the force it exerts against the motion.

| Kind | Law | Energy or power | Parameters | Limits |
|---|---|---|---|---|
| `polynomial-stiffness` | f = k1 x + k2 x² + k3 x³ + k5 x⁵ | U = k1 x²/2 + k2 x³/3 + k3 x⁴/4 + k5 x⁶/6 | linear (N/m, may be negative: two wells with k3 > 0), quadratic (N/m^2), cubic (N/m^3), quintic (N/m^5) | a truncated expansion: valid for the displacements it was derived for; with a softening highest term only inside the potential well |
| `pendulum` | f = m g L sin x | U = m g L (1 − cos x) | mass (kg), length (m), gravity (m/s^2) | a point mass on a rigid massless rod; the coordinate is an angle and its inertia m L² belongs to the network |
| `piecewise-stiffness` | f = k (\|x\| − g) sign x beyond the gap g | U = k (\|x\| − g)²/2 | stiffness (N/m), gap (m) | a lossless elastic stop; the force's slope jumps at the gap |
| `saturating-spring` | f = F_s tanh(k x / F_s) | U = (F_s²/k) ln cosh(k x / F_s) | stiffness (N/m), limit (N) | no hysteresis: loading and unloading follow one curve |
| `quadratic-drag` | f = c2 v \|v\| | P = c2 \|v\|³ | coefficient (N s^2/m^2) | constant drag coefficient, no added mass |
| `amplitude-dependent-damping` | f = c3 x² v | P = c3 x² v² | coefficient (N s/m^3) | phenomenological; negative damping is refused (no energy source is modelled) |
| `coulomb-friction` | f = F_f tanh(v / v_ref) | P = F_f v tanh(v / v_ref) | force (N), referenceVelocity (m/s) | regularized: no true sticking, no static/kinetic difference |

The catalog (`AdaptiveSystemsService.DescribeAdaptiveSystems`) carries the same statements.
An unknown kind, an unknown parameter, a value outside its range or a parameter given as
text is refused: there are no free-form expressions, because an expression cannot be
checked for dimensions or for the energy it stores or dissipates.

**Not provided:** hysteretic elements with internal state (Bouc-Wen, Preisach) in the
lumped networks; impact with a restitution coefficient; nonlinear elements inside the
finite-element models (geometric nonlinearity, contact).

## Energy

The ledger of the linear networks (`docs/physics/COUPLED_RESONATORS.md`) is extended. The
work of every element, ∫ f v dt, is integrated with the same Runge-Kutta stages as the
state, so two balances hold to integration accuracy and their residuals are reported:

- the network: supplied = Δ(kinetic + potential) + dissipated, the dissipation listed by
  linear mechanism and by dissipative element;
- each conservative element: its work equals the change of its stored energy.

An element between two coordinates belongs to the coupling, never to both resonators.

## Reference oscillators

**Duffing:** `m x'' + c x' + k x + α x³ = F cos(ω t)`, a network with one cubic element
(`duffingNetwork`). α > 0 hardens (the period shortens with amplitude), α < 0 softens,
α = 0 is the linear oscillator. The free undamped motion from rest at amplitude A is
`x = A cn(W t | m)` with `W² = (k + α A²)/m_mass` and parameter `m = α A² / (2 (k + α A²))`;
its period `4 K(m) / W` is the reference of the time integration (`K` the complete
elliptic integral, evaluated by the arithmetic-geometric mean in the tests). The
harmonic-balance backbone and forced-response branches of `oscillators/Nonlinear.h`
(RES-RSN-010) are the first-harmonic approximation of the same model and the reference of
the forced steady state.

A softening oscillator has hilltops at `±sqrt(k/|α|)`. Beyond them the model's motion is
unbounded: a run that passes 1.5 hilltops fails with "left its potential well" instead of
overflowing.

**Pendulum:** `m L² θ'' + c θ' + m g L sin θ = τ` (`pendulumNetwork`), without a
small-angle linearization. Reference: `T = 4 sqrt(L/g) K(sin²(θ0/2))`. At θ0 = 3 rad the
period is more than twice the small-angle value.

## Steady state under a harmonic drive

`oscillators::steadyState` integrates period by period with a fixed number of steps per
period and projects each coordinate on the drive's first harmonic,
`x_i ≈ A_i cos(ω t − φ_i)`. The response is called steady when amplitude and phase hold
still over a window of periods (default: relative spread 1e-5 over 10 periods). Otherwise
the result says so: a slow transient, or a response that is not periodic with the drive
(subharmonic, quasi-periodic, chaotic). The state reached depends on the initial state;
where several stable responses exist the function returns the one this initial state
leads to and makes no claim of uniqueness (REQ-CHAT-20261128-124 adds sweeps and
branches).

## Numerical methods

| Method | Use | Step |
|---|---|---|
| Runge-Kutta 4 (`rk4`) | oscillators at a fixed number of steps per period; energies with the same stages | fixed; default 1/200 of the shortest period of the network linearized about its initial state |
| Dormand-Prince 5(4) (`dopri45`) | transients whose time scales change | controlled by relative and absolute tolerance |

Both are explicit. They were chosen because lumped resonators of moderate Q are not
stiff. **Not implemented for these models:** implicit methods, Newmark and
generalized-α, symplectic methods. (The finite-element transient solver,
`mechanics::solveTransient`, has its own implicit Newmark integrator for linear
structures; it is not used for the nonlinear networks.) A stiff
system is not integrated silently: the adaptive method estimates the dominant eigenvalue
from its last two stages and warns when stability, not accuracy, limits the step over
many consecutive steps; a step that falls below its minimum fails with the time at which
it happened.

Each run reports its method, accepted and rejected steps, function evaluations, restarts
(one per interval between discontinuities), smallest and largest step, tolerances, run
time, warnings and failure.

**Step convergence.** A study can repeat its run at halved steps
(`"convergence": {"levels": 3, "tolerance": 1e-3}`): the peak displacement, the supplied
and dissipated energy and the final stored energy are compared, with the observed order
and the change between the two finest levels. A quantity that still changes by more than
the tolerance is reported as not converged, with a warning in the result. A hardening
element shortens the period with amplitude, so the default step, taken from the
linearization at the initial state, can be too long at large amplitude: the convergence
study shows it.

A non-smooth element (the gap) lowers the order at its crossings. Long trajectories of
chaotic responses are not comparable point by point at any step; the steady-state
detector reports such responses as not converged and no statistical measure is offered
for them yet.

## Running a study

    {"kind": "nonlinear-transient",
     "model": {"type": "duffing", "mass": 1, "damping": 0.05, "stiffness": 4, "cubic": 10},
     "initial": {"displacement": [0.5]},
     "excitation": {"frequencyHz": [[0, 0.3], [20, 0.5]], "amplitude": 0.3},
     "duration": 20, "samples": 400,
     "solver": {"method": "rk4", "step": 0.01},
     "convergence": {"levels": 3, "tolerance": 1e-4}}

through `AdaptiveSystemsService.RunAdaptiveStudy` (Python: `api.AdaptiveSystemsService`;
MCP: `run_adaptive_study`). The excitation is a force on one coordinate: a carrier whose
frequency and amplitude follow piecewise-linear schedules with a continuous phase, fixed
tones, and a seeded band of random-phase lines (the same seed gives the same signal). The
result (format `resonant.adaptive-result`) repeats the study with every default written
out, including the step actually used, and gives the same series when its own study is
run again.

## Verification

`tests/core/test_dynamics.cpp`, `test_nonlinear_network.cpp`, `test_adaptive_studies.cpp`,
`python/tests/test_adaptive_api.py`; the registry entry `adaptive/nonlinear-transient` in
`tests/core/test_reference_results.cpp`.
