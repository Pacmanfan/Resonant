// State estimation (REQ-CHAT-20261128-127): the Kalman filter against the closed form of a
// scalar random walk and against its own reported covariance over a long seeded run, velocity
// reconstruction from position readings, fusion of two sensors, loss of measurement, the
// Luenberger observer's decay, and the extended filter on a pendulum at large amplitude.
#include "control/Controllers.h"
#include "control/Estimators.h"
#include "optimization/Random.h"
#include "oscillators/NonlinearNetwork.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::control;

namespace {

constexpr double kPi = 3.14159265358979323846;

Eigen::MatrixXd scalar(double v)
{
    return Eigen::MatrixXd::Constant(1, 1, v);
}

Eigen::VectorXd vec(std::initializer_list<double> values)
{
    Eigen::VectorXd v(static_cast<Eigen::Index>(values.size()));
    Eigen::Index i = 0;
    for (double x : values)
        v(i++) = x;
    return v;
}

// x[k+1] = a x[k] + w, y = x + v: one state, no input.
LinearSystem scalarSystem(double a = 1.0)
{
    LinearSystem s;
    s.A = scalar(a);
    s.B.resize(1, 0);
    s.C = scalar(1.0);
    s.sampleTime = 1.0;
    return s;
}

// m x'' + c x' + k x = F, states (x, v), outputs position and speed, sampled exactly (ZOH).
LinearSystem sampledOscillator(double m, double c, double k, double period)
{
    LinearSystem s;
    s.A.resize(2, 2);
    s.A << 0.0, 1.0, -k / m, -c / m;
    s.B.resize(2, 1);
    s.B << 0.0, 1.0 / m;
    s.C = Eigen::MatrixXd::Identity(2, 2);
    return discretize(s, period).take();
}

}  // namespace

TEST(Estimators, TheSteadyStateOfAScalarRandomWalkIsTheClosedForm)
{
    // x[k+1] = x[k] + w (variance Q), y = x + v (variance R). The a-priori covariance obeys
    // P = P - P^2 / (P + R) + Q, i.e. P^2 - Q P - Q R = 0: P = (Q + sqrt(Q^2 + 4 Q R)) / 2, and
    // the gain is K = P / (P + R); the a-posteriori covariance (1 - K) P = P R / (P + R).
    for (const auto& [q, r] : std::vector<std::pair<double, double>>{{0.01, 0.25}, {1.0, 1.0}, {4.0, 0.01}}) {
        const double p = (q + std::sqrt(q * q + 4 * q * r)) / 2;
        auto steady = steadyStateKalman(scalarSystem(), scalar(q), scalar(r));
        ASSERT_TRUE(steady) << steady.message();
        // The doubling recursion stops when P satisfies the Riccati equation to 1e-12 relative.
        EXPECT_NEAR(steady.value().covariance(0, 0) / p, 1.0, 1e-12);
        EXPECT_NEAR(steady.value().gain(0, 0), p / (p + r), 1e-12);
        EXPECT_NEAR(steady.value().posterior(0, 0) / (p * r / (p + r)), 1.0, 1e-12);
    }
    // Q = R = 1: the golden ratio.
    EXPECT_NEAR(steadyStateKalman(scalarSystem(), scalar(1.0), scalar(1.0)).value().covariance(0, 0), (1 + std::sqrt(5.0)) / 2, 1e-12);

    // An unstable mode that no output sees: its covariance grows without bound; refused.
    LinearSystem hidden;
    hidden.A.resize(2, 2);
    hidden.A << 1.1, 0.0, 0.0, 0.5;
    hidden.B.resize(2, 0);
    hidden.C.resize(1, 2);
    hidden.C << 0.0, 1.0;
    hidden.sampleTime = 1.0;
    auto refused = steadyStateKalman(hidden, Eigen::MatrixXd::Identity(2, 2), scalar(1.0));
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("not detectable"), std::string::npos) << refused.message();
    // A random walk that no output sees grows linearly: refused as well (no steady state).
    hidden.A(0, 0) = 1.0;
    EXPECT_FALSE(steadyStateKalman(hidden, Eigen::MatrixXd::Identity(2, 2), scalar(1.0)));
    // A stable hidden mode is fine: its covariance settles at Q / (1 - a^2).
    hidden.A(0, 0) = 0.5;
    auto settled = steadyStateKalman(hidden, Eigen::MatrixXd::Identity(2, 2), scalar(1.0));
    ASSERT_TRUE(settled) << settled.message();
    EXPECT_NEAR(settled.value().covariance(0, 0), 1.0 / (1.0 - 0.25), 1e-11);
    // Unusable arguments.
    EXPECT_FALSE(steadyStateKalman(scalarSystem(), scalar(-1.0), scalar(1.0)));
    EXPECT_FALSE(steadyStateKalman(scalarSystem(), scalar(1.0), scalar(0.0)));
    EXPECT_FALSE(steadyStateKalman(scalarSystem(), Eigen::MatrixXd::Identity(2, 2), scalar(1.0)));
    LinearSystem continuous = scalarSystem();
    continuous.sampleTime = 0.0;
    EXPECT_FALSE(steadyStateKalman(continuous, scalar(1.0), scalar(1.0)));
}

