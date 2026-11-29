#include "control/Sensors.h"

#include <algorithm>
#include <cmath>

namespace resonant::control {

Status SensorModel::validate() const
{
    const std::string who = "sensor '" + name + "': ";
    if (output < 0)
        return Status::failure(who + "the observed output index must be >= 0");
    if (!std::isfinite(sampleRateHz) || sampleRateHz <= 0.0)
        return Status::failure(who + "the sample rate must be > 0");
    if (!std::isfinite(gainError) || gainError <= -1.0)
        return Status::failure(who + "the gain error must be finite and above -1");
    if (!std::isfinite(bias))
        return Status::failure(who + "the bias must be finite");
    if (!std::isfinite(noiseRms) || noiseRms < 0.0)
        return Status::failure(who + "the noise must be >= 0");
    if (!std::isfinite(quantization) || quantization < 0.0)
        return Status::failure(who + "the quantization step must be >= 0");
    if (std::isnan(rangeMin) || std::isnan(rangeMax) || !(rangeMin < rangeMax))
        return Status::failure(who + "the range must satisfy rangeMin < rangeMax");
    if (!std::isfinite(latency) || latency < 0.0)
        return Status::failure(who + "the latency must be >= 0");
    if (!std::isfinite(calibrationGain) || calibrationGain == 0.0 || !std::isfinite(calibrationOffset))
        return Status::failure(who + "the calibration must be finite with a gain that is not zero");
    for (const auto& [from, to] : dropouts)
        if (std::isnan(from) || std::isnan(to) || !(from < to))
            return Status::failure(who + "a dropout interval must satisfy from < to");
    return Status::success();
}

double SensorModel::standardUncertainty() const
{
    return std::abs(calibrationGain) * std::sqrt(noiseRms * noiseRms + quantization * quantization / 12.0);
}

Sensor::Sensor(const SensorModel& model) : model_(model), random_(model.seed) {}

Result<Sensor> Sensor::create(const SensorModel& model)
{
    if (Status s = model.validate(); !s)
        return Result<Sensor>::failure(s.message());
    return Sensor(model);
}

std::optional<Reading> Sensor::sample(double t, double trueValue, double tick)
{
    const double period = 1.0 / model_.sampleRateHz;
    const double half = 0.5 * std::max(tick, 0.0);
    // The next sample instant is due when t has come within half a tick of it. The tolerance
    // of 1e-9 tick keeps an instant that lies exactly between two ticks on the earlier one.
    if (t < static_cast<double>(next_) * period - half * (1.0 + 1e-9))
        return std::nullopt;
    // Instants the caller passed without a call (a tick longer than the period) are skipped.
    next_ = std::max(next_ + 1, static_cast<long long>(std::floor((t + half) / period + 1e-9)) + 1);

    Reading r;
    r.sensor = model_.name;
    r.sampledAt = t;
    r.availableAt = t + model_.latency;
    const double noise = random_.normal();  // drawn in a dropout too: the stream stays aligned with the sample instants
    for (const auto& [from, to] : model_.dropouts)
        if (t >= from && t < to) {
            r.value = std::numeric_limits<double>::quiet_NaN();
            return r;
        }
    double raw = (1.0 + model_.gainError) * trueValue + model_.bias + model_.noiseRms * noise;
    if (raw > model_.rangeMax) {
        raw = model_.rangeMax;
        r.clipped = true;
    } else if (raw < model_.rangeMin) {
        raw = model_.rangeMin;
        r.clipped = true;
    }
    if (model_.quantization > 0.0)
        raw = std::round(raw / model_.quantization) * model_.quantization;
    r.value = model_.calibrationGain * raw + model_.calibrationOffset;
    r.valid = std::isfinite(r.value);
    return r;
}

}  // namespace resonant::control
