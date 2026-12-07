#pragma once
// The inverse design's fast model (REQ-CHAT-20261206-024, -026; optics/WaveDesign.h): shared by
// the single-condition algorithms (WaveDesign.cpp) and the multi-condition design
// (WaveConditions.cpp). Internal to the wave engine: not an interface for callers.
#include "dsp/FourierTransform.h"
#include "optics/WaveDesign.h"

#include <cmath>
#include <functional>
#include <string>
#include <vector>

namespace resonant::optics::wavedesign_detail {

// The fast model: N × N cells, the element's field u = a e^{i(φ + χ)} (a the amplitude a cell
// carries, √W; χ the incident phase and, for the Fresnel geometry, the single transform's input
// chirp k r²/2z), and the output E = shift(F(shift(u)))/N, whose |E|² is the power in each
// output cell (Parseval). The adjoint is N · shift(F⁻¹(shift(G))).
class FastModel {
public:
    // `free` (N × N, optional): cells outside the signal region whose light is not weighed at all
    // (another condition's picture lands there).
    FastModel(const WaveDesignProblem& p, double outsideWeight, const std::vector<unsigned char>* free = nullptr)
        : n_(p.input.nx), plan_(p.input.nx, p.input.nx) {
        const WaveField& in = p.input;
        const double cell = std::sqrt(in.dx * in.dy);
        amplitude_.resize(n_ * n_);
        chi_.resize(n_ * n_);
        const double k = in.wavenumber();
        for (std::size_t j = 0; j < n_; ++j)
            for (std::size_t i = 0; i < n_; ++i) {
                const std::size_t q = i + n_ * j;
                amplitude_[q] = std::abs(in.u[q]) * cell;
                chi_[q] = std::arg(in.u[q]);
                if (p.geometry == WaveDesignGeometry::Fresnel) {
                    const double x = in.x(i), y = in.y(j);
                    chi_[q] += k * (x * x + y * y) / (2.0 * p.distance);
                }
            }
        power_ = 0.0;
        for (double a : amplitude_) power_ += a * a;
        // The target, zero outside the signal region, scaled to the incident power.
        signal_ = p.signal;
        target_.assign(p.target.begin(), p.target.end());
        double sum = 0.0;
        for (std::size_t q = 0; q < target_.size(); ++q) {
            if (!signal_[q]) target_[q] = 0.0;
            sum += target_[q];
        }
        for (double& t : target_) t *= power_ / sum;
        weight_.resize(n_ * n_);
        for (std::size_t q = 0; q < weight_.size(); ++q)
            weight_[q] = signal_[q] ? 1.0 : (free && q < free->size() && (*free)[q] ? 0.0 : outsideWeight);
    }

    std::size_t n() const { return n_; }
    double power() const { return power_; }
    const std::vector<double>& amplitude() const { return amplitude_; }
    const std::vector<double>& target() const { return target_; }
    const std::vector<unsigned char>& signal() const { return signal_; }
    const std::vector<double>& chi() const { return chi_; }

    void field(const std::vector<double>& phase, std::vector<dsp::Complex>& u) const {
        u.resize(n_ * n_);
        for (std::size_t q = 0; q < u.size(); ++q) u[q] = std::polar(amplitude_[q], phase[q] + chi_[q]);
    }
    void forward(std::vector<dsp::Complex>& data, compute::ThreadPool* pool) const {
        dsp::fftShift(data, n_, n_);  // N even: the same permutation both ways
        plan_.forward(data, pool);
        dsp::fftShift(data, n_, n_);
        const double s = 1.0 / static_cast<double>(n_);
        for (dsp::Complex& c : data) c *= s;
    }
    void adjoint(std::vector<dsp::Complex>& data, compute::ThreadPool* pool) const {
        dsp::fftShift(data, n_, n_);
        plan_.inverse(data, pool);
        dsp::fftShift(data, n_, n_);
        const double s = static_cast<double>(n_);
        for (dsp::Complex& c : data) c *= s;
    }

