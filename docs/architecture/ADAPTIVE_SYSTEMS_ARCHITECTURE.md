# Adaptive Resonant Systems: Audit, Capability Matrix and Architecture

**Status:** current (REQ-CHAT-20261128-123, RES-ADS-001, ADR-000244). Milestone 34.
Requirements: `docs/requirements/adaptive_systems.md`. Physics:
`docs/physics/NONLINEAR_DYNAMICS.md`.

The audit was made by reading the sources and the tests that exercise them, before the
milestone's code was written. Each row names the code and a test; nothing is taken from a
class name or a document alone.

## 1. What the application had

### Time integration

| Where | Method | Step | Test |
|---|---|---|---|
| `oscillators::integrate` (linear lumped networks) | Runge-Kutta 4, energy ledger on the same stages | fixed, default 1/200 of the shortest period | `LumpedNetwork.BuildupAndDecay*` |
| `oscillators::duffingMeasuredFrequency`, `duffingForcedAmplitude`, `mathieuMultiplier` | Runge-Kutta 4 written for two states | fixed | `NonlinearResonance.*` |
| `mechanics::solveTransient` (finite elements) | implicit Newmark, average acceleration | fixed | `MechanicalTransient.*` |
| `thermal::solveTransient` | implicit Euler, finite volumes | fixed | `HeatConduction.*` |
| `thermal::solvePhaseChange` | explicit enthalpy method; a step above the stability limit is refused | fixed | `PhaseChange.*` |
| Acoustic FDTD, Yee | staggered leapfrog; a step beyond the Courant limit is refused | fixed | `FdtdStability.*`, `EmYee.*` |
| `coupling::evolveSystem` | committed steps of the coupled engine | fixed | `StateEvolution.*` |
| `atomistic::runNve` | velocity Verlet | fixed | `Atomistic.NveDynamics*` |

No integrator had error control, none accepted a general right-hand side, and each was
tied to its model. The magnetostrictive and piezoelectric harvesters are steady harmonic
(phasor) solutions without time integration.

### Nonlinear models

Constitutive models with state exist in the domains and are run as material-state studies:
J2 plasticity, scalar damage, a Zener solid, the Preisach magnetic hysteresis model
(`Plasticity.*`, `Damage.*`, `Viscoelasticity.*`, `Hysteresis.*`). They are material points
and quasi-static structures, not dynamic systems. The only nonlinear dynamic models were
the closed-form Duffing functions (harmonic-balance backbone and forced branches) and the
Mathieu Floquet multiplier of `oscillators/Nonlinear.h`.

### State space, control, estimation

None. No (A, B, C, D) representation, no controller, no observer or Kalman filter, no
setpoint. `oscillators::naturalModes` builds the first-order matrix internally for its
eigenvalues and does not expose it. The workflow engine (`automation/Workflow.h`) runs
steps once in order with conditions and for-each repetition: it has no loop that feeds a
result back. "Feedback" elsewhere means the fixed-point iteration of coupled participants.

### Sweeps, sensitivity, uncertainty

The optimization framework (`optimization::DesignEvaluator`, adapters registered in
`coupling/OptimizationRegistry`) offers grid sweeps, sampling, local and global
optimizers, `localSensitivity`, `responseCurves`, correlations and `assessRobustness`
(uniform or normal parameters; mean, mean plus sigma, worst case). The laboratory offers
error budgets and linear and Monte Carlo propagation (`laboratory/ErrorBudget.h`).

### Eigenvalue analysis

Generalized symmetric eigenpairs for finite elements (`mechanics::lowestEigenpairs`),
complex modes of lumped networks (`oscillators::naturalModes`), Hermitian Bloch problems.
No stability analysis of an equilibrium or a periodic response beyond the Mathieu
multiplier.

### Signal processing

`src/core/dsp`: FIR design and filtering, decimation and resampling, Welch spectra, cross
spectra and H1 transfer functions with coherence, `toneAmplitude`, FFT spectra with peak
search, the matrix-pencil pole identification and Lorentzian fits, delay estimation by
cross-correlation. No recursive (IIR) filter, no tracker that updates an estimate sample
by sample.

### Harvesters

`mechanics/PiezoelectricBeam.h`: a single-mode model of a piezoelectric cantilever with a
resistive load, `m x'' + c x' + k x + θ V = −m_f a`, `C V' + V/R = θ x'`, solved for a
steady harmonic base acceleration; it exposes its lumped mass, stiffness, damping,
coupling θ and capacitance (`MatterMechanics.UnimorphFrequenciesCouplingAndEnergyBalance`).
`mechanics/Magnetostrictive.h` is its magnetic counterpart, linear about the bias. The
architected-matter capability `harvester` evaluates the cantilever for a layer stack.
**No "REH-1" exists in the sources, examples or demonstrations**: the name appears only
in the requests of Prompt 33 (REQ-CHAT-20261128-114 and its parts), which had not been
implemented when this audit was made.

### Hardware

`experiments/Hardware.h` abstracts instruments; an output needs an `OutputAuthorization`
from a named operator inside `SafetyLimits`, is checked on every block, and an emergency
stop latches (`Experiments.OutputNeedsAnExplicitAuthorization*`). There is no closed-loop
output.

