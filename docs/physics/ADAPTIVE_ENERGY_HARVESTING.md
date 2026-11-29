# REH-1A: Adaptive Resonant Energy Harvesting

**Status:** current (REQ-CHAT-20261128-129, RES-ADS-023..025, ADR-000244). Code:
`src/core/coupling/AdaptivePlant`, `AdaptiveLoop`, `AdaptiveHarvester`. Study kind:
`adaptive-harvester`. Simulation only: no measurement, no hardware.

## What REH-1A is, and is not

REH-1A is the piezoelectric cantilever harvester the application already models
(`mechanics/PiezoelectricBeam.h`, `docs/physics/ENERGY_CONVERSION.md`) with the ability
to change its resonance. **REH-1, the harvester of Prompt 33, is not part of the
application.** The baseline is therefore stated with every result: a cantilever of steel
0.5 mm under PZT-5A 0.2 mm (d31 = −171 pC/N, relative permittivity 1700), 40 mm × 10 mm,
a 2 g tip mass, damping ratio 0.01, with a resistive load matched at the short-circuit
frequency: 127.7 Hz short circuit, 129.9 Hz open circuit, θ²/(kC) = 0.035, 91 µW at
2 m/s².

The prompt's pathway is acoustic → mechanical → piezoelectric → electrical. **The
acoustic stage is not modelled here.** The base acceleration it would cause is the given
environment.

## Equations

    m x'' + c x' + (k + u) x + α x³ + θ V + Σ kc (x − x_j) = −m_f a(t)
    C V' + V/R = θ x'

`x` relative to the base, `a(t)` the base acceleration, `u` the tuning spring's
stiffness, `V` the voltage across the load. For α = 0, u = 0 and a harmonic base motion
the time integration settles on the existing phasor solution: displacement, voltage,
load power and input power within 0.2 %.

## Modes

| Mode | Model | Adaptation |
|---|---|---|
| `fixed` | the cantilever with its matched load | none |
| `passive-nonlinear` | plus a cubic stiffness | passive |
| `active` | plus a tuning spring retuned by the loop | active |
| `multi-resonator` | N cantilevers of 1/N the width each, resonances spread over a band | none |
| `adaptive-multi` | the array with every resonator tunable and a supervisor | active, with a computational choice |

An array's resonators each have 1/N of the mass, stiffness, damping, coupling and
capacitance and N times the load: the same total material as the single harvester. The
array is described as coupled only when coupling springs are given; otherwise it is N
resonators on a common base.

## Net useful energy

    E_net = η_conditioning · E_gross − E_control
    E_control = E_sensor + E_electronics + E_standby + E_actuator + E_parametric,supplied

| Term | Definition |
|---|---|
| gross | ∫ V²/R dt over all loads |
| sensor, electronics, standby | their powers × the time the loop is on |
| actuator | the actuator model's account: holding power, power per unit rate, quadratic term |
| parametric, supplied | the positive part of the parametric work per control period; work the actuator receives back is not credited |

The **boundary** — which terms count, and the conditioning efficiency — is part of the
study and is written into the result. Excluding the sensor and electronics can turn a
loss into a gain; the result shows which boundary was used.

A mode is better than the fixed baseline only on **net** energy. The result's verdicts
say one of three things per mode: it delivers more net energy; it generates more gross
energy *but not more net energy* because its control consumption exceeds its gain; or it
is not better.

## What the reference run shows

Drift from the resonance to 6 % above it in 8 s, 2 m/s², 12 s, sensor 2 µW, electronics
3 µW, actuator holding 1 µW:

| Mode | Gross (mJ) | Control (mJ) | Net (mJ) |
|---|---|---|---|
| fixed | 0.43 | 0 | 0.43 |
| passive-nonlinear | 0.54 | 0 | 0.54 |
| active | 0.97 | 0.07 | 0.90 |
| multi-resonator (3) | 0.55 | 0 | 0.55 |
| adaptive-multi (3) | 0.68 | 0.10 | 0.59 |

(`AdaptiveHarvester.TheModesAreComparedOnNetEnergyUnderOneEnvironment`; the numbers come
from the run, not from this table.) Under the same drift with a sensor and electronics
drawing 150 µW, the tuned harvester still generates more and nets less than the fixed
one, and the study says so. Under a steady excitation at the resonance neither the
hardening nor the tuned harvester beats the fixed one.

## Limits

One mode per resonator; a resistive load (no rectifier, no switched or synchronized
extraction, no storage element); linear piezoelectric coupling; **peak stress is not
computed** (the lumped model gives the tip displacement, which is reported); the tuning
mechanism of the reference runs is an idealized stiffness actuator (a capacitive shunt's
real range, a few percent in frequency, is available as `mechanism: shunt`); material
property drift is a stiffness drift only; damping changes are compared by running the
study with different damping.
