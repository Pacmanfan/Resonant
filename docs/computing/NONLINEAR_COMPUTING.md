# Nonlinear Physical Computing

**Status:** current (REQ-CHAT-20261128-148, RES-PHC-031..035, ADR-000259; extended by REQ-CHAT-20261128-169, RES-PHC-088..093, ADR-000318). Prompt 36, section 8; Prompt 37, section 8.
Code: `src/core/coupling/ComputingNonlinear.h`; the nonlinear elements, integrators and
stability analysis of Prompt 34 (`docs/physics/NONLINEAR_DYNAMICS.md`).
Requirements: `docs/requirements/physical_computing.md`.

Nonlinearity does not by itself compute anything. This page describes the one nonlinear
mechanism the application executes as an operation - a snap-through (bistable) element used as
a threshold and as a memory - and the characterization that has to come first.

## The model

A device of the backend `mechanical.nonlinear-network` is a lumped mechanical network (masses,
mass-spring resonators, springs, dampers) with **polynomial springs**: f = k1 x + k2 x^2 + k3 x^3 +
k5 x^5 between two nodes or to the ground. With k1 < 0 and k3 > 0 the element has two wells at
+-sqrt(|k1|/k3) and a barrier between them: a buckled beam, a snap-through dome. The polynomial is
a truncated expansion, valid only over the displacements it was derived for; contact, impact and
distributed modes are not modelled.

## States, loop, threshold

| Result | How it is obtained | Closed form it is checked against |
|---|---|---|
| stable states and barriers | `dynamics::findEquilibrium` from guesses across the wells; eigenvalues and classification | wells +-sqrt(|k1|/k3); a well's eigenvalues -c/2m +- j sqrt(2|k1|/m - (c/2m)^2); the barrier a saddle |
| quasi-static loop | a force ramp 0 -> +F -> 0 -> -F -> 0, two hundred well periods per leg; the force at each change of state | the static switching force 2|k1|/3 sqrt(|k1|/3k3) of a symmetric double well, within 5 % |
| pulse threshold | the smallest Hann pulse (ten well periods long) that moves the network out of its first state, by bisection | near the static force (within 10 %): a pulse is not quasi-static |
| sensitivity | the pulse threshold's change under +1 % of each mass and element coefficient | +3/2 to |k1| and -1/2 to k3, as the static force scales |
| noise tolerance | the switching probability against the pulse level with seeded force noise | 0 well below the threshold, 1 well above it |
| initial-state dependence | the state reached from a grid of initial displacements and velocities | both wells are reached |

## Operations

- **threshold**: each input amplitude is a force pulse applied to the network at rest in its
  first state; the state it settles in is the output (0 or 1), compared with a digital threshold at
  the stated level. The run also reports the threshold the pulse actually realizes.
- **hysteretic memory**: the pulses are applied one after another, each from the state the
  previous one left; compared with a digital set-reset register (+level sets, -level resets). Small
  pulses of either sign leave the state alone: the element remembers.

## Chaos

Driven periodically, a double well can respond chaotically. The largest Lyapunov exponent is
estimated from two neighbouring trajectories, renormalized every drive period. For the
Duffing-Holmes oscillator x'' + 0.3 x' - x + x^3 = g cos 1.2 t (Guckenheimer and Holmes) it is
positive at g = 0.5 (chaotic) and negative at g = 0.2 (a periodic orbit inside one well). A chaotic
result carries its prediction horizon - for how long a state known to 1e-8 of its scale is
predicted to 1e-2 - and is not reproducible from its initial state beyond it. A chaotic response is
reported as such; it is not offered as a computational resource.

## Limitations

- One switching coordinate read as the nearest stable state; pulses of one shape.
- The noise is white force noise held over a fiftieth of the pulse; trial counts are finite and stated.
- Only the largest Lyapunov exponent is estimated; no Poincare-section or dimension analysis.

## Nonlinear physical processing (Prompt 37, REQ-CHAT-20261128-169)

**Status:** current (RES-PHC-088..093, ADR-000318). Code: `src/core/coupling/ComputingNonlinearResponse.{h,cpp}`,
the request kind `nonlinear-response`. Tests: `tests/core/test_computing_nonlinear_response.cpp`.

