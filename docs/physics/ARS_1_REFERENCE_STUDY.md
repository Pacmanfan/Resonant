# ARS-1: adaptive resonance under variable excitation

**Requirements:** RES-ADS-030..032 (`docs/requirements/adaptive_systems.md`).
**Decision:** ADR-000244.
**Code:** `src/core/coupling/AdaptiveReferenceStudy.cpp` (the study kind `ars-1`).
**Example:** `examples/adaptive/ars-1.resonant`.

ARS-1 is the reference study of the adaptive-systems milestone. It is a
study kind of the application: every number it reports is computed when it
runs. This document describes what it computes and how to read it; it
quotes no result, because a quoted number would not be the application's.

**The study is a simulation of lumped models. It contains no measurement
and is not experimentally validated.**

## The harvester

REH-1A, the piezoelectric cantilever of the harvester tests (steel 0.5 mm
under PZT-5A 0.2 mm, 40 mm × 10 mm, a 2 g tip mass, damping ratio 0.01,
its matched resistive load), as one mode with its electromechanical
coupling. REH-1 of Prompt 33 is not part of this application; the baseline
is this existing model.

| Case | Model |
|---|---|
| A — fixed linear | the cantilever as it is |
| B — passive nonlinear | with a hardening cubic stiffness: 30 % of the linear restoring force at the fixed harvester's resonant amplitude |
| C — actively tuned | with a tuning stiffness of ±25 %, a base accelerometer, the spectral-peak tracker and the retuning loop |
| D — adaptive array | three resonators of the same total material, tuned apart, joined by coupling springs (2 % of a resonator's stiffness by default), with the loop and its supervisor |

Case D is a coupled array: its coupling springs are part of the model, and
the study refuses a coupling of zero.

## The environment

One base-acceleration record for all cases, defined by the duration *T*,
the short-circuit frequency *f₀* and the drift fraction *d* (default 5 %):

| Time | Excitation |
|---|---|
| 0 … *T*/6 | steady at *f₀*, full amplitude |
| *T*/6 … *T*/2 | a linear drift to *f₀*(1 + *d*) |
| *T*/2 … 2*T*/3 | steady |
| at 2*T*/3 | within 20 ms: the frequency to *f₀*(1 − 0.4 *d*), the amplitude to 60 % |
| 2*T*/3 … *T* | steady |

plus a seeded broadband component of 2 % of the amplitude (RMS) between
0.5 *f₀* and 2 *f₀*. The definition is repeated in the result.

## What is reported

For each case: the RMS distance between resonance and excitation, the peak
displacement, the useful (gross electrical) energy, the control energy by
term (sensor, electronics, standby, actuator, supplied parametric work),
the net energy, the fraction of time inside the operating band, the number
of adjustments, losses of lock, time at an actuator limit and the residual
of the energy ledger. The table's numbers are the cases' own metrics.

**Peak stress is not computed** (the lumped model gives the tip
displacement) and the table carries no number for it.

At depth `full` the study adds:

- **Sensitivity.** The four cases again with the damping × 0.8 and × 1.25,
  the stiffness × 0.98 and × 1.02, and the sensor noise × 5, one at a time,
  with the range of each case's net energy. This is a sensitivity over a
  stated finite set, not a probability distribution.
- **Drift rate.** The same drift span covered in shorter and shorter times.
  A rate counts as followed when the mean distance between resonance and
  excitation during the drift stays within the dead band plus two
  mechanical half-power half-widths.
- **Break-even.** Drift spans from zero up to the nominal one without the
  abrupt change, for the smallest span at which the tuned harvester nets
  more than the fixed one; and the control power above which it nets less
  at the nominal span (its gross gain per second).

## The seven questions

The result's `answers` are sentences built from the run's numbers:

1. *Does nonlinear behaviour improve performance?* Net energy of B against A.
2. *Does active tuning improve performance?* Net energy of C against A.
3. *What is the energy cost of adaptation?* The control energy of C, by term
   and as a share of its gross output.
4. *Does the controller remain stable under changing conditions?* What the
   simulated record shows: adjustments, losses of lock, time in saturation,
   the ledger's residual. The retuning loop is a sampled decision rule with
   a dead band; no linear stability margin is computed for it, and nothing
   is claimed beyond the conditions simulated.
5. *How quickly can the system follow frequency drift?* The fastest of the
   drift rates tried that met the criterion (depth `full`).
6. *Is the adaptive design better than the passive baseline?* C and D
   against A, on net energy, each stated either way.
7. *When does adaptation cease to be worthwhile?* The break-even drift span
   and control power (depth `full`).

Each answer follows the numbers whichever way they fall. A loop that costs
more than it gains gives "no" for questions 2 and 6; the tests run such a
case.

## Running it

- Adaptive Systems panel: kind *ARS-1*, **Example**, **Run**; or open
  `examples/adaptive/ars-1.resonant`, whose stored studies are ARS-1 at
  both depths.
- Automation: `RunAdaptiveStudy` with `{"kind": "ars-1", "depth": "full"}`.

Depth `cases` runs four simulations, depth `full` about forty. The result
repeats the complete configuration, the environment and the seed; the same
study gives the same numbers.

## Limits

- Lumped models; one mode per resonator; a resistive load; no storage.
- The acoustic field is not modelled: the base acceleration is the
  environment.
- Peak stress is not computed.
- The tuning mechanism is an idealized stiffness actuator with a lag, a
  rate limit and a holding power.
- Stability is judged from the simulated record.
- The sweeps try a finite set of rates and spans; the answers to questions
  5 and 7 are bounded by that set.
- No measured data: nothing here is validated against an experiment.