TEST(Estimators, TheFiltersErrorMatchesItsCovarianceAndTheInnovationsAreConsistent)
{
    // The random walk with Q = 0.01, R = 0.25 over 50000 seeded samples, the filter built on
    // the true model. Its error after the update is a first-order autoregression with the
    // coefficient a = 1 - K = 0.82, so of n samples n (1 - a^2) / (1 + a^2) = 0.2 n count as
    // independent for the variance: its estimate scatters by sqrt(2 / (0.2 n)) = 1.4 %. The
    // innovations are white: the mean of the normalized innovation squared (chi-square, one
    // degree of freedom, variance 2) scatters by sqrt(2 / n) = 0.63 %. Three of each are allowed.
    const double q = 0.01, r = 0.25;
    const int n = 50000;
    const double p = (q + std::sqrt(q * q + 4 * q * r)) / 2, gain = p / (p + r), posterior = p * r / (p + r);
    optimization::Random random(20261128);
    const auto run = [&](double assumedQ, double& errorVariance, double& meanNis, double& reported) {
        auto filter = KalmanFilter::create(scalarSystem(), scalar(assumedQ), vec({0.0}), scalar(1.0));
        ASSERT_TRUE(filter) << filter.message();
        KalmanFilter f = filter.take();
        EXPECT_TRUE(std::isnan(f.lastInnovationNorm()));
        double x = 0.3, e2 = 0.0, nis = 0.0;
        int counted = 0;
        for (int k = 0; k < n; ++k) {
            x += std::sqrt(q) * random.normal();
            ASSERT_TRUE(f.predict(Eigen::VectorXd()));
            ASSERT_TRUE(f.update({{0, x + std::sqrt(r) * random.normal(), r}}));
            if (k >= 200) {  // past the initial transient
                e2 += (f.state()(0) - x) * (f.state()(0) - x);
                nis += f.lastInnovationNorm();
                ++counted;
            }
        }
        errorVariance = e2 / counted;
        meanNis = nis / counted;
        reported = f.covariance()(0, 0);
        EXPECT_EQ(f.lastInnovationCount(), 1);
    };
    double errorVariance = 0.0, meanNis = 0.0, reported = 0.0;
    run(q, errorVariance, meanNis, reported);
    const double a = 1.0 - gain;
    EXPECT_NEAR(reported / posterior, 1.0, 1e-12);  // the filter's covariance has reached the closed form
    EXPECT_NEAR(errorVariance / reported, 1.0, 3 * std::sqrt(2.0 * (1 + a * a) / ((1 - a * a) * n)));
    EXPECT_NEAR(meanNis, 1.0, 3 * std::sqrt(2.0 / n));
    // A filter told that the process is a hundred times quieter than it is reports a
    // covariance far below its real error; the innovation statistic shows it (well above 1).
    double wrongVariance = 0.0, wrongNis = 0.0, wrongReported = 0.0;
    run(q / 100.0, wrongVariance, wrongNis, wrongReported);
    // Measured: a mean of 1.96 where 1 +- 0.019 is consistent.
    EXPECT_GT(wrongVariance, 3.0 * wrongReported);
    EXPECT_GT(wrongNis, 1.5);
    EXPECT_GT(wrongVariance, errorVariance);  // and it is a worse estimate than the matched filter's
}

