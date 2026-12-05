# Demonstration N: The Resonant Pendulum

**Requirements:** RES-ADS-033..036 (`docs/requirements/adaptive_systems.md`).
**Decision:** ADR-000300. **Request:** REQ-CHAT-20261128-053 (Prompt 29, step 21).
**Profile:** `demos/profiles/demo-n-resonant-pendulum.json`; **sequence:**
`demos/sequences/demo-n-resonant-pendulum.json`; **project:**
`examples/mechanics/i-resonant-pendulum.resonant`.

Two pendulums hang side by side, clamped on one thin steel rod that runs
between two bearings. The rod's piece between the clamps twists when the two
pendulums are at different angles: that twist is the **only** coupling, and it
is the coupling the model has. The demonstration shows the owner's ten steps in
order - the geometry, the initial state, the excitation, the motion, the coupled
response, the energy transfer, resonance, phase-space trajectories, damping and
the energy dissipation - animated in the viewport from the calculated motion,
with time-series and phase-space plots, energy curves, a resonance curve and
tables. It is a **simulation**: every number is computed in the run, nothing is
measured.

Run it: **Demo Studio > N. The Resonant Pendulum**, or
`resonant --run-demo demo-n-resonant-pendulum` (add `--demo-video` to record it).

## The apparatus and the model

The project extension `resonantPendulum` holds the apparatus
(`{"version": 1, "apparatus": {...}}`):

| Field | Example | Meaning |
|---|---|---|
| `length` | 0.5 m | the rod's axis to the sphere's centre |
| `bobRadius` | 25 mm | a solid sphere |
| `spacing` | 0.3 m | between the clamps: the rod's twisting length |
| `rodDiameter` | 1.8 mm | the torsion rod |
| `pivotHeight` | 0.7 m | drawing only |
| `bobMaterial`, `rodMaterial`, `airMaterial` | `mat-steel`, `mat-steel`, `mat-air` | ids in the project's library |
| `dragCoefficient` | 0.47 | a sphere in the subcritical range (handbook) |
| `releaseAngle` | 0.3 rad | pendulum 1 held there, pendulum 2 held hanging, both let go at t = 0 |
| `pivotDamping` | 0.01 N m s/rad | the damper at each pivot (damped and driven scenes) |
| `driveTorque` | 0.022 N m | the torque on pendulum 1's pivot (driven scenes) |
| `freeDuration`, `drivenDuration`, `dampedDuration` | 40, 60, 60 s | the runs |
| `sweepFromHz`, `sweepToHz`, `sweepPoints` | 0.6, 0.9 Hz, 121 | the resonance sweep |
| `samplesPerSecond` | 60 | stored samples (the integration step is finer) |

The model (`coupling/ResonantPendulum`) is a nonlinear lumped network with two
angle coordinates:

    m L² θ₁'' + c θ₁' + c₂ θ₁'|θ₁'| + m g L sin θ₁ + κ (θ₁ − θ₂) = τ(t)
    m L² θ₂'' + c θ₂' + c₂ θ₂'|θ₂'| + m g L sin θ₂ + κ (θ₂ − θ₁) = 0

| Parameter | From | Example value |
|---|---|---|
| m | the sphere's volume times the steel's density | 514 g |
| κ | G J / s, G = E / (2 (1 + ν)) of the steel, J = π d⁴ / 32 | 0.266 N m/rad |
| m g L | the gravity torque's slope at rest (the model keeps m g L sin θ) | 2.52 N m/rad |
| c₂ | ρ_air C_d (π r²) L³ / 2 | 6.9e-5 N m s² |
| c | the apparatus | 0.01 N m s/rad |

The losses (c, c₂) are switched on only in the damped and driven runs; τ(t) only
in the driven runs. The rod's twist is exact for an elastic rod: it is not a
small-angle stand-in for a spring between the spheres.

## What is calculated

