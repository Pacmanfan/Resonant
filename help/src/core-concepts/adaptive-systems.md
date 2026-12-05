---
id: concepts.adaptive-systems
title: Adaptive Resonant Systems
category: Core Concepts
order: 39
status: available
summary: Nonlinear resonators, resonance tracking, feedback control and adaptive energy harvesting as studies of lumped models - response branches with their stability, a tracker with its uncertainty, a retuning loop with its energy cost, and net energy against a fixed baseline.
keywords: [nonlinear, Duffing, hysteresis, bifurcation, stability, phase portrait, Poincare, resonance tracking, feedback, controller, PID, actuator, sensor, adaptive, harvester, net energy, ARS-1, REH-1A]
related: [concepts.accounting, opt.functional-structures, concepts.sensors]
---

A resonator works well only near its resonance. When the excitation drifts,
a fixed resonator falls off its peak. **Adaptive Systems**
(**Panels > Adaptive Systems**) studies what can be done about it: a
nonlinear resonator that bends its own response, or a loop that measures the
excitation and retunes the resonator, and what that loop costs.

![The Adaptive Systems panel with the response of the adaptive resonator ARS-1 at a fixed tuning](../images/screenshots/adaptive-response.png)

Everything here is a **simulation of lumped models**: masses, springs,
dampers and transducers. No study measures anything, and no study drives a
hardware output.

## Run a study

1. Open `examples/adaptive/ars-1.resonant`, or start from nothing.
2. Choose a **Study kind**, or a study kept **In the project**.
3. **Example** fills in a small study of that kind that runs as it is.
4. Edit the study. It is JSON: the model, the excitation, and for the
   adaptive kinds the sensor, the tracker, the actuator and the loop.
5. **Run**. The status line says that the result is computed.
6. Choose a **View**. **Save** keeps the study in the project.

## Study kinds

| Kind | What it computes |
|---|---|
| Nonlinear transient | the motion of a nonlinear network in time, with its energy ledger; optionally a Poincaré section |
| Frequency sweep, amplitude sweep | stepped sweeps up and down, jumps, hysteresis, and the response branch with its stable and unstable parts |
| Stability | equilibria and their stability, periodic responses and their Floquet multipliers |
| Coupled resonators | the energy of each resonator and of the coupling over time; transfer and localization |
| Resonance tracking | the frequency of a signal over time, with uncertainty, quality and lock state |
| Closed loop, linear analysis | a controller around a plant with a sensor and an actuator; poles and margins of the linearized loop |
| Adaptive resonator | a resonator retuned by a loop, compared with the same resonator left alone |
| Tunable band gap | the gap of a locally resonant lattice as a tuning parameter changes |
| Adaptive harvester | a piezoelectric cantilever in several operating modes, compared on net energy |
| ARS-1 | the reference study: four designs under one changing excitation |

## Reading the views

- **Response curves.** The line is the stable response. Parts drawn as
  points are the linear prediction and the *unstable* part of the branch:
  a state the model has but the resonator does not stay on. Vertical
  markers are the folds where the response jumps.
- **Phase portrait.** Velocity against displacement. With a Poincaré
  section, one point per drive period: a single spot means the motion
  repeats with the drive.
- **Tracking.** Only estimates the tracker stands behind are drawn. Gaps
  are times without a valid estimate.
- **Energy.** Useful output, what the loop consumed, and the difference.

Views over time share one **Time**. Move the slider: the table lists every
signal at that moment, whichever view is plotted.

## Net energy is the verdict

An adaptive design is better only if it delivers more **net** energy:
what it generates minus what its sensor, electronics and actuator consume.
The studies report both and say which design wins. A loop that generates
more and nets less is reported as *not better*. With a steady excitation
there is nothing to follow, and the fixed resonator wins.

## ARS-1

The stored study **ARS-1** runs a cantilever harvester four ways - fixed,
passive nonlinear, actively tuned, and an adaptive array of three coupled
resonators - under one excitation that drifts, jumps and changes amplitude.
Its summary answers seven questions from the run's own numbers. The second
stored study adds sensitivity, the drift rate the loop can follow, and the
point where adaptation stops paying; it takes about a minute.

## Limits

- Lumped models only: no stress, strain or mode-shape display, and nothing
  shown in the 3D view.
- Stability statements are local: they hold near the response examined.
- The harvester's surroundings are a base acceleration; the acoustic field
  is not modelled.
- Nothing here has been compared with a measurement.