TEST(Estimators, PositionReadingsReconstructTheVelocity)
{
    // A lightly damped oscillator (wn = 20 rad/s, zeta = 0.01) under a known force and a small
    // random force (the process noise the filter is told about), its position read every 2 ms
    // with 1 mm of noise. The filter starts at rest while the mass is at 50 mm moving at
    // -1 m/s. The open-loop model with the same wrong initial state keeps its error for
    // 1 / (zeta wn) = 5 s; the filter removes it within a few samples.
    const double m = 1.0, k = 400.0, c = 2 * 0.01 * 20.0, period = 0.002, sigma = 1e-3, forceNoise = 0.05;
    const LinearSystem s = sampledOscillator(m, c, k, period);
    const Eigen::MatrixXd q = s.B * s.B.transpose() * forceNoise * forceNoise;
    auto created = KalmanFilter::create(s, q, vec({0.0, 0.0}), Eigen::MatrixXd::Identity(2, 2));
    ASSERT_TRUE(created) << created.message();
    KalmanFilter f = created.take();
    optimization::Random random(5);
    Eigen::VectorXd x = vec({0.05, -1.0}), open = vec({0.0, 0.0});
    double filterV2 = 0.0, openV2 = 0.0, filterX2 = 0.0;
    int counted = 0;
    const int n = 2000;  // 4 s
    for (int i = 0; i < n; ++i) {
        ASSERT_TRUE(f.update({{0, x(0) + sigma * random.normal(), sigma * sigma}}));
        if (i >= n / 4) {
            filterV2 += std::pow(f.state()(1) - x(1), 2);
            filterX2 += std::pow(f.state()(0) - x(0), 2);
            openV2 += std::pow(open(1) - x(1), 2);
            ++counted;
        }
        const Eigen::VectorXd u = vec({2.0 * std::sin(12.0 * i * period)});
        x = s.A * x + s.B * (u + vec({forceNoise * random.normal()}));
        open = s.A * open + s.B * u;
        ASSERT_TRUE(f.predict(u));
    }
    const double filterRms = std::sqrt(filterV2 / counted), openRms = std::sqrt(openV2 / counted);
    // Measured: 0.0085 m/s against 0.55 m/s for the open-loop model.
    EXPECT_LT(filterRms, openRms / 50.0);
    EXPECT_GT(openRms, 0.3);
    // The error of the unmeasured velocity is what the steady covariance says (the errors are
    // strongly correlated in time: about 100 independent samples, 20 % at three sigma), and
    // the position estimate is better than a single reading.
    auto steady = steadyStateKalman([&] {
        LinearSystem positionOnly = s;
        positionOnly.C = s.C.row(0);
        return positionOnly;
    }(), q, scalar(sigma * sigma));
    ASSERT_TRUE(steady) << steady.message();
    // The loop ends on a prediction (a priori). The filter's own recursion is within 1e-4 of the
    // steady state after these 2000 samples (the error covariance of a mode with zeta = 0.01
    // settles slowly); after 20000 it is there to 1e-9.
    EXPECT_NEAR(f.covariance()(1, 1) / steady.value().covariance(1, 1), 1.0, 2e-4);
    for (int i = 0; i < 18000; ++i) {
        ASSERT_TRUE(f.update({{0, 0.0, sigma * sigma}}));
        ASSERT_TRUE(f.predict(vec({0.0})));
    }
    EXPECT_NEAR(f.covariance()(1, 1) / steady.value().covariance(1, 1), 1.0, 1e-9);
    EXPECT_NEAR(f.covariance()(0, 0) / steady.value().covariance(0, 0), 1.0, 1e-9);
    EXPECT_LT(steady.value().iterations, 20);
    EXPECT_NEAR(filterRms / std::sqrt(steady.value().posterior(1, 1)), 1.0, 0.2);
    EXPECT_LT(std::sqrt(filterX2 / counted), 0.5 * sigma);
}

