# Benchmark Methodology: Physical Computation Against Its Digital Reference

**Status:** current (REQ-CHAT-20261128-147, RES-PHC-025..030, ADR-000259; REQ-CHAT-20261128-168, RES-PHC-069..071, ADR-000302). Prompt 36, sections 10 and 11; Prompt 37, sections 13 and 14.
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

Each reference carries its provenance (`referenceProvenance` of a result row): the analytical and
digital references the routine that computes them (`computing::References` with its version) and
the design's declared references of the operation; the simulated output its backend, what produced
it and its fidelity label; the experimental output the measured datasets with their labels, digests
and sources. No physical computation in this application has been measured, so every experimental
reference today reads: none exist, and none is invented or synthesized in its place.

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
readout - never a Shannon capacity, never a substitute for a measurement on hardware. The output's
dynamic range, 20 log10(range / sigma), is reported with it.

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
when the benchmark states that system's latency, power and source, the components its figures
cover (`conditions.digitalSystem.boundary`), the physical boundary is complete, and both boundaries
cover the same components besides the computing element on each side (the network; the processor,
`computation`). Otherwise the benchmark gives the reason and compares nothing: an incomplete
boundary, digital figures that do not say what they cover, boundaries that differ (both sides are
named), or a physical boundary that counts the passive network alone - whose energy is never
compared with a digital system. A comparison reports the latency, throughput and energy ratios of
the stated figures; it is not a verdict that either system is better.

    "conditions": {"digitalSystem": {"latency": 1e-3, "power": 2.0, "source": "...",
                                     "boundary": ["excitation", "computation"]}},
    "boundary": {"included": ["excitation"], "figures": {"excitation": {"value": 1.0, "unit": "W", "source": "..."}}}

## Programmed devices

`runBenchmark(design, workspace, request)` benchmarks a design whose devices are programmed by
material states (Prompt 37): the material configuration is resolved through the materials'
workspace first - a frequency-dependent state (a resistive shunt) at the benchmark's condition
`frequencyHz` only - and the benchmark then runs on the resolved networks. Each row carries its
configuration's material state (its key, the control conditions, the programmed chain); a
configuration whose state has no network there is reported as not run, with the reason. Without the
materials a programmed configuration does not run.

## Numerical integrity

With `"integrity": true` the benchmark adds, for each configuration, the checks of
`NUMERICAL_INTEGRITY.md`: convergence, time step, frequency resolution, boundary, mesh, dispersion,
energy conservation, phase accuracy, coupling stability, settling, sampling and material state,
each with its status, and the claims the record permits.

## Sections 13 and 14: where each item is computed

| Item | Where | Status |
|---|---|---|
| analytical, digital, simulated, experimental references with provenance | `references`, `referenceProvenance` | computed; experimental: none exist, stated |
| absolute, relative, RMS, relative RMS, amplitude and phase errors, correlation | `accuracy` (`computing::compare`) | computed |
| normalized error, output and input SNR, repeatability | `noise` | computed for operations with a decoded value read through a readout; otherwise the reason is given |
| robustness (component, material and coupling tolerances) | `robustness`: Monte Carlo and the linear estimate over the uncertainty model's paths (`node:`, `coupling:`) | computed; a programmed element's tolerance enters on its resolved parameter |
| sensitivity | the operation's +1 % parameter sensitivity; `inputSensitivity` | computed |
| latency, throughput, energy, size, hardware complexity, calibration burden, readout and reconfiguration overhead | `cost`, `reconfiguration` | computed or stated with a source; size not stated for lumped mechanical models |
| equivalent energy boundaries | `cost.digitalComparison` | enforced |
| channel crosstalk | the band-separation operation's crosstalk; the readout's cross-channel coupling (`computing::crossChannel`) | computed where the operation has channels to separate |
| dynamic range | `capacity.dynamicRangeDb` | computed with the repeatability |
| phase noise, timing jitter, quantization | the noise model's `phase`, `timing` and `quantization` sources through the readout | computed for decoded outputs |
| frequency drift, temperature variation | the noise model's `environment` sources over the benchmark's condition span (`environment`) | computed when stated; no thermal model of the materials |
| measurement repeatability | `noise.repeatability`; repeated laboratory estimates (`computingExperiment`) | computed |
| calibration sensitivity | the calibration's gain and phase uncertainties propagated into a decoded value's standard uncertainty (RES-PHC-012) | computed for decoded values; the benchmark's robustness does not vary sensor parameters |
| material-state reproducibility, distinguishable material states | the material-state round trip's Monte Carlo uncertainty and resolution (RES-PHC-059) | computed |
| distinguishable output states, decision rule, error probability | `capacity` | computed; never a Shannon capacity |
| Monte Carlo and uncertainty propagation | `robustness` (seeded), the round trip, `optimization::assessRobustness` in inverse design | computed |

## Limitations

- The noisy readout is applied to operations with a decoded value (the combinations); filters and
  feature extraction report their accuracy and robustness.
- Noise is white and Gaussian; the excitation noise's effect is propagated analytically.
- Every figure is computed by the models or taken from a stated source: nothing here was measured.