    // L = Σ w (I − sT)² / P₀² with the best s; the gradient when asked.
    double error(const std::vector<double>& phase, std::vector<double>* gradient, compute::ThreadPool* pool) const {
        std::vector<dsp::Complex> u, e;
        output(phase, u, e, pool);
        double it = 0.0, tt = 0.0;
        scaleMoments(e, it, tt);
        return residual(u, e, tt > 0.0 ? it / tt : 0.0, gradient, pool);
    }

    // The element's field u and the output E for a phase.
    void output(const std::vector<double>& phase, std::vector<dsp::Complex>& u, std::vector<dsp::Complex>& e,
                compute::ThreadPool* pool) const {
        field(phase, u);
        e = u;
        forward(e, pool);
    }
    // Σ w I T and Σ w T²: the best scale of the target is their ratio (several conditions sharing
    // one scale add theirs).
    void scaleMoments(const std::vector<dsp::Complex>& e, double& it, double& tt) const {
        for (std::size_t q = 0; q < e.size(); ++q) {
            it += weight_[q] * std::norm(e[q]) * target_[q];
            tt += weight_[q] * target_[q] * target_[q];
        }
    }
    // D = Σ_signal I / P₀, the share of the incident power in the signal region, and its gradient
    // −2 Im(h* u)/P₀ with h = P†[1_signal E].
    double signalShare(const std::vector<dsp::Complex>& u, const std::vector<dsp::Complex>& e, std::vector<double>* gradient,
                       compute::ThreadPool* pool) const {
        double d = 0.0;
        std::vector<dsp::Complex> h(e.size(), dsp::Complex(0.0, 0.0));
        for (std::size_t q = 0; q < e.size(); ++q)
            if (signal_[q]) {
                d += std::norm(e[q]);
                h[q] = e[q];
            }
        if (gradient) {
            adjoint(h, pool);
            gradient->resize(u.size());
            for (std::size_t q = 0; q < u.size(); ++q) (*gradient)[q] = -2.0 * std::imag(std::conj(h[q]) * u[q]) / power_;
        }
        return d / power_;
    }
    // L for the output E at the target scale s, and its gradient (e is consumed).
    double residual(const std::vector<dsp::Complex>& u, std::vector<dsp::Complex>& e, double s, std::vector<double>* gradient,
                    compute::ThreadPool* pool) const {
        double l = 0.0;
        const double p2 = power_ * power_;
        for (std::size_t q = 0; q < e.size(); ++q) {
            const double r = std::norm(e[q]) - s * target_[q];
            l += weight_[q] * r * r;
            if (gradient) e[q] *= 2.0 * weight_[q] * r;
        }
        if (gradient) {
            adjoint(e, pool);
            gradient->resize(u.size());
            for (std::size_t q = 0; q < u.size(); ++q) (*gradient)[q] = -2.0 * std::imag(std::conj(e[q]) * u[q]) / p2;
        }
        return l / p2;
    }

private:
    std::size_t n_;
    dsp::FftPlan2D plan_;
    std::vector<double> amplitude_, chi_, target_, weight_;
    std::vector<unsigned char> signal_;
    double power_ = 0.0;
};

// The problem with its signal region filled in (the target above 10⁻³ of its peak, grown by one cell).
WaveDesignProblem prepared(const WaveDesignProblem& problem);

// Limited-memory BFGS with backtracking to the Armijo condition (Nocedal & Wright, alg. 7.4 and
// 3.1), from x, for at most `iterations` steps; each step's value appended to `history` under
// `stage`. `objective` returns the value and fills the gradient. Stops when a step gains less than
// 10⁻¹² of the value, or when no step along the direction lowers it. Fails only when cancelled.
using Objective = std::function<double(const std::vector<double>& x, std::vector<double>& gradient)>;
Status minimizeLbfgs(const Objective& objective, std::vector<double>& x, std::size_t iterations, const std::string& stage,
                     std::vector<WaveDesignIterate>& history, const WaveDesignProgress* progress, double from, double to);

}  // namespace resonant::optics::wavedesign_detail
