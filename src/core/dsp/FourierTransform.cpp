#include "dsp/FourierTransform.h"

#include "compute/ThreadPool.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace resonant::dsp {

namespace {

constexpr double kTwoPi = 6.283185307179586476925286766559;
// Prime factors up to this are transformed by their direct butterfly; a larger one sends the
// length through Bluestein's algorithm.
constexpr std::size_t kLargestDirectFactor = 31;

Complex unitRoot(std::size_t j, std::size_t n) {
    // exp(-2πi j/n), evaluated directly for every j.
    const double angle = -kTwoPi * static_cast<double>(j % n) / static_cast<double>(n);
    return {std::cos(angle), std::sin(angle)};
}

std::size_t nextPowerOfTwo(std::size_t n) {
    std::size_t m = 1;
    while (m < n) m <<= 1;
    return m;
}

}  // namespace

struct FftPlan::Bluestein {
    std::size_t m = 0;                 // the convolution length, a power of two ≥ 2n − 1
    std::unique_ptr<FftPlan> inner;    // the plan of length m
    std::vector<Complex> chirp;        // exp(-iπ k²/n), k = 0..n−1
    std::vector<Complex> kernel;       // the transform of the conjugate chirp, wrapped to length m
};

FftPlan::FftPlan(std::size_t n) : n_(n) {
    if (n == 0) throw std::invalid_argument("FftPlan: the length must be at least 1");
    std::size_t rest = n;
    while (rest % 4 == 0) {
        factors_.push_back(4);
        rest /= 4;
    }
    for (std::size_t p : {2, 3, 5, 7}) {
        while (rest % p == 0) {
            factors_.push_back(p);
            rest /= p;
        }
    }
    for (std::size_t p = 11; p <= kLargestDirectFactor && rest > 1; p += 2) {
        while (rest % p == 0) {
            factors_.push_back(p);
            rest /= p;
        }
    }
    if (rest > 1) {
        // A prime factor beyond the direct butterflies: Bluestein's chirp-z transform.
        factors_.clear();
        bluestein_ = std::make_unique<Bluestein>();
        Bluestein& b = *bluestein_;
        b.m = nextPowerOfTwo(2 * n - 1);
        b.inner = std::make_unique<FftPlan>(b.m);
        b.chirp.resize(n);
        const std::size_t period = 2 * n;  // exp(-iπ k²/n) depends on k² mod 2n only
        for (std::size_t k = 0; k < n; ++k) {
            const std::size_t k2 = static_cast<std::size_t>((static_cast<unsigned long long>(k) * k) % period);
            const double angle = -kTwoPi * 0.5 * static_cast<double>(k2) / static_cast<double>(n);
            b.chirp[k] = {std::cos(angle), std::sin(angle)};
        }
        b.kernel.assign(b.m, Complex(0.0, 0.0));
        b.kernel[0] = std::conj(b.chirp[0]);
        for (std::size_t k = 1; k < n; ++k) {
            b.kernel[k] = std::conj(b.chirp[k]);
            b.kernel[b.m - k] = std::conj(b.chirp[k]);
        }
        std::vector<Complex> scratch(b.inner->scratchSize());
        b.inner->forward(b.kernel.data(), scratch.data());
        return;
    }
    twiddles_.resize(n);
    for (std::size_t j = 0; j < n; ++j) twiddles_[j] = unitRoot(j, n);
}

FftPlan::~FftPlan() = default;

bool FftPlan::usesBluestein() const { return bluestein_ != nullptr; }

std::size_t FftPlan::scratchSize() const {
    if (bluestein_) return bluestein_->m + bluestein_->inner->scratchSize();
    return n_;
}

void FftPlan::forward(Complex* data, Complex* scratch) const { transform(data, scratch, false); }
void FftPlan::inverse(Complex* data, Complex* scratch) const { transform(data, scratch, true); }

void FftPlan::forward(std::vector<Complex>& data) const {
    if (data.size() != n_) throw std::invalid_argument("FftPlan::forward: the data length differs from the plan's");
    std::vector<Complex> scratch(scratchSize());
    forward(data.data(), scratch.data());
}