TEST(Estimators, TwoSensorsFuseToTheInformationSum)
{
    // A static state (A = 1, Q = 0) measured n1 times with the variance R1 and n2 times with
    // R2, from a prior P0: the information adds, 1 / P = 1 / P0 + n1 / R1 + n2 / R2, and the
    // estimate is the information-weighted mean, whatever the order of the updates.
    const double p0 = 100.0, r1 = 0.04, r2 = 0.25;
    LinearSystem two = scalarSystem();
    two.C.resize(2, 1);
    two.C << 1.0, 1.0;  // both sensors read the state
    KalmanFilter f = KalmanFilter::create(two, scalar(0.0), vec({0.0}), scalar(p0)).take();
    const double z1[3] = {1.02, 0.97, 1.05}, z2[2] = {1.3, 0.8};
    ASSERT_TRUE(f.update({{0, z1[0], r1}, {1, z2[0], r2}}));  // both at once
    ASSERT_TRUE(f.predict(Eigen::VectorXd()));
    ASSERT_TRUE(f.update({{0, z1[1], r1}}));                  // the fast sensor alone
    ASSERT_TRUE(f.predict(Eigen::VectorXd()));
    ASSERT_TRUE(f.update({{1, z2[1], r2}}));                  // one after the other
    ASSERT_TRUE(f.update({{0, z1[2], r1}}));
    const double information = 1 / p0 + 3 / r1 + 2 / r2;
    EXPECT_NEAR(f.covariance()(0, 0), 1 / information, 1e-15);
    EXPECT_NEAR(f.state()(0), ((z1[0] + z1[1] + z1[2]) / r1 + (z2[0] + z2[1]) / r2) / information, 1e-13);
    // One reading of each on a diffuse prior: 1 / P = 1 / R1 + 1 / R2, below either variance.
    KalmanFilter pair = KalmanFilter::create(two, scalar(0.0), vec({0.0}), scalar(1e12)).take();
    ASSERT_TRUE(pair.update({{0, 1.0, r1}, {1, 1.0, r2}}));
    EXPECT_NEAR(pair.covariance()(0, 0), 1 / (1 / r1 + 1 / r2), 1e-12);
    EXPECT_LT(pair.covariance()(0, 0), std::min(r1, r2));
    EXPECT_EQ(pair.lastInnovationCount(), 2);

    // A random walk (Q = 0.01) watched by a fast, noisy sensor (every sample, R = 0.25) and a
    // slow, accurate one (every fifth sample, R = 0.01): the covariance after the update at
    // the instants where both report is below that of either sensor alone at the same instants.
    const auto steadyCovariance = [&](bool fast, bool slow) {
        KalmanFilter g = KalmanFilter::create(two, scalar(0.01), vec({0.0}), scalar(1.0)).take();
        double p = 0.0;
        for (int i = 0; i < 400; ++i) {
            EXPECT_TRUE(g.predict(Eigen::VectorXd()));
            std::vector<KalmanFilter::Measurement> z;
            if (fast)
                z.push_back({0, 0.0, 0.25});
            if (slow && i % 5 == 0)
                z.push_back({1, 0.0, 0.01});
            EXPECT_TRUE(g.update(z));
            if (i % 5 == 0)
                p = g.covariance()(0, 0);
        }
        return p;
    };
    const double both = steadyCovariance(true, true), fastOnly = steadyCovariance(true, false), slowOnly = steadyCovariance(false, true);
    // The fast one alone settles at the closed form P R / (P + R) of the random walk.
    const double pf = (0.01 + std::sqrt(0.0001 + 4 * 0.01 * 0.25)) / 2;
    EXPECT_NEAR(fastOnly, pf * 0.25 / (pf + 0.25), 1e-12);
    // The slow one alone: five predictions between updates, P+ = (P+ + 5 Q) R / (P+ + 5 Q + R),
    // i.e. P+^2 + 5 Q P+ - 5 Q R = 0.
    EXPECT_NEAR(slowOnly, (-0.05 + std::sqrt(0.0025 + 4 * 0.05 * 0.01)) / 2, 1e-12);
    // Both, by the same recursion written in information form: P- = P+ + Q, then
    // 1 / P+ = 1 / P- + 1 / R1 (+ 1 / R2 at every fifth sample).
    double inverse = 1.0, atJoint = 0.0;  // 1 / P, from P0 = 1
    for (int i = 0; i < 400; ++i) {
        inverse = 1 / (1 / inverse + 0.01);
        inverse += 1 / 0.25 + (i % 5 == 0 ? 1 / 0.01 : 0.0);
        if (i % 5 == 0)
            atJoint = 1 / inverse;
    }
    EXPECT_NEAR(both, atJoint, 1e-15);
    // Lower than either alone: 0.0079 against 0.0085 (slow) and 0.045 (fast); and, with the
    // prediction P- finite, below the information sum of the two readings alone.
    EXPECT_LT(both, 0.95 * slowOnly);
    EXPECT_LT(both, 0.2 * fastOnly);
    EXPECT_LT(both, 1 / (1 / 0.25 + 1 / 0.01));
}

