# Adaptive Physical Systems: Tunable Resonators, Mechanisms and the Retuning Loop

**Status:** current (REQ-CHAT-20261128-128, RES-ADS-020..022, ADR-000244). Code:
`src/core/oscillators/TunableNetwork`, `src/core/mechanics/TuningMechanisms`,
`src/core/coupling/AdaptivePlant`, `AdaptiveLoop`. Study kinds: `adaptive-resonator`,
`tunable-bandgap`. Everything is a model; nothing drives hardware.

## Three kinds of adaptation

| Kind | What changes | Costs | Here |
|---|---|---|---|
| Passive | nothing is commanded: the plant's nonlinearity changes its response with amplitude | nothing to run | a cubic stiffness (a hardening resonance) |
| Active | an actuator changes a physical parameter | sensor, electronics, actuator, parametric work | the tuning spring behind an actuator and a mechanism |
| Computational | the controller changes a target or a mode; the structure is not changed | computation only | which resonance is placed on the estimate (`target`), and the supervisor's choice of the resonator to retune |

Results name the kind (`adaptation`). They are not interchangeable: a loop with the wrong
target tracks perfectly and gains nothing (see "When adaptation does not help").

## Tunable elements and the energy of tuning

A tunable spring has the stiffness `k(t) = base + u(t)` with `u` a control input, inside
`[minimum, maximum]`. A command outside the range makes the model's derivative
non-finite, and the integration stops with the time: the simulation does not continue on
a stiffness the element cannot have.

Changing the stiffness of a strained spring changes its energy:

    d(k x²/2) = k x v dt + (x²/2) dk

The second term is work done by whatever changes the stiffness: **parametric work**. The
ledger is

    external work + parametric work = Δ stored + dissipation

and closes to about 1e-6 in the tests. Checks: an instantaneous change at the turning
point costs Δk x²/2 and nothing at zero displacement; a free undamped oscillator tuned
slowly keeps E/ω (adiabatic invariance), so E grows as sqrt(k) and the difference is the
parametric work. A tunable damper stores nothing and only dissipates. **A tunable mass is
not provided**: moving mass changes momentum and needs a model of where it comes from.

## Mechanisms

| Mechanism | Law (`mechanics/TuningMechanisms`) | The loop's tuning spring adds | Range | Reference |
|---|---|---|---|---|
| `preload` | k = k0 (1 + T/P_E), P_E = π²EI/L², first mode of a pinned-pinned beam (`pinnedBeamPreload`) | k0 T/P_E (the resonator's own spring is k0) | `pinnedBeamPreload`: −min(f P_E, σ_allow A) ≤ T ≤ σ_allow A with f = 0.5 by default; f ≥ 1, or any range reaching the buckling load −P_E, is refused. In the loop: the tension actuator's range, refused when it reaches −P_E; a tuning spring does not go below zero, so the loop tensions only | the Rayleigh quotient of the mode shape by quadrature; in the loop, the run with the idealized input and the actuator in units of tension |
| `shunt` | k = k_sc + θ²/(C_p + C_s) | θ²/(C_p + C_s) (the resonator's own spring is k_sc) | C_s ≥ 0, between open circuit (C_s = 0) and short circuit (C_s → ∞): the relative frequency range is sqrt(k_oc/k_sc) − 1, about 2.5 % for θ²/(k_sc C_p) = 0.05; a negative shunt (an active circuit) is refused | time integration of the coupled equations |
| `idealized` | none | p, the actuator's output in N/m | the actuator's range | none: no mechanism is modelled, and every result says so |

**Not modelled:** clamped beams under preload, switched capacitor banks (a capacitor
connected at non-zero voltage dissipates C_p C_s V²/(2(C_p + C_s))), moved masses,
variable geometry, material-state tuning.

The actuator in front of a mechanism (`control::ActuatorModel`) has a range, a rate
limit, a first-order lag, backlash, and an energy account (holding power, power per unit
rate, a quadratic term). No parameter changes instantly or for free unless the study
asks for an actuator without limits, which is then labelled idealized.

## The loop

Every control period:

1. the sensor samples its signal (rate, noise, bias, quantization, latency, dropouts);
2. the tracker (`spectral-peak`, RES-ADS-012) estimates the excitation frequency with its
   uncertainty, confidence and lock state;
3. the estimate is compared with the resonance the plant has now;
4. an adjustment is made only if the estimate is valid, fresh (younger than 2.5 tracker
   updates), locked and confident enough, and the difference exceeds the dead band;
5. the stiffness that places the target resonance on the estimate becomes the command,
   limited to the mechanism's range (a limited command is recorded as saturated);
6. the actuator follows with its dynamics;
7. the plant responds;
8. when the actuator has arrived and the resonator has settled, the mean output power is
   compared with the mean before the adjustment: the event is `improved` or not.

Without a usable estimate the loop holds its last command and logs it; a sensor dropout
restarts the tracker and nothing is commanded on stale data. With several tunable
resonators and no named one, the supervisor retunes the resonator whose range contains
the target and whose resonance is nearest.

The loop tracks the *excitation* (the response frequency of a base accelerometer) and
sets the *resonance* itself: the two are different quantities
(`docs/physics/RESONANCE_TRACKING.md`).

## When adaptation does not help

The `adaptive-resonator` study also runs the same plant without the loop and states
whether the objective improved. Cases the tests fix:

- **Nothing to follow.** A steady excitation at the resonance: no adjustment is made, the
  sensor and electronics draw their power, and the net energy is lower than the fixed
  resonator's. Reported as "did NOT improve".
- **The wrong target.** A strongly coupled harvester (θ²/kC = 0.1) with its matched load
  resonates between its short-circuit and open-circuit frequencies. Placing the
  short-circuit resonance on the excitation tracks to 0.2 Hz and gains nothing; placing
  the mid resonance gains. Tracking error alone does not show this; the power comparison
  does.
- **Out of range.** A drift beyond the tuning range: the command saturates, the log says
  so, and the tracking error stays.
- **A slow actuator.** The tracking error grows as the rate limit falls behind the drift.
- **No signal.** Sensor noise above the excitation: no estimate is valid, nothing is
  commanded, the control energy is spent all the same.

## Adaptive structures

`tunable-bandgap`: a mass-in-mass lattice (`mechanics/LocallyResonantLattice`) whose
resonator stiffness is varied. For each stiffness the result gives the band gap from the
dispersion relation and the transmission of a finite chain at a probe frequency; inside
the gap the chain's attenuation follows the Bloch decay per cell. Tuning the resonators
moves the gap across the probe frequency and switches the chain between blocking and
passing it.

This is a **static parameter variation**: each stiffness is a separate steady
configuration. A stiffness changing in time, the mechanism that would change it and its
energy are not modelled for the lattice, and the result says so. Switchable inclusions,
variable inter-cell coupling, reconfigurable boundaries, adaptive waveguiding and
controlled localization are not implemented.