void FftPlan::inverse(std::vector<Complex>& data) const {
    if (data.size() != n_) throw std::invalid_argument("FftPlan::inverse: the data length differs from the plan's");
    std::vector<Complex> scratch(scratchSize());
    inverse(data.data(), scratch.data());
}

void FftPlan::transform(Complex* data, Complex* scratch, bool inverse) const {
    if (n_ == 1) return;
    // The inverse is the conjugate of the forward transform of the conjugate, divided by n.
    if (inverse)
        for (std::size_t j = 0; j < n_; ++j) data[j] = std::conj(data[j]);
    if (bluestein_) {
        const Bluestein& b = *bluestein_;
        Complex* a = scratch;
        Complex* innerScratch = scratch + b.m;
        for (std::size_t k = 0; k < n_; ++k) a[k] = data[k] * b.chirp[k];
        std::fill(a + n_, a + b.m, Complex(0.0, 0.0));
        b.inner->forward(a, innerScratch);
        for (std::size_t k = 0; k < b.m; ++k) a[k] *= b.kernel[k];
        b.inner->inverse(a, innerScratch);
        for (std::size_t k = 0; k < n_; ++k) data[k] = a[k] * b.chirp[k];
    } else {
        cooleyTukey(data, 1, scratch, n_, 0, false);
        std::copy(scratch, scratch + n_, data);
    }
    if (inverse) {
        const double scale = 1.0 / static_cast<double>(n_);
        for (std::size_t j = 0; j < n_; ++j) data[j] = std::conj(data[j]) * scale;
    }
}

// Decimation in time (the structure of Singleton's and kissfft's mixed-radix transforms): the n
// samples in[0], in[stride], ... split into p sequences of every p-th sample, each transformed
// (length m = n/p) into out[q*m .. q*m+m), then combined:
//   X[k + s*m] = Σ_q W_n^{qk} Y_q[k] W_p^{qs},  W_n = exp(-2πi/n).
void FftPlan::cooleyTukey(const Complex* in, std::size_t stride, Complex* out, std::size_t n, std::size_t factorIndex,
                          bool inverse) const {
    if (n == 1) {
        out[0] = in[0];
        return;
    }
    const std::size_t p = factors_[factorIndex];
    const std::size_t m = n / p;
    for (std::size_t q = 0; q < p; ++q) cooleyTukey(in + q * stride, stride * p, out + q * m, m, factorIndex + 1, inverse);

    const std::size_t step = n_ / n;  // W_n^x = W_N^{x * step}
    if (p == 2) {
        for (std::size_t k = 0; k < m; ++k) {
            const Complex t0 = out[k];
            const Complex t1 = out[m + k] * twiddles_[k * step];
            out[k] = t0 + t1;
            out[m + k] = t0 - t1;
        }
        return;
    }
    if (p == 4) {
        for (std::size_t k = 0; k < m; ++k) {
            const Complex t0 = out[k];
            const Complex t1 = out[m + k] * twiddles_[k * step];
            const Complex t2 = out[2 * m + k] * twiddles_[2 * k * step];
            const Complex t3 = out[3 * m + k] * twiddles_[3 * k * step];
            const Complex a = t0 + t2, b = t0 - t2, c = t1 + t3;
            // (t1 - t3) times W_4 = -i
            const Complex d(t1.imag() - t3.imag(), t3.real() - t1.real());
            out[k] = a + c;
            out[m + k] = b + d;
            out[2 * m + k] = a - c;
            out[3 * m + k] = b - d;
        }
        return;
    }
    Complex t[kLargestDirectFactor];
    const std::size_t rootStep = n_ / p;  // W_p^y = W_N^{y * rootStep}
    for (std::size_t k = 0; k < m; ++k) {
        for (std::size_t q = 0; q < p; ++q) t[q] = out[q * m + k] * twiddles_[q * k * step];
        for (std::size_t s = 0; s < p; ++s) {
            Complex sum = t[0];
            for (std::size_t q = 1; q < p; ++q) sum += t[q] * twiddles_[((q * s) % p) * rootStep];
            out[s * m + k] = sum;
        }
    }
}