TEST(Estimators, WithoutMeasurementsTheCovarianceGrowsAndTheEstimateFollowsTheModel)
{
    const LinearSystem s = sampledOscillator(1.0, 0.4, 400.0, 0.002);
    const Eigen::MatrixXd q = Eigen::MatrixXd::Identity(2, 2) * 1e-8;
    KalmanFilter f = KalmanFilter::create(s, q, vec({0.01, 0.0}), Eigen::MatrixXd::Identity(2, 2) * 1e-6).take();
    for (int i = 0; i < 50; ++i) {
        ASSERT_TRUE(f.update({{0, 0.01, 1e-6}}));
        ASSERT_TRUE(f.predict(vec({1.0})));
    }
    // A dropout of 100 samples: update with nothing, predict. The estimate is the model run
    // from the last estimate; the covariance is A^n P A^T^n + sum A^i Q A^T^i, and its trace
    // grows monotonically here (Q > 0 and the model is nearly lossless).
    Eigen::VectorXd model = f.state();
    Eigen::MatrixXd p = f.covariance();
    double trace = p.trace();
    const double atStart = trace;
    for (int i = 0; i < 100; ++i) {
        const Eigen::MatrixXd before = f.covariance();
        ASSERT_TRUE(f.update({}));
        EXPECT_EQ(f.covariance(), before);  // an empty update changes nothing
        ASSERT_TRUE(f.predict(vec({1.0})));
        model = s.A * model + s.B * vec({1.0});
        p = s.A * p * s.A.transpose() + q;
        EXPECT_LT((f.covariance() - p).cwiseAbs().maxCoeff(), 1e-15 * p.cwiseAbs().maxCoeff());
        EXPECT_GT(f.covariance().trace(), trace);
        trace = f.covariance().trace();
    }
    EXPECT_LT((f.state() - model).cwiseAbs().maxCoeff(), 1e-15);
    EXPECT_GT(trace, 5.0 * atStart);
    // The first reading after the dropout brings the position's variance back below the sensor's.
    const double before = f.covariance()(0, 0);
    ASSERT_TRUE(f.update({{0, f.state()(0), 1e-6}}));
    EXPECT_LT(f.covariance()(0, 0), before);
    EXPECT_LT(f.covariance()(0, 0), 1e-6);
    // For a random walk the growth is exactly Q per missed sample.
    KalmanFilter walk = KalmanFilter::create(scalarSystem(), scalar(0.01), vec({0.0}), scalar(0.5)).take();
    for (int i = 0; i < 7; ++i)
        ASSERT_TRUE(walk.predict(Eigen::VectorXd()));
    EXPECT_NEAR(walk.covariance()(0, 0), 0.5 + 7 * 0.01, 1e-15);

    // Refused: a measurement of an output that does not exist, a variance of zero, a lost
    // reading passed as a number, an input of the wrong size, a continuous model.
    EXPECT_FALSE(f.update({{5, 0.0, 1.0}}));
    EXPECT_FALSE(f.update({{0, 0.0, 0.0}}));
    EXPECT_FALSE(f.update({{0, std::nan(""), 1.0}}));
    EXPECT_FALSE(f.predict(Eigen::VectorXd()));
    LinearSystem continuous = s;
    continuous.sampleTime = 0.0;
    EXPECT_FALSE(KalmanFilter::create(continuous, q, vec({0.0, 0.0}), q));
    EXPECT_FALSE(KalmanFilter::create(s, q, vec({0.0}), q));
    Eigen::MatrixXd asymmetric = q;
    asymmetric(0, 1) = 1e-8;
    EXPECT_FALSE(KalmanFilter::create(s, asymmetric, vec({0.0, 0.0}), q));
    // An output with direct feedthrough (an acceleration) needs the input at the update.
    LinearSystem accelerometer = s;
    accelerometer.C.resize(1, 2);
    accelerometer.C << -400.0, -0.4;
    accelerometer.D = scalar(1.0);
    KalmanFilter g = KalmanFilter::create(accelerometer, q, vec({0.01, 0.0}), Eigen::MatrixXd::Identity(2, 2) * 1e-6).take();
    EXPECT_FALSE(g.update({{0, 0.0, 1e-4}}));
    ASSERT_TRUE(g.update({{0, -400.0 * 0.01 + 2.5, 1e-4}}, vec({2.5})));  // exactly the predicted reading
    EXPECT_NEAR(g.state()(0), 0.01, 1e-15);
    EXPECT_NEAR(g.lastInnovationNorm(), 0.0, 1e-20);
}

