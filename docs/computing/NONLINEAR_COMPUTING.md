# Nonlinear Physical Computing

**Status:** current (REQ-CHAT-20261128-148, RES-PHC-031..035, ADR-000259). Prompt 36, section 8.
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
