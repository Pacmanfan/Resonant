# Information Encoding in Physical Systems

**Status:** current (REQ-CHAT-20261128-144, RES-PHC-007..009, ADR-000259). Prompt 36, section 3.
Code: `src/core/computing/Encoding.h`. Requirements: `docs/requirements/physical_computing.md`.

An encoding maps information onto the input channels of a device: a force on a mechanical
coordinate, a pressure at an acoustic opening, a volume velocity of a source. It is an explicit
transformation in the channel's own quantity and unit; what the physical network then does is
computed by a backend's solver, never by the encoder. Every device declares which encodings it
supports on which channels and within which limits (band, maximum amplitude, dynamic range,
phase stability, frequency and time resolution); an encoding outside its device's declaration is
refused.

## The encodings

| Kind | Information | Rule | Physical limits checked |
|---|---|---|---|
| amplitude | a value in [min, max] | unsigned: A = A_ref (v - min) / (max - min); signed: A = A_ref abs(v) / FS with phase 0 or pi, FS = max(abs(min), abs(max)) | maximum amplitude; the resolution's amplitude step against the dynamic range's floor A_ref 10^(-DR/20); the carrier inside the band |
| phase | a value in [min, max] | phi = phi0 + (v - min) / (max - min) Phi on a carrier of constant amplitude | Phi below 2 pi (the gap 2 pi - Phi keeps the extremes apart); the phase step at least twice the declared phase stability |
| frequency | a symbol of an alphabet of M | tone f_k for a duration T, one symbol after another | tones at least 1/T apart (what a record of length T resolves) and the declared frequency resolution; every tone inside the band; whole periods in T for exact orthogonality (otherwise a note) |
| time | a symbol of an alphabet of M | pulse-position: a Hann-windowed carrier pulse in slot k of a frame of M slots | the pulse fits its slot; at least one carrier period in it; its band (carrier plus or minus 2 / pulse duration) inside the declared band; the slot not shorter than the declared time resolution |
| spatial | a symbol of an alphabet of M = channels | the carrier on channel k only | the carrier resolved by the sample rate |
| multichannel | a vector of length L = channels | component i on channel i by the amplitude or phase encoding named for that channel | each component's own rules |

Every waveform's sample rate must resolve the carrier (more than twice its frequency) or the
pulse's upper band edge.

## Decoding

| Kind | Decoder | What it reports |
|---|---|---|
| amplitude | the complex tone amplitude by a rectangular-window single-bin DFT over a whole number of carrier periods, past a stated settling time and delay; the sign from the phase | the value, its standard uncertainty |
| phase | the same tone amplitude; its phase relative to phi0 after the delay's phase 2 pi f d and the record's reference offset are taken out, unwrapped into the range with its gap centred on the extremes (a phase in the gap is clamped, with a note) | the value, its standard uncertainty |
| frequency | for each tone duration, the energy at every candidate frequency; the largest wins | the symbol, the decision margin, the error probability |
| time | for each frame, the correlation of each slot with the pulse (Hann window times the complex carrier); the largest wins | the symbol, the margin, the error probability |
| spatial | the energy at the carrier on each read channel | the symbol, the margin, the error probability |
| multichannel | each component by its own decoder | the values, their uncertainties |

A decoder reads a measurement, not the physical state. Through a physical network it is told
which measured channel to read for each encoded channel and the complex gain between them
(for instance a calibrated transfer function); without a network these tests read the encoded
waveforms themselves.

### Uncertainty of a decoded value

For white noise of variance sigma^2 per sample (the noise plus a quantization step q as q^2/12),
the complex tone estimate over N samples has a deviation of sqrt(2/N) sigma per quadrature. The
amplitude's uncertainty is that deviation (with the calibration's relative gain uncertainty
times the value), the phase's is it divided by the amplitude (with the phase-reference and
calibration phase uncertainties). Sampling jitter of sigma_t per reading adds (A w sigma_t)^2 / 2N
to the amplitude variance and 1.5 (w sigma_t)^2 / N to the phase variance (the error -A w delta
sin(theta) of each reading projects mostly onto the phase). `ComputingEncoding.TheDecodedUncertaintyIsTheDeviationSeededNoiseGives`
compares the stated uncertainty with the deviation over 400 seeded repetitions.

### Symbol error probability

For M orthogonal, equal-energy candidates in white Gaussian noise, noncoherent detection errs
with probability (Proakis, Digital Communications, eq. 4.5-43)

    P_M = sum_{n=1}^{M-1} (-1)^{n+1} C(M-1, n) / (n + 1) exp(-n / (n + 1) Es/N0),
    Es/N0 = sum s^2 / (2 sigma^2)   (the received symbol's samples s)

which is A^2 N / (4 sigma^2) for a tone of amplitude A over N samples. The frequency and pulse
tests run 2000 seeded symbols at Es/N0 = 6 and 5 and find the error count within four binomial
deviations of the formula. The formula leaves out interference between symbols (a resonant
network that rings into the next tone or slot), which a decoder downstream of a network must
account for separately.

## Limitations

- The encoders produce steady carriers for amplitude and phase encoding (no ramps, no shaped
  envelopes) and pulse trains for time encoding; no coherent multi-level (QAM-like) encoding.
- Noise is white and Gaussian in the uncertainty formulas; the readout chain's other terms are
  described in `MEASUREMENT_AND_DECODING.md`.
- No physical network acts between encoder and decoder at this stage (REQ-CHAT-20261128-145
  adds the backends).