TEST(Estimators, TheLuenbergerObserversErrorDecaysWithItsPlacedPoles)
{
    // The observer's error obeys e[k+1] = (A - L C) e[k]. With the poles at rho e^{+-j pi/8}
    // the matrix (A - L C)^16 is rho^16 times the identity (its eigenvalues are rho^16 e^{+-2 pi j}
    // and it is diagonalizable), so the error shrinks by exactly rho^16 every 16 samples.
    const LinearSystem s = sampledOscillator(1.0, 0.4, 400.0, 0.005);
    const double rho = 0.8;
    auto gain = placeObserverPoles(s, {std::polar(rho, kPi / 8), std::polar(rho, -kPi / 8)}, 0);
    ASSERT_TRUE(gain) << gain.message();
    auto created = LuenbergerObserver::create(s, gain.value(), 0, vec({0.0, 0.0}));
    ASSERT_TRUE(created) << created.message();
    LuenbergerObserver observer = created.take();
    Eigen::VectorXd x = vec({0.02, -0.5});
    std::vector<double> error;
    for (int k = 0; k < 81; ++k) {
        error.push_back((observer.state() - x).norm());
        const Eigen::VectorXd u = vec({3.0 * std::cos(0.07 * k)});
        ASSERT_TRUE(observer.step(u, x(0)));
        x = s.A * x + s.B * u;
    }
    for (int k = 0; k + 16 < 81; k += 16)
        EXPECT_NEAR(error[static_cast<size_t>(k + 16)] / error[static_cast<size_t>(k)], std::pow(rho, 16), 1e-9) << k;  // 0.028 per 16 samples
    EXPECT_LT(error[80] / error[0], 2e-8);  // rho^80 = 1.8e-8: the estimate has converged on the state
    // Two real poles 0.5 and 0.6: the error ends on the slower mode, a factor 0.6 per sample.
    auto real = placeObserverPoles(s, {{0.5, 0.0}, {0.6, 0.0}}, 0);
    ASSERT_TRUE(real);
    LuenbergerObserver slow = LuenbergerObserver::create(s, real.value(), 0, vec({0.0, 0.0})).take();
    x = vec({0.02, -0.5});
    double previous = 0.0, ratio = 0.0;
    for (int k = 0; k < 40; ++k) {
        const double e = (slow.state() - x).norm();
        ratio = previous > 0.0 ? e / previous : 0.0;
        previous = e;
        ASSERT_TRUE(slow.step(vec({0.0}), x(0)));
        x = s.A * x;
    }
    EXPECT_NEAR(ratio, 0.6, 1e-3);  // the faster mode is (0.5 / 0.6)^39 = 8e-4 of it by then
    // Without measurements the error evolves with the plant's own poles (radius e^{-zeta wn T}
    // = 0.999 per sample): it does not decay on the observer's time scale.
    LuenbergerObserver blind = LuenbergerObserver::create(s, gain.value(), 0, vec({0.0, 0.0})).take();
    x = vec({0.02, -0.5});
    const double initial = (blind.state() - x).norm();
    for (int k = 0; k < 80; ++k) {
        ASSERT_TRUE(blind.predictOnly(vec({0.0})));
        x = s.A * x;
    }
    // The error's energy k e_x^2 + m e_v^2 decays as e^{-2 zeta wn t} up to a ripple of the
    // relative size of zeta = 0.01 (the dissipation c v^2 is not uniform over a cycle; measured
    // 1.8 %): by 15 % over these 0.4 s, where the observer with measurements has removed
    // eight orders of magnitude.
    const Eigen::VectorXd e = blind.state() - x;
    const double energy = 400.0 * e(0) * e(0) + e(1) * e(1), initialEnergy = 400.0 * 0.02 * 0.02 + 0.25;
    EXPECT_NEAR(energy / initialEnergy, std::exp(-2 * 0.2 * 80 * 0.005), 0.03);
    EXPECT_GT(e.norm(), 0.02 * initial);  // the norm itself swings between position (small numbers) and velocity
    EXPECT_FALSE(LuenbergerObserver::create(s, vec({1.0}), 0, vec({0.0, 0.0})));
    EXPECT_FALSE(LuenbergerObserver::create(s, gain.value(), 3, vec({0.0, 0.0})));
    EXPECT_FALSE(observer.step(vec({0.0}), std::nan("")));
    EXPECT_FALSE(observer.step(Eigen::VectorXd(), 0.0));
}

