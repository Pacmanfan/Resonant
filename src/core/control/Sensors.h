#pragma once

// Measurement models for a simulated loop (REQ-CHAT-20261128-127, ADR-000244). A sensor
// observes ONE output of a plant model at its own sample rate and returns what an instrument
// would: the true value with a gain error, a bias, noise, clipping to the range, quantization,
// then the calibration the user applies, available after a latency, or nothing in a dropout.
//
//     raw    = quantize(clip((1 + gainError) * true + bias + noiseRms * n))   n ~ N(0, 1), white
//     value  = calibrationGain * raw + calibrationOffset
//
// clip: to [rangeMin, rangeMax], flagged. quantize: rounded to the nearest multiple of the
// LSB. The noise is drawn from optimization::Random with the model's seed: the same seed gives
// the same readings. One deviate is drawn per sample instant, in a dropout too, so that a
// dropout does not change the noise of the readings after it.
//
// The standard uncertainty the model implies for one reading is that of its random parts,
// |calibrationGain| sqrt(noiseRms^2 + quantization^2 / 12) (the quantization error taken as
// uniform over one LSB, which holds when the signal moves over many LSBs; a signal that sits
// within one LSB has a systematic quantization error instead). The gain error and the bias are
// systematic: they are not in that number, and a calibration removes them only as far as it
// knows them.
//
// These are models of an instrument for a simulation. No hardware is read here, and nothing
// about a real sensor (its bandwidth, cross-axis sensitivity, temperature drift, 1/f noise,
// aliasing of content above half its sample rate) is modelled beyond the terms above.

#include "foundation/Result.h"
#include "optimization/Random.h"

#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace resonant::control {

struct SensorModel {
    std::string name, quantity, unit;  // e.g. "accelerometer", "acceleration", "m/s^2"
    int output = 0;                    // index of the plant output it observes
    double sampleRateHz = 0.0;         // > 0
    double gainError = 0.0;            // relative scale error (> -1)
    double bias = 0.0;                 // in the unit, before calibration
    double noiseRms = 0.0;             // white, Gaussian, per sample
    double quantization = 0.0;         // LSB size (0: none)
    double rangeMin = -std::numeric_limits<double>::infinity(), rangeMax = std::numeric_limits<double>::infinity();
    double latency = 0.0;              // s: the reading becomes available this long after it was taken
    std::string location;              // free text / coordinate name, for provenance
    double calibrationGain = 1.0, calibrationOffset = 0.0;  // value = calibrationGain * raw + calibrationOffset
    std::vector<std::pair<double, double>> dropouts;        // [from, to) intervals of sample times without a measurement
    std::uint64_t seed = 1;
    Status validate() const;
    double standardUncertainty() const;  // of one reading's value, random parts only (see above)
    double samplePeriod() const { return 1.0 / sampleRateHz; }
};

struct Reading {
    double sampledAt = 0.0;    // s: when the value was taken
    double availableAt = 0.0;  // s: sampledAt + latency
    double value = 0.0;        // NaN when not valid
    bool valid = false;        // false: the sample instant fell into a dropout
    bool clipped = false;      // the raw value was outside the range
    std::string sensor;        // the model's name
};

// Holds the random stream and the sample clock of one sensor.
class Sensor {
public:
    static Result<Sensor> create(const SensorModel& model);
    // Called by a simulation with the true output at the time t of each of its ticks, in
    // increasing order. Returns a reading when a sample instant k / sampleRateHz (k = 0, 1, ...)
    // of this sensor lies within half a tick of t, else nothing. One reading per call at most:
    // a sensor faster than the simulation's tick delivers one reading per tick. In a dropout
    // the reading is returned with valid = false and a NaN value.
    std::optional<Reading> sample(double t, double trueValue, double tick);
    const SensorModel& model() const { return model_; }

private:
    explicit Sensor(const SensorModel& model);
    SensorModel model_;
    optimization::Random random_;
    long long next_ = 0;  // the index of the next sample instant
};

}  // namespace resonant::control
