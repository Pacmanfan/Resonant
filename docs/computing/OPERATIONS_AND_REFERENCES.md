# Operations and Their References

**Status:** current (REQ-CHAT-20261128-145, RES-PHC-017..020, ADR-000259). Prompt 36, sections 4, 5 and 6.
Code: `src/core/coupling/ComputingOperations.h`, `src/core/computing/References.h`.
Requirements: `docs/requirements/physical_computing.md`.

An operation of the task runs on a configuration end to end: the inputs are encoded on their
channels, the configuration's backend computes the physical response, the outputs are read, the
digital reference computes what the operation should give, and the two are compared. The
physical part and the reference carry their own computation records (RES-PHC-004): the physical
part is reduced-order (lumped, free field) or simulated (FDTD); the reference is digital.

| Operation | What the network does | Reference | What is compared |
|---|---|---|---|
| weighted combination | the encoded inputs excite their channels together; the output channel reads the combined response | sum w_i v_i | the output decoded on the first input's scale; the weights each input actually gets (a run with each input alone) |
| interference combination | the same at the operation's frequency; the combined field at a point | sum v_i (unit weights) | the decoded output; the combined field's intensity against the sum of the parts' |
| cancellation | two inputs meet at the output | v1 - v2 | the suppression in dB of the combined output against the first input alone |
| frequency-selective filter | the realized transfer function over a frequency grid | the second-order band-pass j f B / (f0^2 - f^2 + j f B) | centre, -3 dB bandwidth, normalized magnitude (relative RMS), phase at the peak, stop band at f0/2 and 2 f0 |
| band separation | each output's response at each band centre | the identity (ideal separation) | the separation matrix and the crosstalk in dB |
| delay | the group delay -d phi / d w of the realized transfer | the requested delay | the delay error |
| phase shift | the realized phase at the frequency | the requested phase | the phase error |
| linear transform | the transfer matrix the network realizes | the same matrix applied numerically | kept apart: a numerically applied matrix is arithmetic, not propagation |
| convolution | the response in time to a signal | the digital convolution of the signal with the network's own impulse response | relative RMS, correlation |
| correlation | the outputs in time | (none physical) | a hybrid result: the digital correlation of the measured outputs |
| feature extraction | the realized transfer of every output | the model's eigenvalues | peaks against the undamped natural frequencies |

## What a configuration realizes

A weighted combination does not get the weights it asks for; it gets the weights the physics
gives. Two sources at equal distances from the output point realize equal weights. A point
where the paths differ by half a wavelength realizes a weight of phase pi, with the ratio of the
two path lengths as its amplitude: the cancellation there is |1 - r1 / r2| deep and no deeper
(`ComputingOperations.InterferenceCombinesTheInputsWithTheWeightsTheGeometryRealizes`). The
result lists the requested and the realized weights side by side.

## Filters in frequency and in time

A single resonator read as a velocity is exactly the second-order band-pass: v / F =
j w / (k - m w^2 + j w c) is j f B / (f0^2 - f^2 + j f B) / c with B = c / (2 pi m)
(`ComputingOperations.ASingleResonatorIsTheSecondOrderBandPassItsReferenceDescribes`). Coupled
resonators, resonator arrays and Helmholtz networks give other shapes, and the comparison says how
far they are from the second-order reference.

The signal test sends synthetic test tones (stated as generated) through the network with the
Runge-Kutta integrator, skips fourteen time constants of the slowest mode, and reads every tone
over a window that holds a whole number of periods of all of them (so that they do not leak into
each other). The tones read must be the phasor prediction: an independent check of the time
integration against the frequency-domain solution. The sampled input is linearly interpolated
between samples, which lowers a tone by about (pi f / fs)^2 / 3; the result says so.

## Convolution and correlation

A linear time-invariant network convolves its input with its own impulse response: that is what
it physically does. The convolution operation therefore compares the network's response in time
with the digital convolution of the same input with the network's impulse response (the free
response to a unit impulse on the input). The kernel is the network's; an arbitrary kernel is
not something the network can be asked to apply. The comparison holds for a linear response from
rest with the band resolved by the sample rate.

No physical correlator is claimed. A correlation of two outputs is computed digitally from the
outputs: a hybrid result, labelled "digital analysis of physical measurements".

## Energy and sensitivity

Every run reports the energy of its physical part: the supplied power and the dissipation by
mechanism for harmonic runs, the integrator's ledger for time-domain runs. A sensitivity study
perturbs each physical parameter of the device by 1 % (through the configuration) and reports
the normalized change of the run's headline result. A resonator's centre frequency answers
+1/2 to its stiffness and -1/2 to its mass, as f0 = sqrt(k/m) / 2 pi says.

## Limitations

- These runs read their outputs ideally; the sensor chain (noise, bandwidth, quantization,
  calibration) of `MEASUREMENT_AND_DECODING.md` is applied by the reference application and the
  laboratory stages.
- Combinations decode amplitude-encoded inputs on steady carriers of one frequency.
- Threshold, hysteretic memory and other nonlinear operations are not executed by the linear
  backends; they are refused, not approximated (REQ-CHAT-20261128-148 adds them).
