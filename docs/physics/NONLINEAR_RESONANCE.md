# Nonlinear Resonance, Stability and Bifurcations

**Status:** current (REQ-CHAT-20261128-124, RES-ADS-007..009, ADR-000244). Builds on
`docs/physics/NONLINEAR_DYNAMICS.md` (models, integration). Everything here is computed
on lumped models; nothing is measured.

A linear frequency-response curve has one amplitude per frequency. A nonlinear resonator
can have several, and which one it shows depends on how it got there. This guide says
what the application computes about that, by which method, and what each result does and
does not establish.

## Three views of one response

| View | Method | Establishes | Does not establish |
|---|---|---|---|
| Sweeps (up, down) | time integration, point after point, each from the previous point's final state | the stable response a slow sweep reaches; hysteresis; where it jumps | unstable responses; why it jumped; responses not reached from this history |
| Linear prediction | the network without its nonlinear elements (phasor solution) | what a linear model would predict | anything about the nonlinear system |
| Branch | pseudo-arclength continuation of the periodic response (shooting), with Floquet multipliers | every periodic response on the followed branch, stable or not; bifurcations with their evidence | isolated branches; branches born at a bifurcation; non-periodic responses |

`nonlinear-frequency-sweep` and `nonlinear-amplitude-sweep` studies return all three in
one result, so that they can be drawn together (`curves.up`, `curves.down`,
`curves.linear`, `curves.branch` with `stable` per point).

The steady state is never assumed unique. A sweep point that did not settle within its
period limit is marked `converged: false` and counted in a warning.

## Sweeps, jumps and hysteresis

A sweep steps the frequency (or the force) and waits at each point until the first
harmonic holds still (`NONLINEAR_DYNAMICS.md`, "Steady state"). The next point starts from
the state the previous one ended in, as in a laboratory sweep that is slow against the
transient.

- **Hysteresis:** the interval of the swept parameter where the up and the down sweep
  differ by more than 2 % of the amplitude, and the area between them.
- **Jump:** an amplitude change between two neighbouring sweep points by more than a
  factor 1.3 that is also more than four times the changes next to it. A jump is reported
  as *an observation of the sweep, not a bifurcation classification*: its position is
  known only to the sweep's resolution, and a coarse sweep can show a jump where the
  response is merely steep.

## Stability

**Equilibria** (`stability` study; `dynamics::findEquilibrium`): Newton's method on the
unforced equations from each guess; the eigenvalues of the Jacobian (central differences)
give the classification: stable or unstable node or focus, saddle, or *inconclusive* when
an eigenvalue's real part is zero (an undamped oscillator: the linearization does not
decide). Only the equilibria reached from the guesses are listed.

**Periodic responses** (`dynamics::periodicOrbit`, `floquet`): the response is the fixed
point of the flow over one drive period, found by Newton's method (shooting). The
eigenvalues of the monodromy matrix, computed by central differences of the flow, are
the Floquet multipliers. The response is stable when all lie inside the unit circle.
Shooting also converges to unstable responses, which time integration never reaches: the
middle branch of the Duffing oscillator is found this way, with a real multiplier above
one.

**Limit cycles** of autonomous systems (`dynamics::limitCycle`): the period is an unknown
fixed by a phase condition; one multiplier is 1 (a shift along the orbit) and is left out
of the verdict.

**Scope.** Every stability statement here is *local*: it holds for the linearization about
the solution. It does not give the size of the basin of attraction, and a locally stable
response can be left by a large disturbance. The results carry this sentence
(`stabilityScope`). Global stability (Lyapunov functions) and basins of attraction are
not computed.

## Bifurcations

A bifurcation is listed only with the evidence computed for it:

| Kind | Evidence required |
|---|---|
| `saddle-node` (fold) | the branch turns back in the parameter (d parameter / d arclength changes sign) **and** the largest real multiplier crosses +1 between the neighbouring points |
| `turning-point` | the branch turns back, but the multiplier crossing was not seen: not classified |
| `period-doubling` | a real multiplier crosses −1 |
| `neimark-sacker` | a complex pair of multipliers crosses the unit circle |
| `multiplier-through-plus-one` | a real multiplier crosses +1 without a turning point (symmetry breaking or transcritical; not decided) |
| `hopf` (equilibria, `dynamics::followEquilibrium`) | a complex pair of eigenvalues crosses the imaginary axis; a real eigenvalue through zero is reported as `real-eigenvalue` and not classified further |

The fold's position is refined by bisection on the arclength; the others are interpolated
between the two neighbouring branch points.

**Continuation** follows `G(x, λ) = flow_T(x; λ) − x = 0` in scaled variables with a
tangent predictor and a Newton corrector on the bordered system, with step control. It
starts from the response time integration reaches from rest at the start of the range.

**Not provided:** switching to the branches that emerge at a bifurcation (the
period-doubled response, the torus, the asymmetric responses); isolated response
branches (isolas); chaos measures (Lyapunov exponents); bifurcations of the nonlinear
finite-element models.

## References the implementation is checked against

| Result | Independent reference |
|---|---|
| Jump frequencies of the hardening and softening Duffing oscillator; fold forces | the folds of the harmonic-balance cubic (`oscillators::duffingResponse`), within 1 % |
| Sweep amplitudes on each branch | the harmonic-balance amplitudes, within 2 % |
| Stability of the three Duffing responses | the middle-branch rule of harmonic balance; Liouville's formula, the product of the multipliers = exp(−c T / m) |
| Equilibria of a double well | eigenvalues (−c ± sqrt(c² + 4k))/2 and (−c ± i sqrt(8k − c²))/2 |
| Hopf bifurcation, limit cycle | the van der Pol oscillator: bifurcation at μ = 0 with ω = 1; period 2π(1 + μ²/16), amplitude 2, multiplier exp(−μT) |
| Period doubling | the first Mathieu tongue: edges 2ω0 ± 2 sqrt((hω0/4)² − (ζω0)²) to first order, and the bisection of RES-RSN-010 |
| Linear oscillator | one stable branch, no jump, no hysteresis; multipliers of magnitude exp(−cT/2m) |

Tests: `tests/core/test_stability.cpp`, `test_nonlinear_response.cpp`,
`test_adaptive_response_studies.cpp`.

## Example

    {"kind": "nonlinear-frequency-sweep",
     "model": {"type": "duffing", "mass": 1, "damping": 0.05, "stiffness": 1, "cubic": 0.5},
     "force": 0.08,
     "frequencyHz": {"from": 0.127, "to": 0.255, "points": 41},
     "tolerance": 1e-4}

The result has a jump down near 0.20 Hz in the up sweep, a jump up near 0.18 Hz in the
down sweep, hysteresis between them, and a branch with two saddle-nodes at those
frequencies whose part in between is unstable.
