# P. The Adaptive Resonator: presenter notes

Every curve is computed during the run. Say so, and say that it is a simulation of lumped models.

## Steps

1. **Open the adaptive-systems example** (`open-project`): A resonator answers strongly at one frequency. This demonstration asks what happens when the world does not stay at that frequency.
2. **The Adaptive Systems panel** (`workspace`)
3. **Scene 1 - the fixed resonator: its frequency response at small amplitude** (`run`): First, a conventional resonator, driven gently.
4. **The response follows the linear prediction** (`show`): Swept up and swept down, the response is the same curve, and it lies on the linear prediction.
5. **Scene 2 - nonlinear behaviour: the response as the excitation grows** (`run`): Now the drive grows. The spring stiffens as it stretches.
6. **Amplitude over force above the linear resonance** (`show`): The amplitude no longer grows in proportion to the force. At one force it jumps to a larger response: a hardening resonator.
7. **Scene 3 - hysteresis: sweeps up and down in frequency** (`run`): Sweep the frequency up, then down.
8. **Two stable branches and the unstable one between the folds** (`show`): Going up, the response stays on the upper branch and falls off late. Coming down, it jumps up early. Between the two folds there are two stable responses, and an unstable one the resonator never stays on, drawn as points.
9. **Scene 4 - a changing environment: the excitation drifts** (`run`): A harvester on a vibrating base. The excitation frequency drifts upwards.
10. **The excitation leaves the fixed resonance** (`show`): The fixed harvester's resonance stays where it was built. The excitation moves away from it, and the output falls.
11. **Scene 5 - resonance tracking: a sensor and a frequency estimate** (`run`): To follow the excitation we must first measure it. A sensor signal, with noise, goes to a tracker.
12. **The estimated frequency with the model's truth** (`show`): The estimate follows the true frequency. Where the tracker cannot stand behind a number, it gives none.
13. **Signal quality and confidence** (`show`): Each estimate carries its signal-to-noise ratio and a confidence. The loop acts only on estimates it can trust.
14. **Scene 6 - feedback control: the loop is switched on** (`run`): Now the loop is closed: tracker, decision, actuator.
15. **The command and the actuator's state** (`show`): The controller commands a new stiffness. The actuator follows with its own lag and its rate limit.
16. **Scene 7 - physical adaptation: the resonance moves** (`show`): This is the physical change: the resonance of the structure itself moves. Each marker is one adjustment, checked afterwards against the output it produced.
17. **Scene 8 - adaptive performance: the output while following** (`show`): The tuned resonator stays on its peak while the excitation drifts.
18. **Scene 9 - energy accounting: gross output, control consumption, net** (`show`): Following is not free. The sensor, the electronics and the actuator consume energy. What counts is the net: generated minus consumed.
19. **Scene 10 - the engineering conclusion: four designs under one environment** (`run`): Finally, four designs under the same changing excitation: fixed, passive nonlinear, actively tuned, and an adaptive array.
20. **Net energy of the four cases** (`show`): The comparison is on net energy, and the answers in the summary are built from these numbers, whichever way they fall.
21. **Write the reference study's result into the run folder** (`export`): The complete result, with its configuration and seed, is written next to the run's manifest.
22. **Adaptation helps when the excitation moves by more than the resonator's bandwidth and the loop costs less than it gains. With a steady excitation or a costly loop, the fixed resonator wins. All of it was simulated; nothing was measured.** (`pause`)

## The story

- **problem**: A resonator works only near its resonance, and real excitations drift.
- **configure**: A nonlinear oscillator, then a piezoelectric cantilever harvester with a sensor, a tracker, an actuator and a retuning loop (stored studies of the example project).
- **calculate**: Response branches with their stability, a tracked frequency with its uncertainty, a closed retuning loop with its energy ledger, and four designs under one changing excitation.
- **meaning**: Nonlinearity bends the response; a loop can move the resonance itself; both have conditions under which they help.
- **inspect**: The response curves, the tracked frequency, the command and actuator, the resonance over time, gross, control and net energy.
- **value**: A design decision on net energy, with the cost of adaptation counted.
- **assumptions**: Lumped models, one mode per resonator, an idealized tuning actuator, a base acceleration as the environment; simulated, not measured.

## Limitations

- lumped models: nothing is shown in the 3D view, and there is no field, stress or mode-shape display
- plots are the application's line plot; unstable branches are drawn as points
- the tuning mechanism is an idealized stiffness actuator
- simulated data only: no measurement, not experimentally validated
- the cinematic camera has nothing to frame: the demonstration is plots and numbers
