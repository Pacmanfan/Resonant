// The Fourier transforms of any length (REQ-CHAT-20261206-022, RES-WOPT-003): against the direct
// DFT, Parseval's theorem, the inverse, two dimensions against two one-dimensional passes, and the
// same bits on any number of threads.
#include "compute/ThreadPool.h"
#include "dsp/FourierTransform.h"

#include <gtest/gtest.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>

using resonant::dsp::Complex;
using resonant::dsp::FftPlan;
using resonant::dsp::FftPlan2D;

namespace {

std::vector<Complex> randomSignal(std::size_t n, unsigned seed) {
    std::mt19937_64 random(seed);
    std::normal_distribution<double> normal(0.0, 1.0);
    std::vector<Complex> x(n);
    for (auto& v : x) v = {normal(random), normal(random)};
    return x;
}

double maxError(const std::vector<Complex>& a, const std::vector<Complex>& b) {
    double worst = 0.0, scale = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        worst = std::max(worst, std::abs(a[i] - b[i]));
        scale = std::max(scale, std::abs(b[i]));
    }
    return worst / std::max(scale, 1e-300);
}

}  // namespace

// Every length from 1 to 130 and a set of awkward ones (primes beyond the direct butterflies go
// through Bluestein's algorithm) agrees with the direct DFT to rounding: the relative error
// stays below 1e-12, where an error in a twiddle or an index would be of order one.
TEST(FourierTransform, EveryLengthAgreesWithTheDirectTransform) {
    std::vector<std::size_t> lengths;
    for (std::size_t n = 1; n <= 130; ++n) lengths.push_back(n);
    for (std::size_t n : {243u, 256u, 343u, 360u, 480u, 509u, 625u, 961u, 1000u, 1021u, 1024u}) lengths.push_back(n);
    for (std::size_t n : lengths) {
        const FftPlan plan(n);
        const auto x = randomSignal(n, 17 + static_cast<unsigned>(n));
        auto forward = x;
        plan.forward(forward);
        EXPECT_LT(maxError(forward, resonant::dsp::directDft(x)), 1e-12) << "n = " << n;
        auto back = forward;
        plan.inverse(back);
        EXPECT_LT(maxError(back, x), 1e-12) << "n = " << n;
    }
    EXPECT_FALSE(FftPlan(1024).usesBluestein());
    EXPECT_FALSE(FftPlan(961).usesBluestein());  // 31²: the largest direct factor
    EXPECT_TRUE(FftPlan(1021).usesBluestein());  // a prime beyond it
    EXPECT_TRUE(FftPlan(509).usesBluestein());
}

// Parseval: Σ|x|² = (1/n) Σ|X|², and a single frequency lands in its own bin.
TEST(FourierTransform, ParsevalHoldsAndASingleFrequencyLandsInItsBin) {
    for (std::size_t n : {64u, 100u, 127u, 1009u}) {
        const FftPlan plan(n);
        const auto x = randomSignal(n, 3);
        auto spectrum = x;
        plan.forward(spectrum);
        double energy = 0.0, spectral = 0.0;
        for (std::size_t i = 0; i < n; ++i) {
            energy += std::norm(x[i]);
            spectral += std::norm(spectrum[i]);
        }
        EXPECT_NEAR(spectral / static_cast<double>(n), energy, 1e-10 * energy) << "n = " << n;

        const std::size_t bin = n / 3;
        std::vector<Complex> tone(n);
        for (std::size_t j = 0; j < n; ++j) {
            const double angle = 2.0 * M_PI * static_cast<double>(bin * j % n) / static_cast<double>(n);
            tone[j] = {std::cos(angle), std::sin(angle)};
        }
        plan.forward(tone);
        for (std::size_t k = 0; k < n; ++k)
            EXPECT_NEAR(std::abs(tone[k]), k == bin ? static_cast<double>(n) : 0.0, 1e-9 * static_cast<double>(n));
    }
}

// The 2D transform equals transforming every row and then every column, for sizes with a
// Bluestein length, and its result is the same to the last bit on one thread and on eight.
TEST(FourierTransform, TwoDimensionsAreRowsThenColumnsAndTheSameOnAnyNumberOfThreads) {
    const std::size_t nx = 48, ny = 37;  // 37 is prime: Bluestein for the columns
    const auto x = randomSignal(nx * ny, 5);
    auto expected = x;
    const FftPlan rows(nx), columns(ny);
    for (std::size_t y = 0; y < ny; ++y) {
        std::vector<Complex> row(expected.begin() + y * nx, expected.begin() + (y + 1) * nx);
        rows.forward(row);
        std::copy(row.begin(), row.end(), expected.begin() + y * nx);
    }
    for (std::size_t c = 0; c < nx; ++c) {
        std::vector<Complex> column(ny);
        for (std::size_t y = 0; y < ny; ++y) column[y] = expected[y * nx + c];
        columns.forward(column);
        for (std::size_t y = 0; y < ny; ++y) expected[y * nx + c] = column[y];
    }
    const FftPlan2D plan(nx, ny);
    auto single = x;
    plan.forward(single);
    EXPECT_LT(maxError(single, expected), 1e-13);

    resonant::compute::ThreadPool pool(8);
    auto threaded = x;
    plan.forward(threaded, &pool);
    for (std::size_t i = 0; i < x.size(); ++i) ASSERT_EQ(threaded[i], single[i]) << "sample " << i;

    plan.inverse(threaded, &pool);
    EXPECT_LT(maxError(threaded, x), 1e-12);
}

// fftShift puts the zero frequency at n/2 and ifftShift undoes it for odd and even sizes;
// frequencyIndex gives the signed index of each bin.
TEST(FourierTransform, ShiftsAndFrequencyIndicesFollowTheUsualConvention) {
    for (std::size_t n : {6u, 7u}) {
        std::vector<Complex> data(n * 1);
        for (std::size_t i = 0; i < n; ++i) data[i] = static_cast<double>(i);
        auto shifted = data;
        resonant::dsp::fftShift(shifted, n, 1);
        EXPECT_EQ(shifted[n / 2], Complex(0.0, 0.0));
        resonant::dsp::ifftShift(shifted, n, 1);
        EXPECT_EQ(shifted, data);
    }
    EXPECT_EQ(resonant::dsp::frequencyIndex(0, 8), 0);
    EXPECT_EQ(resonant::dsp::frequencyIndex(3, 8), 3);
    EXPECT_EQ(resonant::dsp::frequencyIndex(4, 8), -4);
    EXPECT_EQ(resonant::dsp::frequencyIndex(7, 8), -1);
    EXPECT_EQ(resonant::dsp::frequencyIndex(3, 7), 3);
    EXPECT_EQ(resonant::dsp::frequencyIndex(4, 7), -3);
}

// The time of a 1024 × 1024 transform on one thread and on every thread (the perf lane).
TEST(FourierTransform, DISABLED_BenchmarkAMegapixelTransform) {
    const std::size_t n = 1024;
    std::vector<Complex> data = randomSignal(n * n, 9);
    const FftPlan2D plan(n, n);
    const auto start = std::chrono::steady_clock::now();
    plan.forward(data);
    const double single = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    resonant::compute::ThreadPool pool(resonant::compute::resolveThreads(0));
    const auto again = std::chrono::steady_clock::now();
    plan.inverse(data, &pool);
    const double threaded = std::chrono::duration<double>(std::chrono::steady_clock::now() - again).count();
    std::printf("1024 x 1024 FFT: %.3f s on one thread, %.3f s on %d threads\n", single, threaded, pool.threads());
    EXPECT_GT(single, 0.0);
}
