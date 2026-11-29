// Sensor models (REQ-CHAT-20261128-127): the statistics of the readings, quantization,
// clipping, latency, dropouts, calibration, reproducibility and the sensor's own sample clock.
#include "control/Sensors.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::control;

namespace {

SensorModel model(double rateHz = 1000.0)
{
    SensorModel m;
    m.name = "position sensor";
    m.quantity = "displacement";
    m.unit = "m";
    m.sampleRateHz = rateHz;
    return m;
}

// Every reading of a sensor polled once per sample period for n samples with a constant truth.
std::vector<Reading> readings(const SensorModel& m, int n, double truth)
{
    Sensor s = Sensor::create(m).take();
    std::vector<Reading> out;
    const double tick = 1.0 / m.sampleRateHz;
    for (int i = 0; i < n; ++i)
        if (auto r = s.sample(i * tick, truth, tick))
            out.push_back(*r);
    return out;
}

}  // namespace

TEST(Sensors, TheReadingsHaveTheModelledMeanAndNoise)
{
    // reading = (1 + g) x + b + sigma n: mean (1 + g) x + b, standard deviation sigma. Of
    // n = 20000 independent readings the mean scatters by sigma / sqrt(n), the estimated
    // standard deviation by sigma / sqrt(2 n) and the lag-one correlation by 1 / sqrt(n); the
    // tests allow three of those.
    SensorModel m = model();
    m.gainError = 0.02;
    m.bias = 0.3;
    m.noiseRms = 0.05;
    m.seed = 20261128;
    const double truth = 1.7;
    const int n = 20000;
    const std::vector<Reading> r = readings(m, n, truth);
    ASSERT_EQ(r.size(), static_cast<size_t>(n));
    double mean = 0.0;
    for (const Reading& x : r)
        mean += x.value / n;
    double variance = 0.0, lagged = 0.0;
    for (size_t i = 0; i < r.size(); ++i) {
        variance += (r[i].value - mean) * (r[i].value - mean) / (n - 1);
        if (i > 0)
            lagged += (r[i].value - mean) * (r[i - 1].value - mean) / (n - 1);
    }
    EXPECT_NEAR(mean, 1.02 * truth + 0.3, 3 * m.noiseRms / std::sqrt(double(n)));
    EXPECT_NEAR(std::sqrt(variance), m.noiseRms, 3 * m.noiseRms / std::sqrt(2.0 * n));
    EXPECT_NEAR(lagged / variance, 0.0, 3 / std::sqrt(double(n)));  // white
    EXPECT_DOUBLE_EQ(m.standardUncertainty(), 0.05);
    for (const Reading& x : r) {
        EXPECT_TRUE(x.valid);
        EXPECT_FALSE(x.clipped);
        EXPECT_EQ(x.sensor, "position sensor");
    }
    // Without noise the reading is the systematic part exactly.
    m.noiseRms = 0.0;
    EXPECT_DOUBLE_EQ(readings(m, 3, truth)[2].value, 1.02 * truth + 0.3);
    EXPECT_DOUBLE_EQ(m.standardUncertainty(), 0.0);
}