The request characterizes any configuration of the nonlinear network as a processing system, on the
existing nonlinear dynamics (stepped-sine sweeps, jumps and hysteresis of `oscillators/NonlinearResponse`,
the Duffing harmonic balance of `oscillators/Nonlinear`, steady states, Lyapunov exponents):

| Item | How | Reference |
|---|---|---|
| nonlinear resonators, amplitude-dependent frequency response | sweeps up and down at each drive level from the rest state; first harmonic, distortion, jumps, hysteresis band, peak and its shift | for one coordinate with a cubic spring, the first harmonic balance [(k - m w^2 + 3/4 k3 A^2)^2 + (c w)^2] A^2 = F^2: every steady amplitude, the band of three, the backbone |
| bistability, hysteresis | the band where the up and down sweeps differ; the responses reached from rest and from a large state there | the harmonic balance's lowest and highest stable amplitudes |
| nonlinear transfer, operating range | an amplitude sweep up and down at one frequency: gain, departure from the linearized gain, distortion, jumps; the largest drive within the tolerance | the linearized gain |K - w^2 M + j w C|^-1 and the harmonic balance |
| coupled oscillators, mode interactions | per level, the peak nearest each linearized mode, its shift and each coordinate's share | the linearized modes about the rest state |
| stability | every reached response holds still over the convergence window (attracting); the unstable response is never reached by integration | the harmonic balance's middle amplitude (Duffing) |
| repeatability, noise tolerance | the upper response under seeded force noise for fifty periods, then without: kept or lost, the spread | - |
| sensitivity | the steady amplitude under +1 % of each polynomial coefficient | the harmonic balance differentiated the same way |
| deterministic or chaotic | the largest Lyapunov exponent under the top drive | the Duffing-Holmes oscillator (above) |
| threshold behaviour | the operations threshold and hysteretic memory (above) | the static switching force |

### The register of nonlinear operations

| Operation | Status | Why |
|---|---|---|
| threshold | implemented | a bistable element's state after a pulse; a digital threshold; the switching force's closed form |
| hysteretic memory | implemented | the same element pulse after pulse; a digital set-reset register |
| amplitude-dependent frequency response | characterized | measured against the harmonic balance; not an operation: its result depends on the sweep's direction and the state before |
| nonlinear transfer | characterized | the operating range of linear operation |
| amplitude discrimination by a jump | not supported | in the three-amplitude band one input has two outputs |
| frequency mixing, harmonic generation as computation | not supported | no operation uses them; the distortion is reported, not computed with |
| logic from coupled bistable elements | not supported | no established model of fan-out, restoration and timing here |
| reservoir or chaotic computing | not supported | complexity is not a capability: no training, reference or validation |
| stochastic resonance | not supported | no rate model or reference |

### Nonlinear programmable processing

A nonlinear network may carry programmable elements (RES-PHC-093): the shunted strips of a
field-programmable region as a linear spring in parallel with a snap-through element. The material
state sets the element's net linear stiffness k1 + k_strips, so the wells sqrt(|k1 + k_strips| / k3)
and the static switching force 2 |k1 + k_strips| / 3 sqrt(|k1 + k_strips| / 3 k3) follow the shunt:
open strips (stiffer) make the barrier lower than short-circuited ones. Operations run through
`runProgrammedOperation` and characterizations on the resolved network, each reporting its material
state; a pulse between the two states' thresholds switches the element in one state and not in the
other - a nonlinear operation whose result a material state decides.

### Limitations (Prompt 37)

- Polynomial restoring forces: a truncated expansion, valid over the displacements it was derived for.
- Sweeps reach only attracting responses; isolated branches are not found; the harmonic balance is the
  reference for one coordinate with a cubic spring only.
- Internal resonances and nonlinear normal modes beyond the swept peaks are not analysed.
- The strips are quasi-static at material points (RES-PHC-060); a resistive shunt (frequency dependent)
  has no network for a time-domain nonlinear run.
- Noise is white force noise; trial counts are finite and stated. Nothing is measured.
