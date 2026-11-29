# WORK-000047: Nonlinear resonance analysis: sweeps, stability and bifurcations

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-4-nonlinear-resonance-analysis-req-chat-20261128-124.md
**Requirements:** RES-ADS-007, RES-ADS-008, RES-ADS-009
**Decision:** ADR-000244
**Evidence:** VER-000046
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T004429-3861906

## Scope

Prompt 34, section 4 (nonlinear resonance analysis): frequency and amplitude
sweeps up and down, hysteresis and jumps, the comparison with the linear
prediction, multiple response branches with their stability, a staged
bifurcation analysis with continuation, and stability analysis of equilibria
and periodic responses, stated as local.

## Implementation

- **`src/core/dynamics/Stability.{h,cpp}`** (new): the Jacobian by central
  differences; equilibria by Newton's method with their eigenvalues and
  classification; following an equilibrium over a parameter with Hopf and
  real-eigenvalue changes; periodic responses by shooting with the monodromy
  matrix and Floquet multipliers; limit cycles with their period;
  pseudo-arclength continuation of periodic responses with fold, period-doubling
  and Neimark-Sacker detection, each reported with its evidence.
- **`src/core/oscillators/NonlinearResponse.{h,cpp}`** (new): stepped sweeps
  over frequency and force, jumps, hysteresis, the linear prediction, the
  response curve by continuation, the equilibria of a network.
- **`src/core/oscillators/NonlinearNetwork.{h,cpp}`**: `drivenField`, the driven
  network as a right-hand side with its work arrays allocated once.
- **`src/core/coupling/AdaptiveResponseStudies.cpp`** (new): the study kinds
  `nonlinear-frequency-sweep`, `nonlinear-amplitude-sweep` and `stability`.
- **`src/core/coupling/AdaptiveStudySupport.h`** (new) and `AdaptiveStudies.cpp`:
  the helpers and the transient setup shared by the study kinds; kinds are
  registered by the file that implements them.

## Tests

- `Stability.*` (5): a double well's eigenvalues; a Hopf bifurcation and a
  real crossing; the van der Pol limit cycle against its perturbation series;
  the Mathieu tongue's period-doubling edges; the unstable Duffing response
  found by shooting, with Liouville's formula.
- `NonlinearResponse.*` (5): hysteresis between the harmonic-balance folds;
  the branch through its two saddle-nodes, hardening and softening; the
  amplitude sweep; the linear oscillator; a snap-through element and the
  pendulum's equilibria.
- `AdaptiveResponseStudies.*` (3): the three study kinds and their refusals.
- `ReferenceResults.*`: three entries in the catalog `adaptive`.

## Regression impact and documentation

- **Regression impact.** New files; `AdaptiveStudies.cpp` is reorganized
  without a change of the `nonlinear-transient` kind (its tests are unchanged).
- **Limitations, stated in `IMPLEMENTATION_STATUS.md` and the guide.** Sweeps
  reach only stable responses; continuation follows one branch (no branch
  switching, no isolated branches); stability statements are local; no global
  stability, basins of attraction or chaos measures; lumped networks only.
- **Documentation.** `docs/physics/NONLINEAR_RESONANCE.md` (new);
  `docs/requirements/adaptive_systems.md` RES-ADS-007..009;
  `docs/verification/REFERENCE_RESULTS.md`; `IMPLEMENTATION_STATUS.md`;
  `docs/README.md`; `requirements.txt`.

## Traceability

REQ-CHAT-20261128-124 -> RES-ADS-007, RES-ADS-008, RES-ADS-009 -> WORK-000047 -> evidence (pending)

## Transitions

- 2026-11-29T05:22:43.622744+00:00 created in active by agent-dev-20261128212947-2eb3fe
- 2026-11-29T05:53:19.120372+00:00 active -> completed by agent-dev-20261128212947-2eb3fe
