# Dynamic and adaptive physical computing

**Status:** current (REQ-CHAT-20261128-166, RES-PHC-087, ADR-000314, building on ADR-000244). Prompt 37
section 12. Code: `src/core/coupling/ComputingAdaptive.{h,cpp}`, the request kind `adaptive`. Tests:
`tests/core/test_computing_adaptive.cpp`.

A programmed mechanical network can change its configuration in response to measured inputs or
operating conditions. The existing adaptive-systems parts are reused: the sensor model
(`control::Sensor`), the resonance tracker (`control::ResonanceTracker`) and the three kinds of
adaptation of ADR-000244.

## Three kinds of adaptation

| Kind | Here |
|---|---|
| passive: the material responds by itself | absent: the implemented mechanisms (a shunted piezoelectric layer) are linear; the material does not change with the stimulus |
| active: sensors and controls change the material state | the shunts across the cells' electrodes switched by the controller |
| computational: a digital controller analyses measurements and selects a configuration | the tracker's estimate and the nearest-peak selection |

A digital controller is never counted as physical computation: a run with a controller is labelled
**hybrid**, with a physical record (the network, reduced-order) and a digital record (the sensing,
tracking and selection, acting on synthetic measurements). Without a controller (`"controller":
"none"`) nothing adapts and the record is the physical one.

## The run

The drive is a tone on an input channel whose frequency follows a stated schedule (piecewise linear
`[time, frequency]` points; its phase is the integral of the frequency). The network is integrated in
time (Runge-Kutta, at least fifty steps per period of the highest frequency) control period by
control period:

1. **Sensing**: the sensor samples the input force (`"sensing": "input"`, the operating condition) or
   the network's output (`"output"`, which closes the loop through the network), with its stated
   noise (seeded).
2. **State estimation**: the tracker estimates the frequency with its uncertainty, confidence and lock
   state. The material state is the commanded one (a shunt switches at once); no material-state sensor
   is modelled.
3. **Configuration selection**: among the candidate configurations - which must differ only in their
   material states, so that every switch is a change the materials make - the one whose computed
   largest response lies nearest the estimate, when the estimate is valid (and locked, by default),
   the gain exceeds the hysteresis and the dwell has passed. This is resonance tracking by material
   state control.
4. **Switching**: the stiffnesses jump with a continuous state; the parametric work of the jump,
   1/2 x^T (K_to - K_from) x, and the stored energy before and after are recorded with the state.

## Assessment

| Item | How |
|---|---|
| lock detection | the tracker's lock (time to lock, losses) and the loop's: locked, and the configuration in place is the one nearest the estimate |
| settling time | after each switch, the end of the last drive period whose output peak lies outside the tolerance band around the selected configuration's phasor amplitude at the drive |
| switching overhead | the cells switched, the stated energy per cell, the time spent settling (unavailable for computation), the tracker's latency |
| adaptation latency | from each change of the drive's frequency to the selection of the candidate nearest the new frequency |
| control stability | stated sufficient criteria - the dwell at least ln(1 / tol) / sigma_min (each transient decays before the next switch), the hysteresis at least twice the estimates' largest uncertainty (noise cannot toggle the selection) - and the reversals counted; not a proof |
| benefit | the mean per-period output peak against the best single configuration held throughout (both simulated from rest) and against the phasor amplitude of the configuration nearest the drive at every moment |

## Limitations

- Mechanical lumped networks only: an acoustic network is not integrated through its switches.
- The candidates differ only in their material states (shunts); a resistive shunt (frequency
  dependent) is not a candidate.
- The switch is ideal and its energy a stated figure per cell; the shunt circuit is not modelled.
- Stability is assessed by stated criteria and the run's own reversals, not proven.
- No hardware: the sensor is a model, its measurements synthetic; nothing was built or measured.