TEST(Sensors, QuantizedReadingsAreMultiplesOfTheLsbWithAUniformError)
{
    // A noise-free sensor with an LSB of 0.01 on a slow ramp from 0 to 0.2 that covers exactly
    // 20 quantization cells (a half cell at each end), 1000 equidistant samples per cell: the
    // error is uniform over (-LSB / 2, LSB / 2], mean 0, variance LSB^2 / 12.
    SensorModel m = model();
    m.quantization = 0.01;
    Sensor s = Sensor::create(m).take();
    const int n = 20000;
    double mean = 0.0, square = 0.0, largest = 0.0;
    for (int i = 0; i < n; ++i) {
        const double truth = 0.2 * (i + 0.5) / n;
        const auto r = s.sample(i * 1e-3, truth, 1e-3);
        ASSERT_TRUE(r.has_value());
        const double steps = r->value / m.quantization;
        ASSERT_NEAR(steps, std::round(steps), 1e-9);
        const double error = r->value - truth;
        mean += error / n;
        square += error * error / n;
        largest = std::max(largest, std::abs(error));
    }
    EXPECT_LE(largest, 0.005 + 1e-12);
    // The midpoint rule over 1000 points per cell gives the second moment of the uniform density
    // to 1 / 1000^2; the mean vanishes by symmetry (to the rounding of the cell boundaries).
    EXPECT_NEAR(mean, 0.0, 1e-6);
    EXPECT_NEAR(square / (m.quantization * m.quantization / 12.0), 1.0, 1e-5);
    // The implied uncertainty combines the noise and the quantization.
    m.noiseRms = 0.004;
    EXPECT_NEAR(m.standardUncertainty(), std::sqrt(0.004 * 0.004 + 0.01 * 0.01 / 12.0), 1e-15);
}

TEST(Sensors, AReadingOutsideTheRangeIsClippedAndFlagged)
{
    SensorModel m = model();
    m.rangeMin = -2.0;
    m.rangeMax = 2.0;
    Sensor s = Sensor::create(m).take();
    const auto inside = s.sample(0.0, 1.5, 1e-3), above = s.sample(1e-3, 2.5, 1e-3), below = s.sample(2e-3, -7.0, 1e-3), edge = s.sample(3e-3, 2.0, 1e-3);
    ASSERT_TRUE(inside && above && below && edge);
    EXPECT_FALSE(inside->clipped);
    EXPECT_DOUBLE_EQ(inside->value, 1.5);
    EXPECT_TRUE(above->clipped);
    EXPECT_DOUBLE_EQ(above->value, 2.0);
    EXPECT_TRUE(above->valid);  // a clipped reading is a reading, and says that it is clipped
    EXPECT_TRUE(below->clipped);
    EXPECT_DOUBLE_EQ(below->value, -2.0);
    EXPECT_FALSE(edge->clipped);
}

TEST(Sensors, LatencyDropoutsAndCalibration)
{
    SensorModel m = model(100.0);
    m.latency = 0.0035;
    m.dropouts = {{0.05, 0.08}};
    m.noiseRms = 0.1;
    m.seed = 7;
    Sensor s = Sensor::create(m).take();
    SensorModel whole = m;
    whole.dropouts.clear();
    Sensor reference = Sensor::create(whole).take();
    int invalid = 0;
    for (int i = 0; i < 12; ++i) {
        const double t = i * 0.01;
        const auto r = s.sample(t, 1.0, 0.01), full = reference.sample(t, 1.0, 0.01);
        ASSERT_TRUE(r && full);
        EXPECT_DOUBLE_EQ(r->sampledAt, t);
        EXPECT_DOUBLE_EQ(r->availableAt, t + 0.0035);  // the latency, to the rounding of the sum
        // [0.05, 0.08): the samples at 0.05, 0.06 and 0.07 are lost; 0.08 is delivered again.
        const bool lost = i >= 5 && i <= 7;
        EXPECT_EQ(r->valid, !lost) << i;
        if (lost) {
            ++invalid;
            EXPECT_TRUE(std::isnan(r->value));
        } else {
            // The noise of the readings around the dropout is that of the uninterrupted sensor.
            EXPECT_DOUBLE_EQ(r->value, full->value) << i;
        }
    }
    EXPECT_EQ(invalid, 3);

    // A sensor that reads 5 % high with an offset of 0.2: raw = 1.05 x + 0.2. The calibration
    // value = (raw - 0.2) / 1.05 removes both exactly; the uncalibrated reading is off.
    SensorModel biased = model();
    biased.gainError = 0.05;
    biased.bias = 0.2;
    EXPECT_NEAR(readings(biased, 1, 3.0)[0].value, 3.35, 1e-15);
    biased.calibrationGain = 1.0 / 1.05;
    biased.calibrationOffset = -0.2 / 1.05;
    for (double truth : {-4.0, 0.0, 0.123, 3.0})
        EXPECT_NEAR(readings(biased, 1, truth)[0].value, truth, 1e-15);
    // The calibration scales the random part too.
    biased.noiseRms = 0.021;
    EXPECT_NEAR(biased.standardUncertainty(), 0.02, 1e-15);
}

