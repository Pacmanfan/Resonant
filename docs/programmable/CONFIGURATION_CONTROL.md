# Configuration Planning, Optimization and Control

**Requirements:** `docs/requirements/programmable_structures.md` RES-PGM-031..034
**Decision:** ADR-000258
**Code:** `src/core/programmable/ConfigurationPlanning.h`, `src/core/coupling/ProgrammableControl.h`, `src/core/coupling/ProgrammableOptimization.h`
**Tests:** `tests/core/test_programmable_planning.cpp`
**Status:** current (stage 6 of Prompt 35)

## Optimization (adapter `programmable`)

| Binding | Kind | Meaning |
|---|---|---|
| `configuration` | categorical | the saved configuration a candidate starts from |
| `joint/<id>` | continuous | a driven joint's coordinate, within its limits |
| `connection/<id>` | categorical | a switchable connection's state |
| `material/<id>` | categorical | a component's material state |
| `service/<id>` | categorical | in service / stowed |

| Quantity | Definition |
|---|---|
| `valid` | 1 when the state passes `checkConfiguration` |
| `wave.transmission.<port>`, `wave.reflection`, `wave.absorption` | band means of the plane-wave network |
| `transition.energy`, `transition.time`, `transition.feasible` | from `transitionFrom`, planned and simulated |

Required constraints: `valid >= 1`; `transition.feasible >= 1` with a
transition. An invalid state is an invalid design (status `InvalidDesign`).
Objectives of the prompt map onto these quantities: maximize or minimize a
path's transmission, redirect towards a port, minimize reconfiguration energy
or time; structural objectives use the structural analyses
(`ProgrammableMechanics.h`) outside this adapter.

## Sequences

`planSequence(structure, from, to, evaluator, "energy" | "time" | "steps")`:
Dijkstra over the saved configurations, with edges the transitions the
evaluator (`coupling::transitionEvaluator`: plan + rigid-body simulation)
finds feasible. Energy: the drives' electrical input plus the stated switching
energies; time: the plan's duration plus the actuators' settling. The plan
lists the steps, every evaluated transition with its verdict, and the direct
transition's verdict.

## Supervisory selection

A `PerformanceMap` holds each configuration's computed objective over an
operating condition (`coupling::wavePerformanceMap`: transmission or
attenuation to a port over frequency). `runSupervisor` follows a recorded
estimate:

* the estimate is seen `latency` later;
* each available configuration is rated by its worst objective over
  estimate +- coverage x uncertainty (robust to the stated sensor uncertainty);
* it switches when the robust gain exceeds the hysteresis, after the minimum
  dwell, with no transition in progress, when the transition is feasible and
  within the energy budget, and while the safety monitor is normal;
* a fault or shutdown sends it to the fallback configuration.

## Gain scheduling

`checkGainSchedule` analyses one feedback loop (a force on one component, the
velocity of another, sampled, delayed, through an actuator model) on each
configuration's lumped network with the fixed gains and with the
configuration's scheduled gains. Zero gains are the passive fallback (the
structure's own modes). The analysis is the control module's
`pidLoopStability`: margins and the poles of the sampled linear loop; it says
nothing about saturation, rate limits or the plant's nonlinearity.

## Limitations

* Candidates are states of one design; the design's dimensions are not
  optimization variables here.
* The supervisor and the scheduler are logic over recorded signals; no
  hardware is driven.
* Transition-aware control during a transition (gains changing while the
  structure moves) is not modelled: the schedule applies per configuration.
