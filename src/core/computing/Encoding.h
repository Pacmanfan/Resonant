#pragma once

// Information encoding and decoding (REQ-CHAT-20261128-144, RES-PHC-007..009, ADR-000259): the
// explicit transformations between information and the excitation of a device's input
// channels, and back from measured signals. They are signal mathematics on the channels' own
// quantities (a force in N, a pressure in Pa): what the physical network does between the
// encoding and the decoding is the backend's solver, never this code.
//
//   amplitude   a value is the amplitude of a carrier: unsigned values map [min, max] onto
//               [0, A_ref]; signed values carry |v| / FS A_ref with a phase of 0 or pi (FS the
//               larger of |min|, |max|). The resolution must stay above the dynamic range's floor.
//   phase       a value is the phase phi0 + (v - min) / (max - min) Phi of a carrier of
//               constant amplitude, Phi < 2 pi (the gap 2 pi - Phi keeps the extremes apart).
//   frequency   a symbol k is a tone f_k lasting T; the tones are at least 1/T apart (the
//               resolution of a record of length T) and inside the channel's band.
//   time        pulse-position: a symbol k of an alphabet of M is a Hann-windowed carrier
//               pulse in slot k of a frame of M slots; the pulse fits its slot, holds at least
//               one carrier period, and its band (about 2 / pulse duration) fits the channel's.
//   spatial     a symbol k is the excitation of channel k (alphabet = channels).
//   multichannel a vector whose component i is carried by channel i with the component
//               encoding named for it (amplitude or phase).
//
// Decoding reads complex tone amplitudes (dsp::toneAmplitude with a rectangular window over a
// whole number of carrier periods) or slot correlations, and reports each decoded value with
// its standard uncertainty from the stated noise, the calibration's uncertainties and the
// phase-reference uncertainty, or each decoded symbol with its decision margin and the error
// probability the noise implies (noncoherent orthogonal M-ary detection, Proakis, Digital
// Communications, eq. 4.5-43). A decoder never sees the physical state: it reads a measurement.

#include "computing/PhysicalComputing.h"

#include <complex>
#include <string>
#include <vector>

namespace resonant::computing {

// Signals on channels, sampled at one rate.
struct ChannelSignal {
    std::string channel;
    std::string quantity, unit;
    std::vector<double> samples;
};
struct SampledSignals {
    double sampleRateHz = 0.0;
    double startTime = 0.0;  // s, of the first sample
    std::vector<ChannelSignal> channels;
    const ChannelSignal* find(std::string_view channel) const;
    double duration() const;
};

// The steady harmonic form of an excitation: one complex amplitude per channel at one
// frequency (x(t) = Re{X e^{j w t}}, peak amplitudes).
struct ChannelPhasor {
    std::string channel;
    std::complex<double> amplitude;
};
struct HarmonicSet {
    double frequencyHz = 0.0;
    std::vector<ChannelPhasor> channels;
};

struct EncodingTiming {
    double sampleRateHz = 0.0;  // of the waveforms
    double duration = 0.0;      // s of a steady carrier (amplitude, phase, spatial); 0 = 32 periods
};

// What an encoder produced: the waveforms on the channels, and the harmonic form when the
// encoding is one steady carrier.
struct EncodedInput {
    std::string encoding, kind;
    std::vector<double> values;        // the information encoded (symbols as their indices)
    SampledSignals waveforms;
    bool steady = false;
    HarmonicSet harmonic;              // when steady
    double symbolDuration = 0.0;       // s: tone or frame length (frequency, time)
    std::vector<std::string> notes;
};

// The encodings' rules need the device (its declared limits) and the representation.
Result<EncodedInput> encode(const PhysicalComputingDesign& design, const InformationEncoding& encoding, const std::vector<double>& values,
                            const EncodingTiming& timing);

// What a decoder knows about the measurement besides its samples.
struct DecodeOptions {
    double analysisStart = 0.0;     // s after the start of the record: a settling time to skip
    double delay = 0.0;             // s: a known propagation delay between the excitation and the record
    double noiseRms = 0.0;          // per sample, in the channel's unit: the stated noise
    double quantizationStep = 0.0;  // LSB, in the channel's unit (adds step^2 / 12 to the noise variance)
    double gainUncertainty = 0.0;   // relative, of the calibrated gain
    double phaseUncertainty = 0.0;  // rad: phase reference and calibration phase together
    double timingJitter = 0.0;      // s rms per sample: adds (A w sigma)^2 / 2N to the amplitude and 1.5 (w sigma)^2 / N to the phase variance
    double referencePhase = 0.0;    // rad: the phase of the excitation clock in the record (0 = aligned)
    std::vector<std::complex<double>> channelGains;  // per decoded channel: the complex gain between the encoded value and the record (default 1)
    std::vector<std::string> readChannels;           // per encoded channel: the measured channel to read (default: the encoded channel's id)
};

struct DecodedOutput {
    std::string encoding, kind;
    std::vector<double> values;               // values, or symbols as their indices
    std::vector<double> standardUncertainty;  // of each value (values); 0 for symbols
    std::vector<double> margins;              // symbols: (best - second) / (best + second) of the detection statistic
    std::vector<double> errorProbability;     // symbols: the probability of a wrong decision the noise implies
    std::vector<std::complex<double>> measuredAmplitudes;  // the complex amplitudes read (values)
    std::vector<std::string> notes;
};

Result<DecodedOutput> decode(const PhysicalComputingDesign& design, const InformationEncoding& encoding, const SampledSignals& measured,
                             const DecodeOptions& options);

// The symbol error probability of noncoherent detection of M orthogonal, equal-energy signals
// in white Gaussian noise at Es/N0 (Proakis, eq. 4.5-43):
//   P_M = sum_{n=1}^{M-1} (-1)^{n+1} C(M-1, n) / (n + 1) exp(-n / (n + 1) Es/N0)
double noncoherentOrthogonalErrorProbability(int alphabet, double esOverN0);

}  // namespace resonant::computing