| Run or analysis | What it is | Values of the example (re-derived in each run) |
|---|---|---|
| modes | the network linearized about rest; closed forms √(g/L)/2π and √(g/L + 2κ/(mL²))/2π | 0.70485 Hz and 0.77579 Hz, equal to the closed forms; beat period 14.10 s |
| `free` | pendulum 1 released, no losses, 40 s | 99.75 % of the energy on pendulum 2 at 6.78 s (half a beat period: 7.05 s); exchange period 14.23 s; ledger residual 7e-9 |
| `in-phase`, `anti-phase` | each mode on its own, half the release angle each, 20 s | the rod never twisted in the in-phase run; its period the exact elliptic-integral pendulum period |
| `damped` | the release with dampers and drag, 60 s | of 125 mJ: 123 mJ to the dampers, 0.58 mJ to the air, 1.2 mJ still swinging; residual 7e-10 |
| sweep | stepped-sine steady states of the torque on pendulum 1 | peaks at 0.7025 Hz (both together, 10° apart) and 0.775 Hz (opposite, 170° apart), 14° and 13° swing |
| steady states at the peaks | the drive's mean power against the dissipation | 12.1 mW each way at the lower peak, 11.7 mW at the upper; balance within 2e-5 |
| `driven-in-phase`, `driven-anti-phase` | the build-up from rest at each peak, 60 s | ledgers close within 5e-10 |

The integration is fourth-order Runge-Kutta at 1/240 of the faster mode's
period, with the ledger's work integrals on the same stages
(`oscillators::integrate`). The whole calculation takes about five seconds and
starts in the background when the project opens.

## The scenes

| # | Scene | Shown in the viewport | Overlay |
|---|---|---|---|
| 1 | The apparatus | the frame, the rod, the clamps, the arms and the spheres at rest; an orbit | the model's values and their sources |
| 2 | The initial state | pendulum 1 held aside | the energy in the raised sphere and in the twisted rod |
| 3 | The excitation | the release | the angles from t = 0; "no force after the release" |
| 4 | The motion | the swing, markers on each sphere's path | the angles against time |
| 5 | The coupled response | the in-phase mode, the anti-phase mode, then the release again | the modes and their closed forms, the beat period |
| 6 | Energy transfer | the release, closer | the ledger's energies; the transfer table and the residual |
| 7 | Resonance | at rest during the sweep, then the build-up at each peak with the drive's arc | the resonance curve drawn as the sweep advances; peaks, phases, power balance |
| 8 | Phase space | the release | the phase portraits with the current state, and the angles |
| 9 | Damping | the dampers at the pivots | the loss parameters; the damped swing |
| 10 | Energy dissipation | the damped release | the ledger by mechanism and its residual; the inward spirals |

Every part is drawn at its true size. The rod (1.8 mm) is drawn with its axis as
a line and its twist as ticks turned by the rod's angle along its free piece;
the spheres' trajectories are the calculated samples with a marker every tenth
of a second. Between stored samples the angle is the cubic through the stored
angles and rates.

## Checks in every run

The profile's verification criteria are evaluated on the `prepare` step's
numbers: the in-phase mode within 1e-4 Hz of its closed form, the anti-phase
mode near 0.776 Hz, at least 95 % transferred, the transfer within 10 % of half
the beat period, no rod energy in the in-phase mode, each resonance peak near
its mode, the steady power balance within 0.1 %, and every ledger within 1e-6.
`tests/core/test_resonant_pendulum.cpp` adds independent references (the
elliptic-integral period, energies recomputed from the states, quadratures of
the dissipated power, a densely stored run for the interpolation).

## What it does not claim

- The coupling is the rod's twist only: no shared swinging support, no air
  between the spheres, no bearing friction. The rod's inertia is neglected.
- The spheres are point masses on massless arms (the sphere's own inertia is
  0.1 % of m L²); the arms' drag is neglected.
- The dampers are viscous; the drag coefficient is a constant handbook value
  with no added mass or wake memory.
- The drive is a prescribed torque. The modes are those of the network
  linearized about rest; at finite amplitude the pendulum's frequency falls.
- Nothing is measured: the materials are the library's illustrative values.
