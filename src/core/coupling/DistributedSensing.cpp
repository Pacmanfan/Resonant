#include "coupling/DistributedSensing.h"

#include <cmath>
#include <limits>

namespace resonant::coupling {

namespace {
constexpr double kPi = 3.14159265358979323846;
const Complex kJ(0.0, 1.0);
}  // namespace

double timingPhaseError(double frequencyHz, double offset) { return 2.0 * kPi * frequencyHz * offset; }

double conjugationCoherence(const std::vector<double>& weights, const std::vector<double>& offsets, double frequencyHz)
{
    Complex sum = 0.0;
    double total = 0.0;
    for (size_t i = 0; i < weights.size() && i < offsets.size(); ++i) {
        sum += weights[i] * std::exp(kJ * 2.0 * timingPhaseError(frequencyHz, offsets[i]));
        total += weights[i];
    }
    return total > 0.0 ? std::norm(sum) / (total * total) : 0.0;
}

double expectedConjugationCoherence(double frequencyHz, double sigma)
{
    const double x = 2.0 * 2.0 * kPi * frequencyHz * sigma;
    return std::exp(-x * x);
}

control::SensorModel sensorModelOf(const distributed::SensorDeclaration& sensor, double controlPeriod, std::uint64_t seed)
{
    control::SensorModel m;
    m.name = sensor.id;
    m.quantity = sensor.quantity;
    m.unit = sensor.unit;
    m.seed = seed;
    m.sampleRateHz = controlPeriod > 0.0 ? 1.0 / controlPeriod : 1.0;
    if (const auto& c = sensor.characteristics) {
        if (c->sampleRateHz > 0.0)
            m.sampleRateHz = c->sampleRateHz;
        m.gainError = c->gainError;
        m.bias = c->bias;
        m.noiseRms = c->noiseRms;
        m.quantization = c->resolution;
        if (c->rangeMin)
            m.rangeMin = *c->rangeMin;
        if (c->rangeMax)
            m.rangeMax = *c->rangeMax;
        m.latency = c->latency;
        m.calibrationGain = c->calibrationGain;
        m.calibrationOffset = c->calibrationOffset;
        m.dropouts = c->dropouts;
    }
    return m;
}

Result<PhasorSensor> PhasorSensor::create(const distributed::SensorDeclaration& sensor, double controlPeriod, std::uint64_t seed)
{
    using R = Result<PhasorSensor>;
    auto in = control::Sensor::create(sensorModelOf(sensor, controlPeriod, seed));
    if (!in)
        return R::failure(in.message());
    auto quadrature = control::Sensor::create(sensorModelOf(sensor, controlPeriod, seed ^ 0x9E3779B97F4A7C15ULL));
    if (!quadrature)
        return R::failure(quadrature.message());
    return PhasorSensor(sensor, in.take(), quadrature.take());
}

double PhasorSensor::standardUncertainty() const { return in_.model().standardUncertainty(); }

std::optional<PhasorReading> PhasorSensor::sample(double t, Complex truePhasor, double clockOffset, double frequencyHz, double tick)
{
    // What the node's lock-in sees against its own clock.
    Complex seen = truePhasor * std::exp(-kJ * timingPhaseError(frequencyHz, clockOffset));
    const auto& c = declaration_.characteristics;
    if (c && c->bandwidthHz > 0.0) {
        const double dt = lastTime_ < 0.0 ? tick : t - lastTime_;
        const double a = 1.0 - std::exp(-2.0 * kPi * c->bandwidthHz * std::max(dt, 0.0));
        filtered_ = lastTime_ < 0.0 ? seen * a : filtered_ + (seen - filtered_) * a;
        seen = filtered_;
    }
    lastTime_ = t;
    if (c && c->driftPerSecond != 0.0) {
        const double drift = c->driftPerSecond * t / (1.0 + c->gainError);  // enters after the gain, as a bias
        seen += Complex(drift, drift);
    }
    auto ri = in_.sample(t, seen.real(), tick);
    auto rq = quadrature_.sample(t, seen.imag(), tick);
    if (!ri || !rq)
        return std::nullopt;
    PhasorReading r;
    r.sensor = declaration_.id;
    r.sampledAt = ri->sampledAt;
    r.availableAt = ri->availableAt;
    r.valid = ri->valid && rq->valid;
    r.clipped = ri->clipped || rq->clipped;
    r.value = r.valid ? Complex(ri->value, rq->value) : Complex(std::numeric_limits<double>::quiet_NaN(), 0.0);
    if (c && c->failsAt && r.sampledAt >= *c->failsAt) {
        if (c->failureMode == "stuck" && lastValid_) {
            r.value = lastValid_->value;
            r.valid = true;
            r.clipped = lastValid_->clipped;
            r.stuck = true;
        } else {
            r.valid = false;
            r.value = Complex(std::numeric_limits<double>::quiet_NaN(), 0.0);
        }
        return r;
    }
    if (r.valid)
        lastValid_ = r;
    return r;
}

Result<PhasorEstimator> PhasorEstimator::create(double measurementVariance, double walkVariance, Complex initial, double initialVariance)
{
    using R = Result<PhasorEstimator>;
    if (!(measurementVariance > 0.0) || !(walkVariance >= 0.0) || !(initialVariance > 0.0))
        return R::failure("the phasor estimator needs a positive measurement variance and initial variance and a walk variance >= 0");
    control::LinearSystem s;
    s.A = Eigen::MatrixXd::Identity(2, 2);
    s.B = Eigen::MatrixXd::Zero(2, 1);
    s.C = Eigen::MatrixXd::Identity(2, 2);
    s.D = Eigen::MatrixXd::Zero(2, 1);
    s.sampleTime = 1.0;
    Eigen::VectorXd x0(2);
    x0 << initial.real(), initial.imag();
    auto f = control::KalmanFilter::create(s, walkVariance * Eigen::MatrixXd::Identity(2, 2), x0, initialVariance * Eigen::MatrixXd::Identity(2, 2));
    if (!f)
        return R::failure(f.message());
    return PhasorEstimator(f.take(), measurementVariance);
}

Status PhasorEstimator::update(const std::optional<Complex>& measurement)
{
    const Eigen::VectorXd u = Eigen::VectorXd::Zero(1);
    if (Status s = filter_.predict(u); !s.ok())
        return s;
    if (!measurement || !std::isfinite(measurement->real()) || !std::isfinite(measurement->imag()))
        return Status::success();
    return filter_.update({{0, measurement->real(), r_}, {1, measurement->imag(), r_}}, u);
}

Complex PhasorEstimator::estimate() const { return {filter_.state()(0), filter_.state()(1)}; }
double PhasorEstimator::variance() const { return 0.5 * (filter_.covariance()(0, 0) + filter_.covariance()(1, 1)); }
double PhasorEstimator::innovationNorm() const { return filter_.lastInnovationNorm(); }

}  // namespace resonant::coupling