TEST(Estimators, TheExtendedFilterEqualsTheLinearOneOnALinearModel)
{
    // On a linear model the extended filter is the Kalman filter: the Runge-Kutta flow is the
    // matrix exponential (to (wn T / 8)^5 per step with eight steps per sample, 1e-10) and its
    // central-difference Jacobian is e^{AT} (to rounding / h, 1e-10).
    const double m = 1.0, c = 0.4, k = 400.0, period = 0.01;
    auto model = oscillators::stateModel(oscillators::duffingNetwork({m, c, k, 0.0}));
    ASSERT_TRUE(model) << model.message();
    LinearSystem s = sampledOscillator(m, c, k, period);
    const Eigen::MatrixXd q = Eigen::MatrixXd::Identity(2, 2) * 1e-6, p0 = Eigen::MatrixXd::Identity(2, 2) * 1e-2;
    KalmanFilter linear = KalmanFilter::create(s, q, vec({0.0, 0.0}), p0).take();
    auto created = ExtendedKalmanFilter::create(model.value(), period, q, vec({0.0, 0.0}), p0, 8);
    ASSERT_TRUE(created) << created.message();
    ExtendedKalmanFilter extended = created.take();
    optimization::Random random(3);
    for (int i = 0; i < 300; ++i) {
        const double force = 5.0 * std::sin(0.3 * i), z = 0.05 * std::cos(0.2 * i) + 1e-3 * random.normal();
        ASSERT_TRUE(linear.update({{0, z, 1e-6}}));
        ASSERT_TRUE(extended.update({{0, z, 1e-6}}, {force}));
        EXPECT_NEAR(extended.lastInnovationNorm(), linear.lastInnovationNorm(), 1e-5 * (1 + linear.lastInnovationNorm()));
        ASSERT_TRUE(linear.predict(vec({force})));
        ASSERT_TRUE(extended.predict({force}));
    }
    EXPECT_LT((extended.state() - linear.state()).cwiseAbs().maxCoeff(), 1e-8);
    EXPECT_LT((extended.covariance() - linear.covariance()).cwiseAbs().maxCoeff(), 1e-8 * linear.covariance().cwiseAbs().maxCoeff());
    EXPECT_NEAR(extended.time(), 3.0, 1e-12);
    // Refusals.
    EXPECT_FALSE(ExtendedKalmanFilter::create(model.value(), 0.0, q, vec({0.0, 0.0}), p0));
    EXPECT_FALSE(ExtendedKalmanFilter::create(model.value(), period, q, vec({0.0}), p0));
    EXPECT_FALSE(ExtendedKalmanFilter::create(model.value(), period, q, vec({0.0, 0.0}), p0, 0));
    EXPECT_FALSE(extended.predict({}));
    EXPECT_FALSE(extended.update({{9, 0.0, 1.0}}, {0.0}));
}

