# Reconfiguration Mechanics: Actuators, Transitions, Energy and Scheduling

**Requirements:** `docs/requirements/programmable_structures.md` RES-PGM-015..020
**Decision:** ADR-000258
**Code:** `src/core/programmable` (`Actuation.h`, `TransitionPlanning.h`, `Scheduling.h`), `src/core/coupling/ProgrammableTransitions.h`
**Tests:** `tests/core/test_programmable_transitions.cpp`
**Status:** current (stage 3 of Prompt 35)

## Actuators

An actuator mechanism (`kind: actuator`) names its model and states its
characteristic; nothing is assumed.

| Model | Drives | Required | Optional |
|---|---|---|---|
| `linear` | a prismatic joint | maxForce (N), maxSpeed (m/s), maxAcceleration (m/s^2), efficiency | regeneration, holdingPower (W), standbyPower (W), continuousForce (N rms), timeConstant (s), backlash (m), switchTime, switchEnergy |
| `rotary` | a revolute joint | maxForce (N m), maxSpeed (rad/s), maxAcceleration (rad/s^2), efficiency | as above, in N m and rad |
| `switch` | connections, material states | switchTime (s), switchEnergy (J) | holdingPower, standbyPower |

The command behaviour is the control module's `ActuatorModel` (Milestone 34):
the joint's limits as its saturation, maxSpeed as its rate limit, the time
constant as its lag, the backlash as its play. Manual (`kind: manual`) and
material (`kind: material`) mechanisms have no model: their changes are
idealized; a stated `switchTime` / `switchEnergy` in their parameters is used
and named as stated. A transition with a manual motion is simulated as
kinematic: the planned path, with no force, work, energy or mount transient
claimed for it.

## The plan

```text
release   connections ending less engaged; material changes     (switching times; one item at a time per mechanism)
motion    driven joints, trapezoidal / triangular profiles        (within speed and acceleration; synchronized or sequential)
engage    connections ending more engaged; service changes        (switching times)
```

Engagement order: disconnected < contact < compliant < controlled < rigid. A
trapezoid of stroke d, speed v and acceleration a lasts d / v + v / a; when
d < v^2 / a it is a triangle of 2 sqrt(d / a). Synchronized motions are
stretched to the longest one (the peak speed solves d = v (T - v / a)).

## The mechanics

Fidelity `dynamic (rigid bodies)`.

* Motion: the plan's command for each actuated joint through its
  `control::Actuator` (exact over each step); passive joints of closed loops
  solved at every sample (continuation from the previous one); passive joints
  of open chains held (they must be: see feasibility).
* Mass matrix: M(q) = sum over bodies of m Jv^T Jv + Jw^T (R I_c R^T) Jw, with
  the Jacobians of the bodies' centres of mass from the joint tree.
* Generalized forces: Q = d/dt(M qdot) - dT/dq + dV/dq + friction + damping,
  V = - sum m g . p_c + sum k (gap - rest)^2 / 2 over compliant connections,
  friction F_c tanh(qdot / 1 um/s) + b qdot per joint, connection damping
  c (d gap / dt) grad(gap). Differences of the sampled motion give qdot, qddot
  and d/dt(M qdot); dT/dq and dV/dq are central differences.
* Closed loops: Q is projected onto the driven joints, tau = S^T Q with
  S = [I; -Phi_p^+ Phi_d] from the closure equations' Jacobian (ideal
  constraints do no work).
* Energy: the work of the actuators, the changes of kinetic, gravitational
  and elastic energy, friction and damping losses; the residual of the
  balance is reported (the differencing error, below 0.1 % in the tests).
* Electrical: motoring power / efficiency + holding power over the
  transition; braking power x regeneration returned; the rest is the drive
  loss. Stored energy (gravitational, elastic) and dissipated energy (friction,
  damping, drive loss, impacts) are kept apart.

## Feasibility

Every reason is reported; the structure moves only through a feasible result.

| Check | Failing when |
|---|---|
| force / torque | the peak exceeds maxForce |
| speed, acceleration | the motion needs more than the limits (the plan respects them; a lag can exceed them) |
| thermal | the rms force exceeds continuousForce (when stated) |
| path | an intersection, a clearance or envelope violation, a joint limit or an unclosed loop along the followed motion (`checkPath` between 60 sampled states) |
| latched connections | a connection rigid during the motion is strained by more than 1 um |
| passive joints | an open-chain passive joint needs more than its friction to stay put (forward dynamics of free joints is not modelled) |
| completion | the actuators do not settle within 1 um (or rad) and 1e-4 /s of the target within the time-out |

## Transients

* Engagements wait for the actuators to settle: a latch then engages at zero
  relative velocity (no impact). The switching rules of
  `JOINTS_AND_CONNECTIONS.md` give the impact loss, released and supplied
  energy of each switch from the sampled extension and relative velocity
  (reduced mass of the two components themselves).
* A base on compliant mounts: rigid in the dynamics; afterwards its lumped
  network (moving state, along the drive's axis) is integrated under the
  drive's reaction (staged, one-way approximation, labelled): peak base
  displacement and residual vibration energy after the transition.

## Scheduling

Triggers: time; a named signal (measured condition, resonance estimate,
controller output, available energy) `>`, `<`, `inside` or `outside` a
threshold or band for a hold time; a user command. A transition starts only
when the transition model gives its duration (feasible), no other transition
is in progress and the minimum dwell has passed; a safety monitor in fault or
shutdown sends the structure to its fallback configuration and holds every
other transition. Refusals are recorded once per reason. The scheduler is logic
over recorded signals and drives no hardware.

## Limitations

* Rigid components: no elastic deformation during the transition; the mount
  transient is one-way.
* No forward dynamics of free passive joints; no impact dynamics of contacts
  during the motion (a contact that separates is reported).
* No time-dependent wave field during a transition: wave results belong to
  configurations (stage 5).
* Actuator characteristics are stated numbers: no motor, amplifier or thermal
  model stands behind them.
