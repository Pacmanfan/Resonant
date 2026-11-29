# Resonance Tracking

**Status:** current (REQ-CHAT-20261128-126, RES-ADS-012..014, ADR-000244). Code:
`src/core/control/ResonanceTracker.{h,cpp}`; study kind `resonance-tracking`. The tracker
acts on signals and sets nothing; retuning is the controller's decision
(REQ-CHAT-20261128-127, -128).

## Two different frequencies

A driven resonator has two frequencies of interest, and they are not the same thing:

- the **response frequency**: what the measured signal oscillates at. Under a tone
  drive this is the excitation frequency, whatever the resonator's own frequency is;
- the **natural frequency**: where the system resonates. It changes when the system
  changes (stiffness, mass, temperature), not when the drive does.

Every estimate names which of the two it is (`trackedQuantity`). Mixing them up is the
commonest error in a tracking loop: a spectral peak that follows the drive says nothing
about whether the resonator is tuned to it.

## Methods

| Method | Needs | Estimates | How | Refuses when |
|---|---|---|---|---|
| `spectral-peak` | the response | response frequency | the periodogram's maximum refined to the least-squares tone (the maximum-likelihood estimate for one tone in white noise) | the component does not stand out (SNR), or the window holds too few of its cycles |
| `phase` | response, excitation, the mode's damping ratio ζ | natural frequency | the phase lag φ at the drive frequency f: f0 = f (ζ cot φ + sqrt(ζ² cot² φ + 1)) | no tone drive; φ outside (0, π) or near its ends (far from resonance) |
| `response-fit` | response, a broadband excitation | natural frequency | Welch's H1 estimate of the transfer function, a Lorentzian fitted to \|H1\|² | the coherence at the maximum is below 0.5 (the excitation does not cover the resonance); the linewidth is not resolved; the maximum is at the band's edge |
| `ring-down` | the response while the excitation is off | natural (damped) frequency | matrix pencil poles of the free decay | the excitation is on; the decay model leaves too large a residual |

The `phase` relation is that of one linear mode and a displacement response (a velocity
or acceleration response is shifted by 90° or 180°). Applied to a moving resonance it is
a quasi-static relation and lags the change. `response-fit` returns the maximum of
\|H\|², which for a displacement lies at f0 sqrt(1 − 2ζ²).

## What each update reports

| Field | Meaning |
|---|---|
| `frequencyHz`, `uncertaintyHz` | the estimate and one standard deviation |
| `valid`, `reason` | whether the window supports an estimate; if not, why. An invalid update carries no number |
| `snrDb` | the component's power over the residual's (for `response-fit`: from the coherence) |
| `confidence` | an indicator in [0, 1] from the SNR above its limit, the cycles in the window and the presence of a second component. It is not a probability |
| `observedTime`, `time`, latency | the estimate refers to the window's centre and is available at its end plus the modelled processing time: latency = window / 2 + processing |
| `driftHzPerSecond` | the slope through the last valid estimates |
| `secondaryHz` | another component of at least half the amplitude, more than 1.5 resolutions away |
| `state` | `invalid`, `acquiring`, `locked` (after three consistent estimates), `lost` |

**Uncertainty of the spectral peak.** For A cos(2πft + φ) in white noise of variance σ²
sampled N times at fs, with η = A²/(2σ²), the Fisher information of the frequency with
the phase unknown gives the Cramér-Rao bound

    σ_f = (fs / 2π) sqrt(12 / (η N (N² − 1)))

The estimator attains it: over 600 windows at η = 10 the scatter is within 15 % of the
bound and 95 % of the errors lie within two reported standard deviations
(`ResonanceTracker.AStationaryToneIsEstimatedAtTheCramerRaoBound`). The bound assumes a
stationary tone in white noise. A second component is taken out of the residual and its
leakage added to the uncertainty; a signal that changes inside the window (an amplitude
step, an abrupt frequency change) is not a stationary tone, shows up as a poor SNR and
can make that update invalid.

**Resolution.** Two components closer than about 1/T (T the window) cannot be told
apart; none is claimed. A longer window resolves more and is later: latency and
resolution trade against each other, and the study reports both.

## Behaviour under changing excitation

| Condition | Behaviour (tests in `tests/core/test_resonance_tracker.cpp`) |
|---|---|
| Frequency drift | followed; the estimate equals the frequency at the window's centre; used at the time it is available it is late by drift × latency; the drift itself does not break the lock |
| Amplitude change | followed; the uncertainty grows as the SNR falls; the window containing an abrupt step may be invalid |
| Noise only | every update invalid ("signal-to-noise"), never a number |
| Two tones | the stronger is reported, the other named, the confidence halved |
| Abrupt frequency change | the lock is lost within one window and regained three updates later |
| Interrupted excitation | `ring-down` gives the natural frequency while the drive is off, and refuses while it is on |
| Broadband excitation | `response-fit` follows a slowly moving resonance |
| A tone drive off resonance | `spectral-peak` reports the drive; `phase` reports the mode |

## Studies

`resonance-tracking` runs a tracker on a **supplied** signal (`signal`: samples and
sample rate; the application does not know its origin and reports no error), or on a
**simulated** one (`simulate`: a lumped model, an excitation, a sample rate, seeded
Gaussian noise). A simulated signal is synthetic and the result says so. For it the
truth is known — the drive's carrier frequency, or the natural frequency of the network
linearized about rest — and the result adds `estimates.errorHz`, the RMS and maximum
error and the coverage of the stated uncertainty.

**Limits.** One frequency per tracker; no adaptive (recursive) filter and no
model-based state estimator in the tracker itself (state estimation is the control
module's, REQ-CHAT-20261128-127); the simulated truth for the natural frequency is
constant (a moving resonance is exercised in the tests, not in this study kind); no
tracker has been run on a measured signal in this milestone.