TEST(Estimators, TheExtendedFilterTracksAPendulumAtLargeAmplitudeWhereTheLinearizedOneDoesNot)
{
    // A pendulum (L = 1 m) released at 2.4 rad: its period is 1.5 times the small-angle
    // 2 pi sqrt(L / g) = 2.0 s. The angle is read every 0.1 s with 0.05 rad of noise. Both
    // filters are given the same Q, R and initial covariance; the linear one is built on the
    // linearization at rest (theta'' = -(g / L) theta), whose model runs ahead of the pendulum.
    oscillators::Pendulum pendulum;
    pendulum.damping = 0.0;
    auto model = oscillators::stateModel(oscillators::pendulumNetwork(pendulum));
    ASSERT_TRUE(model) << model.message();
    const double period = 0.1, sigma = 0.05;
    auto lin = linearize(model.value(), {0.0, 0.0}, {0.0});
    ASSERT_TRUE(lin);
    EXPECT_NEAR(lin.value().system.A(1, 0), -pendulum.gravity / pendulum.length, 1e-7);
    const LinearSystem atRest = discretize(lin.value().system, period).take();
    const Eigen::MatrixXd q = Eigen::Vector2d(1e-6, 1e-4).asDiagonal(), p0 = Eigen::MatrixXd::Identity(2, 2) * 0.1;
    const Eigen::VectorXd start = vec({2.0, 0.0});  // both start 0.4 rad off
    KalmanFilter linear = KalmanFilter::create(atRest, q, start, p0).take();
    ExtendedKalmanFilter extended = ExtendedKalmanFilter::create(model.value(), period, q, start, p0, 4).take();

    dynamics::IntegrationOptions fine;
    fine.step = 1e-3;
    dynamics::Integrator truth(fine);
    const dynamics::Rhs rhs = [&](double t, const dynamics::Vector& x, dynamics::Vector& dx) { model.value().derivative(t, x, {0.0}, dx); };
    dynamics::Vector x{2.4, 0.0};
    optimization::Random random(17);
    double t = 0.0, linearAngle = 0.0, linearRate = 0.0, extendedAngle = 0.0, extendedRate = 0.0, nis = 0.0, crossings = 0.0, previous = x[0];
    int counted = 0;
    const int n = 300;  // 30 s
    for (int i = 0; i < n; ++i) {
        const double z = x[0] + sigma * random.normal();
        ASSERT_TRUE(linear.update({{0, z, sigma * sigma}}));
        ASSERT_TRUE(extended.update({{0, z, sigma * sigma}}, {0.0}));
        if (i >= 50) {
            linearAngle += std::pow(linear.state()(0) - x[0], 2);
            linearRate += std::pow(linear.state()(1) - x[1], 2);
            extendedAngle += std::pow(extended.state()(0) - x[0], 2);
            extendedRate += std::pow(extended.state()(1) - x[1], 2);
            nis += extended.lastInnovationNorm();
            ++counted;
        }
        ASSERT_TRUE(linear.predict(vec({0.0})));
        ASSERT_TRUE(extended.predict({0.0}));
        ASSERT_TRUE(truth.advance(rhs, t, x, (i + 1) * period));
        crossings += (previous < 0.0) != (x[0] < 0.0);
        previous = x[0];
    }
    // The simulated pendulum itself: zero crossings every half period, T = 1.5 * 2.006 s.
    EXPECT_NEAR(30.0 / (crossings / 2), 1.5 * 2 * kPi * std::sqrt(pendulum.length / pendulum.gravity), 0.25);
    const double la = std::sqrt(linearAngle / counted), lr = std::sqrt(linearRate / counted);
    const double ea = std::sqrt(extendedAngle / counted), er = std::sqrt(extendedRate / counted);
    // Measured: the extended filter 0.017 rad and 0.041 rad/s (mean normalized innovation
    // squared 0.93); the filter on the linearization 1.6 rad and 3.6 rad/s - with the same
    // small Q it trusts a model whose period is wrong by a third and loses the pendulum.
    EXPECT_LT(ea, sigma);         // better than a single reading
    EXPECT_GT(la, 3.0 * ea);
    EXPECT_GT(lr, 3.0 * er);
    EXPECT_LT(nis / counted, 2.0);  // the extended filter's innovations are consistent with its covariance
}