TEST(Sensors, TheSameSeedGivesTheSameReadings)
{
    SensorModel m = model();
    m.noiseRms = 0.3;
    m.seed = 42;
    const std::vector<Reading> a = readings(m, 500, 0.0), b = readings(m, 500, 0.0);
    m.seed = 43;
    const std::vector<Reading> c = readings(m, 500, 0.0);
    ASSERT_EQ(a.size(), b.size());
    int different = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        EXPECT_EQ(a[i].value, b[i].value);  // bit for bit
        different += a[i].value != c[i].value;
    }
    EXPECT_EQ(different, 500);
}

TEST(Sensors, ASensorSamplesAtItsOwnRate)
{
    // A 100 Hz sensor polled every millisecond delivers at every tenth tick.
    Sensor slow = Sensor::create(model(100.0)).take();
    std::vector<int> ticks;
    double t = 0.0;
    for (int i = 0; i < 1000; ++i, t += 1e-3)  // t accumulates rounding as a simulation's clock does
        if (auto r = slow.sample(t, double(i), 1e-3)) {
            ticks.push_back(i);
            EXPECT_DOUBLE_EQ(r->value, double(i));
            EXPECT_DOUBLE_EQ(r->sampledAt, t);
        }
    ASSERT_EQ(ticks.size(), 100u);
    for (size_t k = 0; k < ticks.size(); ++k)
        EXPECT_EQ(ticks[k], static_cast<int>(10 * k));
    // 300 Hz against a 1 kHz clock: the instants k / 300 s fall on the nearest tick, 300 per
    // second, at intervals of 3 or 4 ticks.
    Sensor odd = Sensor::create(model(300.0)).take();
    int count = 0, last = -10;
    for (int i = 0; i < 1000; ++i)
        if (odd.sample(i * 1e-3, 0.0, 1e-3)) {
            if (count > 0) {
                EXPECT_TRUE(i - last == 3 || i - last == 4) << i;
                EXPECT_EQ(i, static_cast<int>(std::lround(count / 300.0 * 1000.0)));
            }
            last = i;
            ++count;
        }
    EXPECT_EQ(count, 300);
    // A sensor faster than the clock that polls it delivers one reading per tick.
    Sensor fast = Sensor::create(model(10000.0)).take();
    count = 0;
    for (int i = 0; i < 100; ++i)
        count += fast.sample(i * 1e-3, 0.0, 1e-3).has_value();
    EXPECT_EQ(count, 100);
}

TEST(Sensors, AModelThatDescribesNoSensorIsRefused)
{
    EXPECT_TRUE(model().validate());
    SensorModel m = model(0.0);
    EXPECT_FALSE(Sensor::create(m));
    m = model();
    m.noiseRms = -1.0;
    EXPECT_FALSE(Sensor::create(m));
    m = model();
    m.rangeMin = 1.0;
    m.rangeMax = 1.0;
    EXPECT_FALSE(Sensor::create(m));
    m = model();
    m.calibrationGain = 0.0;
    EXPECT_FALSE(Sensor::create(m));
    m = model();
    m.dropouts = {{2.0, 1.0}};
    EXPECT_FALSE(Sensor::create(m));
    m = model();
    m.gainError = -1.0;
    EXPECT_FALSE(Sensor::create(m));
    m = model();
    m.latency = -0.1;
    auto refused = Sensor::create(m);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("position sensor"), std::string::npos);
}
