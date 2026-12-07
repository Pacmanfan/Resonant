#pragma once
// Discrete Fourier transforms of any length, in one and two dimensions (REQ-CHAT-20261206-022,
// RES-WOPT-003, ADR-000338 decision 2): the CPU reference that the wave-optics engine and any
// other user build on. dsp::fft (Spectrum.h) stays the radix-2 transform it is.
//
// Conventions (those of numpy.fft and of Goodman's Fourier optics with e^{-i2πfx} forward):
//   forward   X[k] = Σ_j x[j] exp(-2πi jk/n)          (no normalization)
//   inverse   x[j] = (1/n) Σ_k X[k] exp(+2πi jk/n)
// so inverse(forward(x)) = x and Σ|x|² = (1/n) Σ|X|² (Parseval).
//
// Algorithm: a mixed-radix Cooley-Tukey decimation in time over the factors 4, 2, 3, 5 and 7
// (any other prime factor up to 31 by its direct butterfly); a length with a larger prime
// factor goes through Bluestein's chirp-z transform as a convolution of a power-of-two length.
// Twiddle factors are evaluated directly (cos, sin of 2πj/n), never by recurrence, so the
// error grows like ε log n.
//
// Two dimensions: a row-column transform on a row-major grid (x fastest). Rows, then columns
// (gathered into a contiguous buffer), are spread over a compute::ThreadPool; each row or column
// is transformed by exactly one thread with the same plan, so the result is bit-identical for
// any number of threads.
//
// Plans are immutable after construction and may be shared between threads; every transform
// takes its own scratch (scratchSize() elements).
#include <complex>
#include <cstddef>
#include <memory>
#include <vector>

namespace resonant::compute {
class ThreadPool;
}

namespace resonant::dsp {

using Complex = std::complex<double>;

class FftPlan {
public:
    explicit FftPlan(std::size_t n);
    ~FftPlan();
    FftPlan(const FftPlan&) = delete;
    FftPlan& operator=(const FftPlan&) = delete;

    std::size_t size() const { return n_; }
    // True when the length has a prime factor beyond the direct butterflies (Bluestein).
    bool usesBluestein() const;
    // The factors of the Cooley-Tukey decomposition (empty for Bluestein).
    const std::vector<std::size_t>& factors() const { return factors_; }
    // Elements of scratch a transform needs.
    std::size_t scratchSize() const;

    // In place; scratch must hold scratchSize() elements and must not alias data.
    void forward(Complex* data, Complex* scratch) const;
    void inverse(Complex* data, Complex* scratch) const;
    // Convenience forms that allocate their scratch.
    void forward(std::vector<Complex>& data) const;
    void inverse(std::vector<Complex>& data) const;

private:
    void transform(Complex* data, Complex* scratch, bool inverse) const;
    void cooleyTukey(const Complex* in, std::size_t stride, Complex* out, std::size_t n, std::size_t factorIndex,
                     bool inverse) const;

    std::size_t n_ = 0;
    std::vector<std::size_t> factors_;
    std::vector<Complex> twiddles_;  // exp(-2πi j/n), j = 0..n-1
    struct Bluestein;
    std::unique_ptr<Bluestein> bluestein_;
};

// A two-dimensional transform of an nx × ny row-major grid (index x + nx*y).
class FftPlan2D {
public:
    FftPlan2D(std::size_t nx, std::size_t ny);
    std::size_t nx() const { return rows_.size(); }
    std::size_t ny() const { return columns_.size(); }

    // In place over data (nx*ny elements). pool may be null (one thread).
    void forward(std::vector<Complex>& data, compute::ThreadPool* pool = nullptr) const;
    void inverse(std::vector<Complex>& data, compute::ThreadPool* pool = nullptr) const;

private:
    void transform(std::vector<Complex>& data, compute::ThreadPool* pool, bool inverse) const;
    FftPlan rows_;     // length nx
    FftPlan columns_;  // length ny
};

// The direct O(n²) DFT with the same conventions: the reference the tests compare against.
std::vector<Complex> directDft(const std::vector<Complex>& x, bool inverse = false);

// Reorders a transform so that the zero frequency is in the middle (index n/2), and back.
void fftShift(std::vector<Complex>& data, std::size_t nx, std::size_t ny);
void ifftShift(std::vector<Complex>& data, std::size_t nx, std::size_t ny);

// The signed frequency index of bin k of an n-point transform: k for k < (n+1)/2, k - n after.
long frequencyIndex(std::size_t k, std::size_t n);

}  // namespace resonant::dsp
