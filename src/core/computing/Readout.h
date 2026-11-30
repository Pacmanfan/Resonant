#pragma once

// The readout chain (REQ-CHAT-20261128-144, RES-PHC-010..012, ADR-000259): what a sensor makes
// of a physical quantity, and how the output is recovered from it.
//
//   physical state (a backend's signal on an output channel)
//     -> bandwidth          a first-order low-pass at the sensor's bandwidth (exact discretization)
//     -> sampling           the readout's sample instants, each displaced by the timing jitter, and
//                           the whole record by the phase-reference error (a clock offset of
//                           phi / 2 pi f_ref, f_ref the readout's reference frequency)
//     -> measurement model  control::Sensor: gain error (sensitivity - 1), offset, white noise,
//                           range clipping, quantization (2 range / 2^bits), latency
//     -> calibration        the profile's gain and offset taken out (control::Sensor's calibration),
//                           its phase handed to the decoder
//     -> decoding           computing/Encoding decoders, with the noise, quantization, gain and
//                           phase uncertainties of the chain
//
// A measurement is not the physical state: it is labelled (simulated when the state came from a
// solver, synthetic when from a generated signal), it carries the terms that made it, and every
// decoded value carries its uncertainty. Calibration never changes the record it was made from;
// it produces a new profile. The random terms are drawn from seeded streams: the same seed
// gives the same record.

#include "computing/Encoding.h"
#include "computing/PhysicalComputing.h"

#include <complex>
#include <string>
#include <vector>

namespace resonant::computing {

struct SensorRecord {
    std::string sensor, channel, quantity, unit, kind;
    std::vector<double> values;          // calibrated readings, NaN where invalid
    std::vector<bool> valid;
    size_t clipped = 0;                  // readings clipped to the range
    double latency = 0.0;                // s: a reading is available this long after it was taken
    // The terms of the chain, for the decoder's uncertainty (all in the channel's unit, calibrated).
    double noiseRms = 0.0, quantizationStep = 0.0;
    double gainUncertainty = 0.0;        // relative, of the calibration's gain
    double phaseUncertainty = 0.0;       // rad: phase reference and calibration phase
    double calibrationPhase = 0.0;       // rad: the profile's phase, handed to the decoder
    double timingJitter = 0.0;           // s rms per reading
    double bandwidthHz = 0.0;            // 0 = not limited
    std::vector<std::string> stages;     // what the chain did, in order
};

struct Measurement {
    std::string readout, device;
    DataLabel label = DataLabel::Simulated;
    double sampleRateHz = 0.0, startTime = 0.0;
    std::vector<SensorRecord> sensors;
    std::vector<std::string> notes;
    const SensorRecord* find(std::string_view sensor) const;
    // The readings as signals named by the sensors' output channels.
    SampledSignals signals() const;
    // Decoding options from the chain's terms for the sensors read, in order (the largest
    // noise and uncertainties among them; the calibration phases as channel gains).
    DecodeOptions decodeOptions(const std::vector<std::string>& sensors) const;
};

// Measures the physical signals (one per output channel, in the channel's quantity) with the
// readout's sensors. `label` says where the physical signals came from (simulated or
// synthetic); a calibration profile named by the readout is applied.
Result<Measurement> measure(const PhysicalComputingDesign& design, const Readout& readout, const SampledSignals& physical, DataLabel label,
                            std::uint64_t seed);

// A calibration from a reference: the sensors measured a known signal at frequencyHz (`known`, the
// physical signals) and read `measured` (with no calibration applied). Gain, phase and offset per
// sensor with their standard uncertainties from the record's noise. The profile is new; neither
// record is changed.
// `analysisStart` skips a settling time (s) at the start of both records.
Result<CalibrationProfile> calibrateReadout(const PhysicalComputingDesign& design, const Readout& readout, const SampledSignals& known,
                                            const Measurement& measured, double frequencyHz, const std::string& profileId, double analysisStart = 0.0);

// A cross-channel measurement at one frequency: the complex ratio of sensor b to sensor a, its
// magnitude and phase, and their standard uncertainties from the records' noise.
struct CrossChannel {
    std::string a, b;
    double frequencyHz = 0.0;
    std::complex<double> ratio;
    double magnitude = 0.0, phase = 0.0;
    double magnitudeUncertainty = 0.0, phaseUncertainty = 0.0;
};
Result<CrossChannel> crossChannel(const Measurement& measurement, std::string_view sensorA, std::string_view sensorB, double frequencyHz,
                                  double analysisStart = 0.0);

}  // namespace resonant::computing
