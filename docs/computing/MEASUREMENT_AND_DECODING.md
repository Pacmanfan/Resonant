# Measurement, Readout and Calibration

**Status:** current (REQ-CHAT-20261128-144, RES-PHC-010..012, ADR-000259). Prompt 36, section 9.
Code: `src/core/computing/Readout.h`, `control/Sensors.h`. Requirements:
`docs/requirements/physical_computing.md`.

Physical computation is useful only if its output can be measured. A readout turns the physical
signal of an output channel - a displacement, a velocity, a pressure computed by a backend - into
a measurement that a decoder can read. A measurement is never the physical state: it is
labelled, it carries the terms that made it, and what is decoded from it carries an uncertainty.

## The chain

    physical state -> bandwidth -> sampling -> measurement model -> calibration -> decoding -> output

| Stage | Model | Parameter (sensor) |
|---|---|---|
| bandwidth | first-order low-pass, exact discrete step y[k] = a y[k-1] + (1 - a) x[k], a = exp(-2 pi fc / fs); its response is the continuous 1 / (1 + j f / fc) to about one percent below fc | `bandwidth` (Hz) |
| sampling | the readout's instants k / fs_r, each displaced by a jitter drawn per reading, and the whole record by a clock offset phi / (2 pi f_ref) drawn once (the phase-reference error) | `timingUncertainty` (s), `phaseUncertainty` (rad); `sampling.rate`, `sampling.duration`, `sampling.referenceFrequency` |
| measurement model | `control::Sensor`: (1 + gain error) x + offset + noise, clipped to the range (counted), quantized to 2 range / 2^bits, available after the latency | `sensitivity`, `offset`, `noiseRms`, `range`, `bits`, `latency` |
| calibration | the profile's gain and offset taken out; its phase handed to the decoder | the readout's `calibration` |
| decoding | `computing/Encoding` decoders, told the chain's noise, quantization, gain and phase uncertainties and jitter | `Measurement::decodeOptions` |

The `ideal` sensor kind reads the signal exactly and records that it is an idealization of a
model study. Anything a real sensor does beyond these terms - an anti-aliasing filter steeper
than the first-order bandwidth, 1/f noise, cross-axis sensitivity, temperature drift, placement
errors beyond the node the channel names - is not modelled; content above half the sample rate
aliases, and the measurement says so when no bandwidth is stated.

## Labels

A sensor model measures simulated signals (from a solver) or synthetic ones (generated), and
its measurement is labelled accordingly. It refuses to label anything as experimental: imported
and live measurements enter through the Experimental Laboratory (REQ-CHAT-20261128-151), with
their original files kept.

## Calibration

`calibrateReadout` takes a measurement made without calibration of a known signal at one
frequency and returns a new calibration profile: per sensor the complex gain (magnitude and
phase), the offset and their standard uncertainties from the record's residual after the fitted
tone, past a stated settling time. Neither record is changed; the profile is labelled by the
data it came from (synthetic, simulated, imported-experimental or live-experimental). A readout
that names the profile reads the physical amplitude and phase: a band-limited sensor's gain and
phase lag are taken out, and two sensors of different sensitivity agree
(`ComputingReadout.ABandLimitedSensorReadsTheFirstOrderResponseAndACalibrationTakesItOut`). A
profile holds for one frequency; drift is stated by its validity date, not modelled.

## Cross-channel measurements

`crossChannel` gives the complex ratio of two sensors' tone amplitudes at a frequency (each
with its calibration phase taken out), its magnitude and phase, and their uncertainties from
both records' noise and both calibrations.

## Decoded uncertainty

The uncertainty terms are listed in `INFORMATION_ENCODING.md`. The tests compare each stated
term with the deviation of seeded repetitions: the noise (`ComputingReadout.AnEncodedValueIsRecoveredThroughSensorsWithItsUncertainty`),
the phase reference (the clock offset gives exactly the stated phase deviation) and the jitter
(`ComputingReadout.TimingJitterAndThePhaseReferenceAddThePhaseNoiseTheyState`).
