# Electric Bell — Validation

**Requirements:** `docs/requirements/electric_bell.md` RES-BELL-016, -017 (REQ-CHAT-20261128-064)
**Code:** `src/core/coupling/ElectricBellValidation.{h,cpp}`
**Tests:** `tests/core/test_bell_validation.cpp`, and the tests named per model below

No measurement of a real device exists. Every reference here is a closed
form, a characteristic equation solved in the test, or a second formulation
of the same problem. Nothing below is a comparison with an experiment.

## The validation report

`validateBell` computes the report for any design. For the reference
configuration (224 Hz, 36 kΩ, reduced-order unless stated):

| Check | Kind | Reference | Expected | Computed | Error | Tolerance |
|---|---|---|---|---|---|---|
| forced response | analytical | scalar closed form of one mode with the load | 19.7707 µm | 19.7707 µm | < 1e-15 | 1e-9 |
| free decay of the damped resonator | analytical | E(t + N T_d)/E(t) = exp(−2ζω_n N T_d), N = 8, ζ = 0.0100 (structural and radiation) | 0.365118 | 0.365118 | 1.4e-9 | 1e-6 |
| charge on shorted electrodes | analytical | Q = θx | 31.797 nC | 31.797 nC | < 1e-15 | 1e-9 |
| open-circuit voltage | analytical | V = θx/C | 0.61755 V | 0.61755 V | 2e-16 | 1e-9 |
| open against short resonance | analytical | √(1 + k²) with the damped peaks' corrections | 1.02287 | 1.02287 | 8e-11 | 1e-5 |
| power in the resistor | analytical | \|V\|²/2R against ½ Re(v* θ V) | 2.90058 µW | 2.90058 µW | 1e-16 | 1e-9 |
| reciprocity of load and radiation | independent | I λ²/2π from the separate force and resistance | 1.80832 mW | 1.80832 mW | 2e-16 | 1e-9 |
| steady-state balance | conservation | input = radiated + structural + load | 0 | 8e-17 | — | 1e-9 |
| partitioned against direct coupling | independent | staggered iteration, Aitken relaxation | 19.7707 µm | 19.7707 µm | 5e-11 | 1e-7 |
| spatial resolution of the face's load | convergence | 32 × 8 against 16 × 4 Gauss points | 19.7707 µm | 19.7707 µm | 2e-15 | 1e-6 |
| modal truncation | convergence | four modes against three | 25.045 µm | 25.066 µm | 8e-4 | 1e-2 |
| time against frequency domain | independent | steady amplitude of the transient | 19.7707 µm | 19.7695 µm | 6e-5 | 2e-3 |
| transient balance | conservation | work = losses + load + stored | 0 | 1.2e-8 | — | 1e-6 |
| time-step refinement | convergence | residual ratio on halving the step ≥ 16 | 16 | 357 | — | ratio ≥ 12 |

Notes:
- The partitioned iteration needs 30 sweeps with relaxation. Unrelaxed, its
  spectral radius is 1.63 at this operating point: it would diverge, and a
  diverging run is refused.
- The modal tip deflection (25 µm) differs from the lumped one (19.8 µm)
  because the two models resonate 1.5 % apart and both are driven at 224 Hz.
  At their own resonances they agree (see the response tests).
- The energy residual falls faster than fourth order between 50 and 100
  steps per period; the check requires at least fourth order.
- The free decay is integrated in time with the design's own mass,
  stiffness and damping and compared with the closed form; N damped periods
  apart the energy ratio is exact, so what remains is the integration error.
- Mesh refinement does not apply: the reduced-order and modal resonators have
  no mesh, and the report says so. The spatially resolved resonator is
  compared with them separately (REQ-CHAT-20261128-065).
- A check that does not apply to a design (no resistor, no electrical state,
  an attenuating medium, no mesh) is listed as not applicable with the
  reason.

## References of each model

| Model | Reference | Test |
|---|---|---|
| source field | power through spheres 2πA²/ρc and a third of it; velocity against a finite difference | `AcousticExcitation.*` |
| pressure load | closed-form uniform force; oblique wave against a trapezoid sum; near source against a midpoint sum | `AcousticLoading.*` |
| load with radiation | largest absorption cross-section λ²/2π, λ²/4π | `AcousticLoading.AMatchedResonatorAbsorbsTheLargestCrossSectionOfASimpleSource` |
| beam modes | roots of 1 + cos x cosh x = 0; tip-mass and root-spring equations; Σ1/k_n → L³/3EI | `BeamModes.*` |
| modal transducer | lumped model; strain node at s = 0.2165 | `ModalHarvester.*` |
| ceramics | published stress-charge tables; condensation of the stress-free strains | `PiezoelectricMaterials.*` |
| load circuit | RC curve; rectified voltage (I₀ − 2ωC_pV_d)R/(ωC_pR + π/2) | `LoadCircuit.*` |
| transduction | single-mode closed form; moving-coil damping (Bl)²/(R_c + R_l); partitioned iteration | `Transduction.*` |
| the chain | written out by hand; transient against harmonic | `ElectricBellResponse.*` |
| ledger | the accounting framework's conservation check | `ElectricBellAccounting.*` |

## What is not validated

- Agreement with a physical device: none has been measured.
- The fluid's added mass (estimated, not applied) and a finite baffle.
- The narrow-beam assumption for a wide strip: the spatially resolved model
  quantifies it (REQ-CHAT-20261128-065).
