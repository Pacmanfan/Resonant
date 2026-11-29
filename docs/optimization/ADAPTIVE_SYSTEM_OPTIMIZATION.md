# Joint Physical and Control Optimization of Adaptive Systems

**Status:** current (REQ-CHAT-20261128-130, RES-ADS-026, RES-ADS-027, ADR-000244,
ADR-000214). Code: `src/core/coupling/AdaptiveOptimization`. The optimization framework
itself (algorithms, constraints, Pareto fronts, robust settings, persistence) is
`docs/requirements/optimization.md`; this page is the adapter `adaptive`.

## What is evaluated

Every candidate runs the complete `adaptive-resonator` study: the plant with its
transducer and tuning spring, the sensor, the tracker, the decision rule, the actuator
and its mechanism, under the study's environment. The quantities of a candidate are that
run's results. There is no reduced objective that is optimized in place of the coupled
system, and therefore no "optimum of a simplified model presented as the optimum of the
full one". The price is run time: one closed-loop simulation per candidate and scenario.

## Variables

Numbers of the study, addressed by JSON pointer. Only those the study contains are
offered, with suggested bounds around the study's value.

| Physical | Control |
|---|---|
| `/plant/units/i/mass`, `/stiffness`, `/damping`, `/cubic`, `/load`, `/coupling`, `/tuning/maximum` | `/loop/controlPeriod`, `/loop/deadbandHz`, `/loop/minimumConfidence`, `/loop/tracker/windowSeconds`, `/loop/tracker/updateSeconds`, `/loop/actuator/rateLimit`, `/loop/actuator/timeConstant`, `/loop/actuator/maximum`, `/loop/sensor/sampleRateHz` |

Structural choices — the mechanism, the tracking target, the number of resonators, the
controller's structure — are not variables: compare studies for those.

## Quantities (objectives and constraints)

`netEnergy`, `netAveragePower`, `grossEnergy`, `controlEnergy`, `absorbedEnergy`,
`trackingErrorRmsHz`, `timeInBandFraction`, `peakDisplacement`, `actuatorTravel`,
`saturatedTime`, `retunes`, `retunesImprovedFraction`, `ledgerResidual`.

| The request's objective | Here |
|---|---|
| maximum net useful energy, net average power | `netEnergy`, `netAveragePower` |
| maximum operating bandwidth | `timeInBandFraction` under a drifting or scenario environment |
| minimum response error | `trackingErrorRmsHz` |
| minimum control energy, actuator activity | `controlEnergy`, `actuatorTravel`, `retunes` |
| maximum robustness | the worst case over scenarios, or the framework's robust settings |
| multiobjective tradeoffs | the framework's Pareto ranking over several objectives |
| minimum peak stress; minimum settling time | **not available**: the lumped plant gives a displacement, not a stress; settling time belongs to the `closed-loop` study, which this adapter does not run |

| The request's constraint | Here |
|---|---|
| maximum displacement, energy consumption | `peakDisplacement`, `controlEnergy` |
| maximum tuning rate, actuator range | bounds on `/loop/actuator/rateLimit`, `/loop/actuator/maximum`; the model refuses a stroke beyond the tuning spring |
| maximum stress, strain, actuator force, control voltage, current; minimum stability margin; manufacturing | **not available** in this adapter |

A constraint is evaluated on the run's output. A combination the model refuses (an
actuator stroke beyond the spring's range, a tracker window too short for its band) is
reported as an invalid design with the model's own reason.

## Scenarios

    {"study": {...},
     "scenarios": [{"name": "steady", "environment": {...}},
                   {"name": "drift", "environment": {...}},
                   {"name": "drift, damped", "environment": {...}, "plant": {"units": [...]}}]}

With scenarios, every candidate runs in each. A scenario replaces the environment and may
patch the plant or the loop (JSON merge patch): frequency drift, another damping, a
material (stiffness) drift, sensor noise, a slower actuator, another excitation level.

| Quantity key | Meaning | Kind of optimization when used as the objective |
|---|---|---|
| `netEnergy` | the mean over the stated scenarios | scenario optimization |
| `netEnergy.worst` | the worst value over the stated scenarios (the smallest for a quantity to maximize, the largest for one to keep small) | worst-case optimization over that set |
| `netEnergy@drift` | the value in one scenario | — |

Neither the mean nor the worst case over a finite list is a probability, and no result
calls it one. **Probabilistic** evaluation — distributions of design variables, mean plus
sigma — is the framework's robust setting (`optimization/Robust.h`,
`docs/optimization/`), which states its distributions; it applies to this adapter as to
any other.

## Limits

A candidate is a simulation result: it has not been built or measured. The adapter runs
the `adaptive-resonator` study (one plant with its loop), not the five-mode comparison of
`adaptive-harvester`. Gradients are not provided. Run time grows with the number of
scenarios; the tests use nine candidates of a nine-second simulation.

Tests: `tests/core/test_adaptive_optimization.cpp`.