FftPlan2D::FftPlan2D(std::size_t nx, std::size_t ny) : rows_(nx), columns_(ny) {}

void FftPlan2D::forward(std::vector<Complex>& data, compute::ThreadPool* pool) const { transform(data, pool, false); }
void FftPlan2D::inverse(std::vector<Complex>& data, compute::ThreadPool* pool) const { transform(data, pool, true); }

void FftPlan2D::transform(std::vector<Complex>& data, compute::ThreadPool* pool, bool inverse) const {
    const std::size_t nx = rows_.size(), ny = columns_.size();
    if (data.size() != nx * ny) throw std::invalid_argument("FftPlan2D: the data size differs from nx × ny");
    const auto rowBody = [&](std::size_t begin, std::size_t end) {
        std::vector<Complex> scratch(rows_.scratchSize());
        for (std::size_t y = begin; y < end; ++y) {
            if (inverse)
                rows_.inverse(data.data() + y * nx, scratch.data());
            else
                rows_.forward(data.data() + y * nx, scratch.data());
        }
    };
    // Columns in blocks of eight, gathered into contiguous buffers (one pass over each row).
    constexpr std::size_t kBlock = 8;
    const std::size_t blocks = (nx + kBlock - 1) / kBlock;
    const auto columnBody = [&](std::size_t begin, std::size_t end) {
        std::vector<Complex> scratch(columns_.scratchSize());
        std::vector<Complex> buffer(kBlock * ny);
        for (std::size_t block = begin; block < end; ++block) {
            const std::size_t x0 = block * kBlock;
            const std::size_t width = std::min(kBlock, nx - x0);
            for (std::size_t y = 0; y < ny; ++y)
                for (std::size_t c = 0; c < width; ++c) buffer[c * ny + y] = data[y * nx + x0 + c];
            for (std::size_t c = 0; c < width; ++c) {
                if (inverse)
                    columns_.inverse(buffer.data() + c * ny, scratch.data());
                else
                    columns_.forward(buffer.data() + c * ny, scratch.data());
            }
            for (std::size_t y = 0; y < ny; ++y)
                for (std::size_t c = 0; c < width; ++c) data[y * nx + x0 + c] = buffer[c * ny + y];
        }
    };
    if (pool) {
        pool->run(ny, rowBody);
        pool->run(blocks, columnBody);
    } else {
        rowBody(0, ny);
        columnBody(0, blocks);
    }
}

std::vector<Complex> directDft(const std::vector<Complex>& x, bool inverse) {
    const std::size_t n = x.size();
    std::vector<Complex> out(n);
    for (std::size_t k = 0; k < n; ++k) {
        Complex sum(0.0, 0.0);
        for (std::size_t j = 0; j < n; ++j) {
            const Complex w = unitRoot(static_cast<std::size_t>((static_cast<unsigned long long>(j) * k) % n), n);
            sum += x[j] * (inverse ? std::conj(w) : w);
        }
        out[k] = inverse ? sum / static_cast<double>(n) : sum;
    }
    return out;
}

namespace {

void shift(std::vector<Complex>& data, std::size_t nx, std::size_t ny, std::size_t sx, std::size_t sy) {
    if (data.size() != nx * ny) throw std::invalid_argument("fftShift: the data size differs from nx × ny");
    std::vector<Complex> out(data.size());
    for (std::size_t y = 0; y < ny; ++y)
        for (std::size_t x = 0; x < nx; ++x) out[((y + sy) % ny) * nx + (x + sx) % nx] = data[y * nx + x];
    data.swap(out);
}

}  // namespace

void fftShift(std::vector<Complex>& data, std::size_t nx, std::size_t ny) { shift(data, nx, ny, nx / 2, ny / 2); }

void ifftShift(std::vector<Complex>& data, std::size_t nx, std::size_t ny) {
    shift(data, nx, ny, nx - nx / 2, ny - ny / 2);
}

long frequencyIndex(std::size_t k, std::size_t n) {
    return k < (n + 1) / 2 ? static_cast<long>(k) : static_cast<long>(k) - static_cast<long>(n);
}

}  // namespace resonant::dsp