## 2. Capability matrix

| Capability the request names | State before | This milestone |
|---|---|---|
| Time-domain integration | implemented, tied to each model | **extended**: a general integrator module (`src/core/dynamics`) |
| Adaptive-step integration | missing | **added**: Dormand-Prince 5(4) (REQ-123) |
| Implicit, Newmark, generalized-α, symplectic for nonlinear dynamics | Newmark for linear finite elements only | **deferred**: no stiff model exists to verify one; stiffness is detected and reported |
| Nonlinear constitutive models | implemented for materials (plasticity, damage, hysteresis) | reused as they are; not duplicated |
| Nonlinear dynamic force elements | missing (closed-form Duffing only) | **added**: a component catalog on the lumped networks (REQ-123) |
| State-space representation | missing | **added**: the state model (REQ-123); linear (A, B, C, D) systems with REQ-127 |
| Differential-equation solvers | per model | **added** as above |
| Parameter sweeps | implemented for designs (optimization) | **extended**: nonlinear frequency and amplitude sweeps, up and down (REQ-124) |
| Eigenvalue analysis | implemented (modes) | **extended**: equilibrium eigenvalues, Floquet multipliers, continuation (REQ-124) |
| Coupled resonators | implemented, linear | **extended**: nonlinear coupling, energy transfer (REQ-125) |
| Signal filtering, spectral estimation | implemented (`dsp`) | reused by the resonance tracker (REQ-126) |
| Resonance tracking | missing | **added** (REQ-126) |
| Feedback or automation primitives | missing (workflows run once) | **added**: a control module (REQ-127) |
| Sensors, estimators, actuators as models | missing | **added** (REQ-127, REQ-128) |
| Sensitivity analysis, uncertainty propagation | implemented | reused through an optimization adapter (REQ-130) |
| Harvester | implemented, linear, steady harmonic | **extended** in the time domain with tuning and control (REQ-129) |
| Hardware output under control | not possible, by design | **not added**: control acts on models only; see section 5 |
| Distributed nonlinear structures (geometric nonlinearity, contact in finite elements) | missing | **deferred** |
| Hysteretic elements with internal state in dynamic models | missing | **deferred** |

## 3. Architecture

    src/core/dynamics      state model, integrators, excitation, (REQ-124) stability
          ^        ^
          |        |
    src/core/oscillators   src/core/control        (REQ-126..128)
    lumped networks,       trackers, controllers, estimators,
    nonlinear elements     sensor and actuator models, constraints
          ^        ^
          |        |
    src/core/coupling/AdaptiveStudies   study kinds; domain models as plants (harvester)
          ^
    src/core/services/AdaptiveServices  AdaptiveSystemsService
          ^
    automation API, Python client, MCP; the panel (REQ-131)

- **`dynamics`** has no physics: `StateModel` (variables with unit and role, `f`, `g`),
  `Integrator` (RK4, Dormand-Prince 5(4); diagnostics), `stepConvergence`, `Excitation`
  (scheduled carrier, tones, seeded broadband lines).
- **`oscillators::NonlinearNetwork`** is a `Network` plus elements of the catalog. It
  shares the linear model; `oscillators::integrate` for linear networks is unchanged
  because the accounting studies use its element flows.
- **`control`** acts on a `StateModel`. `tools/check_layering.py` forbids `dynamics` and
  `control` to include a physics domain, `coupling`, the experiment framework or the
  laboratory.
- **Studies** are JSON documents; a result repeats the complete study. New kinds are
  registered in `coupling/AdaptiveStudies` without changing the service contract.

## 4. How the request's sections are delivered

REQ-CHAT-20261128-123 holds the whole prompt; its parts are separate requests.

| Section of the prompt | Request |
|---|---|
| 1–3 mission, audit, nonlinear framework, Duffing; 13 numerical methods; 16 service | REQ-CHAT-20261128-123 |
| 4 nonlinear resonance, bifurcation, stability | REQ-CHAT-20261128-124 |
| 5 coupled resonators, energy transfer | REQ-CHAT-20261128-125 |
| 7 resonance tracking | REQ-CHAT-20261128-126 |
| 8 control, 9 sensors and estimation, 18 safety constraints | REQ-CHAT-20261128-127 |
| 6 adaptive physical systems, 11 adaptive structures | REQ-CHAT-20261128-128 |
| 10 adaptive harvester, 17 validation workflow | REQ-CHAT-20261128-129 |
| 12 joint optimization | REQ-CHAT-20261128-130 |
| 14 visualization, 15 workspace | REQ-CHAT-20261128-131 |
| 19 reference study, 20 demonstration, 21–24 | REQ-CHAT-20261128-132 |

## 5. Models only

A controller in this milestone is a model acting on a model. The control module cannot
include the instrument abstraction, and no study or service of this milestone calls
`startOutput`, a sweep instrument or a positioner. A simulated safety limit is a model
constraint; it is not a hardware safety function. Connecting a controller to an
instrument would need its own interface, its own safety review and its own request.
