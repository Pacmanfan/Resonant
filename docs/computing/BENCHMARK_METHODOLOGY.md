# Benchmark Methodology: Physical Computation Against Its Digital Reference

**Status:** current (REQ-CHAT-20261128-147, RES-PHC-025..030, ADR-000259). Prompt 36, sections 10 and 11.
Code: `src/core/coupling/ComputingBenchmark.h`. Requirements: `docs/requirements/physical_computing.md`.

A benchmark is part of a design: the operations it runs, the configurations it runs them on, the
metrics it reports, its operating conditions, its system boundary, its repeats and its seed.
`runBenchmark` reports, for every operation and configuration:

## References

| Reference | Available when |
|---|---|
| analytical | the operation's catalog entry offers a closed form |
| digital | the operation has a conventional numerical routine (`computing/References.h`) |
| simulated | always: the configuration's backend, with its computation class and solver named |
| experimental | measured datasets are recorded for the configuration (the laboratory, REQ-CHAT-20261128-151); otherwise "none", stated |

## Accuracy, noise and repeatability

The accuracy is the run's own comparison with its reference (absolute, relative, RMS, relative
RMS, amplitude and phase errors, correlation). For an operation with a decoded value, the
physical output is then measured through the design's readout of its output channel - the sensor
model of `MEASUREMENT_AND_DECODING.md` - with the noise model's sensor, phase, timing and
quantization terms added to the sensor's own, repeated with independent seeds:

| Figure | Definition |
|---|---|
| repeatability | the standard deviation of the decoded values over the repeats |
| predicted deviation | sqrt(2/N) sigma times the decoding factor (sigma the noise plus quantization per sample, N the readout window's samples) |
| normalized error | abs(mean - reference) / U with U = 2 sigma |
| output SNR | 20 log10(abs(decoded) / repeatability) |
| input SNR | per input with excitation noise: 20 log10(A / sqrt 2 / sigma_in) |
| excitation deviation | the input noise propagated through the realized transfer over the readout window |

## Robustness

Component tolerances and coupling variation - the uncertainty model's parameters (normal or
uniform, relative spreads) and the noise model's component spreads - are propagated by seeded
Monte Carlo through complete runs (the headline's mean, deviation, 95 % interval and range) and by
the linear estimate sqrt(sum (S_i sigma_i)^2) |h| from the normalized sensitivities S_i. For a
resonator's centre f0 = sqrt(k/m) / 2 pi, a 1 % stiffness spread and a 0.5 % uniform mass spread
give sigma_f / f0 = sqrt((0.01/2)^2 + (0.005/sqrt 3/2)^2) by both
(`ComputingBenchmark.TolerancesAndTheEnvironmentPropagateThroughTheModel`).

An environment source of the noise model (a parameter changing at a stated rate per unit of a
condition) is evaluated at both ends of the benchmark's condition span (for example a temperature
range); the headline's drift is reported. A perturbation of each input by one percent of its
range gives the input sensitivity.

## Distinguishable states

From the repeatability sigma over the output's range, the benchmark reports how many equally
spaced levels can be read with the nearest-level rule at a target error probability:
P = 2 (1 - 1/L) Q(spacing / 2 sigma) per reading. The figure names its noise model (Gaussian with
the measured deviation) and its decision rule, and it is a practical number from the simulated
readout - never a Shannon capacity, never a substitute for a measurement on hardware.

## Cost and the system boundary

| Figure | How it is obtained |
|---|---|
| latency | the network's settling to the operation's tolerance (tau ln(1/tolerance)), the longest propagation path, the readout window and the sensors' latency; decoding time is not counted |
| throughput | 1 / latency |
| energy per operation | the physical network's supplied power over the operation time, plus every component the boundary includes, each only with a stated figure and its source (a power over the operation time, or an energy) |
| size | the largest source-to-point distance (field devices), the cavities' volume (Helmholtz networks); not stated for lumped mechanical models |
| hardware complexity | nodes, couplings, inputs, outputs, sensors, converters |
| calibration burden | calibration profiles and channel calibrations, a readout window each |
| readout overhead | sensors and the readout window |
| reconfiguration overhead | the transition cost between consecutive configurations of the benchmark (`PROGRAMMABLE_TOPOLOGIES.md`) |

The boundary is explicit. A component the boundary includes without a figure is listed as
missing, and the boundary is then incomplete. A comparison with a digital system is made only
when the benchmark states that system's latency, power and source and the physical boundary is
complete; otherwise the benchmark says that no speed or energy comparison is made. The energy of a
physical resonator alone is never compared with a complete digital system.

## Limitations

- The noisy readout is applied to operations with a decoded value (the combinations); filters and
  feature extraction report their accuracy and robustness.
- Noise is white and Gaussian; the excitation noise's effect is propagated analytically.
- Every figure is computed by the models or taken from a stated source: nothing here was measured.
