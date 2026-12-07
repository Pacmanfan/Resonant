#include "optics/WaveDesign.h"

#include "dsp/FourierTransform.h"
#include "optics/WavePropagation.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <deque>
#include <numeric>
#include <random>

namespace resonant::optics {

namespace {

constexpr double kPi = 3.141592653589793238462643383280;
constexpr double kTwoPi = 2.0 * kPi;

std::string format(const char* f, double a = 0.0, double b = 0.0, double c = 0.0, double d = 0.0) {
    char text[512];
    std::snprintf(text, sizeof text, f, a, b, c, d);
    return text;
}

double wrap(double p) {
    double w = std::fmod(p, kTwoPi);
    if (w < 0.0) w += kTwoPi;
    return w;
}

bool cancelled(const WaveDesignProgress* progress) {
    return progress && progress->cancel && progress->cancel->load();
}

void report(const WaveDesignProgress* progress, double fraction, const std::string& stage) {
    if (progress && progress->report) progress->report(std::clamp(fraction, 0.0, 1.0), stage);
}

// The fast model: N × N cells, the element's field u = a e^{i(φ + χ)} (a the amplitude a cell
// carries, √W; χ the incident phase and, for the Fresnel geometry, the single transform's input
// chirp k r²/2z), and the output E = shift(F(shift(u)))/N, whose |E|² is the power in each
// output cell (Parseval). The adjoint is N · shift(F⁻¹(shift(G))).
class FastModel {
public:
    FastModel(const WaveDesignProblem& p, double outsideWeight) : n_(p.input.nx), plan_(p.input.nx, p.input.nx) {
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
        for (std::size_t q = 0; q < weight_.size(); ++q) weight_[q] = signal_[q] ? 1.0 : outsideWeight;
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
        std::vector<dsp::Complex> u;
        field(phase, u);
        std::vector<dsp::Complex> e = u;
        forward(e, pool);
        double it = 0.0, tt = 0.0;
        for (std::size_t q = 0; q < e.size(); ++q) {
            const double i = std::norm(e[q]);
            it += weight_[q] * i * target_[q];
            tt += weight_[q] * target_[q] * target_[q];
        }
        const double s = tt > 0.0 ? it / tt : 0.0;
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

std::vector<unsigned char> defaultSignal(const std::vector<double>& target, std::size_t n) {
    const double peak = *std::max_element(target.begin(), target.end());
    std::vector<unsigned char> core(target.size(), 0), grown(target.size(), 0);
    for (std::size_t q = 0; q < target.size(); ++q) core[q] = target[q] > 1e-3 * peak;
    for (std::size_t j = 0; j < n; ++j)
        for (std::size_t i = 0; i < n; ++i) {
            bool any = false;
            for (int b = -1; b <= 1 && !any; ++b)
                for (int a = -1; a <= 1 && !any; ++a) {
                    const long ii = static_cast<long>(i) + a, jj = static_cast<long>(j) + b;
                    if (ii >= 0 && jj >= 0 && ii < static_cast<long>(n) && jj < static_cast<long>(n))
                        any = core[static_cast<std::size_t>(ii) + n * static_cast<std::size_t>(jj)];
                }
            grown[i + n * j] = any;
        }
    return grown;
}

// The problem with its signal region filled in.
WaveDesignProblem prepared(const WaveDesignProblem& p) {
    WaveDesignProblem q = p;
    if (q.signal.empty()) q.signal = defaultSignal(q.target, q.input.nx);
    return q;
}

// One iteration of the iterative Fourier transform: the output's amplitude replaced by the
// target's inside the signal region (its phase kept), the outside scaled by `freedom`, and back;
// the element keeps the phase of the result.
void iftaStep(const FastModel& m, std::vector<double>& phase, double freedom, compute::ThreadPool* pool) {
    std::vector<dsp::Complex> e;
    m.field(phase, e);
    m.forward(e, pool);
    const std::vector<double>& t = m.target();
    for (std::size_t q = 0; q < e.size(); ++q) {
        if (m.signal()[q]) {
            const double a = std::abs(e[q]);
            e[q] = a > 0.0 ? e[q] * (std::sqrt(t[q]) / a) : dsp::Complex(std::sqrt(t[q]), 0.0);
        } else {
            e[q] *= freedom;
        }
    }
    m.adjoint(e, pool);
    for (std::size_t q = 0; q < e.size(); ++q) phase[q] = wrap(std::arg(e[q]) - m.chi()[q]);
}

class GerchbergSaxton final : public WaveDesignAlgorithm {
public:
    std::string id() const override { return "gerchberg-saxton"; }
    std::string name() const override { return "Gerchberg–Saxton (iterative Fourier transform)"; }
    std::string description() const override {
        return "Alternates between the element and the output plane: the output keeps its phase and takes the target's amplitude; "
               "the element keeps its amplitude and takes the result's phase. With amplitude freedom, the light outside the "
               "target region is left partly free (MRAF), trading efficiency for uniformity.";
    }
    Status improve(const WaveDesignProblem& problem, const WaveDesignSettings& settings, std::vector<double>& phase,
                   std::vector<WaveDesignIterate>& history, compute::ThreadPool* pool, const WaveDesignProgress* progress,
                   double from, double to) const override {
        const FastModel m(problem, 1.0);
        std::vector<double> best = phase;
        double bestError = m.error(phase, nullptr, pool);
        const double freedom = std::clamp(settings.freedom, 0.0, 1.0);
        for (std::size_t k = 0; k < settings.iterations; ++k) {
            if (cancelled(progress)) return Status::failure("the design was cancelled");
            iftaStep(m, phase, freedom, pool);
            const double err = m.error(phase, nullptr, pool);
            history.push_back({id(), k + 1, err});
            if (err < bestError) {
                bestError = err;
                best = phase;
            }
            report(progress, from + (to - from) * static_cast<double>(k + 1) / static_cast<double>(settings.iterations), id());
        }
        phase = best;
        return Status::success();
    }
};

class AdjointGradient final : public WaveDesignAlgorithm {
public:
    std::string id() const override { return "adjoint-gradient"; }
    std::string name() const override { return "Adjoint gradient (L-BFGS)"; }
    std::string description() const override {
        return "Minimizes the squared difference between the output and the scaled target by limited-memory BFGS on the phase; the "
               "gradient comes from one forward and one adjoint propagation, exact for the sampled element.";
    }
    Status improve(const WaveDesignProblem& problem, const WaveDesignSettings& settings, std::vector<double>& phase,
                   std::vector<WaveDesignIterate>& history, compute::ThreadPool* pool, const WaveDesignProgress* progress,
                   double from, double to) const override {
        const FastModel m(problem, std::max(0.0, settings.outsideWeight));
        const std::size_t n = phase.size();
        std::vector<double> g, gNew, d(n), x = phase, xNew(n);
        double f = m.error(x, &g, pool);
        std::deque<std::vector<double>> sList, yList;
        std::deque<double> rho;
        const std::size_t memory = 7;
        for (std::size_t k = 0; k < settings.iterations; ++k) {
            if (cancelled(progress)) return Status::failure("the design was cancelled");
            // The two-loop recursion: d = −H g.
            std::vector<double> q = g;
            std::vector<double> alpha(sList.size());
            for (std::size_t h = sList.size(); h-- > 0;) {
                alpha[h] = rho[h] * std::inner_product(sList[h].begin(), sList[h].end(), q.begin(), 0.0);
                for (std::size_t i = 0; i < n; ++i) q[i] -= alpha[h] * yList[h][i];
            }
            double gamma = 1.0;
            if (!sList.empty()) {
                const double yy = std::inner_product(yList.back().begin(), yList.back().end(), yList.back().begin(), 0.0);
                gamma = yy > 0.0 ? 1.0 / (rho.back() * yy) : 1.0;
            } else {
                // The first step turns the phase by at most 0.3 rad.
                double gmax = 0.0;
                for (double v : g) gmax = std::max(gmax, std::abs(v));
                gamma = gmax > 0.0 ? 0.3 / gmax : 1.0;
            }
            for (double& v : q) v *= gamma;
            for (std::size_t h = 0; h < sList.size(); ++h) {
                const double beta = rho[h] * std::inner_product(yList[h].begin(), yList[h].end(), q.begin(), 0.0);
                for (std::size_t i = 0; i < n; ++i) q[i] += sList[h][i] * (alpha[h] - beta);
            }
            for (std::size_t i = 0; i < n; ++i) d[i] = -q[i];
            double slope = std::inner_product(g.begin(), g.end(), d.begin(), 0.0);
            if (!(slope < 0.0)) {  // not a descent direction: restart from the gradient
                sList.clear();
                yList.clear();
                rho.clear();
                for (std::size_t i = 0; i < n; ++i) d[i] = -g[i];
                slope = -std::inner_product(g.begin(), g.end(), g.begin(), 0.0);
                if (!(slope < 0.0)) break;
            }
            // Backtracking to the Armijo condition.
            double step = 1.0, fNew = f;
            bool accepted = false;
            for (int t = 0; t < 30; ++t) {
                for (std::size_t i = 0; i < n; ++i) xNew[i] = x[i] + step * d[i];
                fNew = m.error(xNew, &gNew, pool);
                if (fNew <= f + 1e-4 * step * slope) {
                    accepted = true;
                    break;
                }
                step *= 0.5;
            }
            if (!accepted) break;
            std::vector<double> s(n), y(n);
            for (std::size_t i = 0; i < n; ++i) {
                s[i] = xNew[i] - x[i];
                y[i] = gNew[i] - g[i];
            }
            const double sy = std::inner_product(s.begin(), s.end(), y.begin(), 0.0);
            if (sy > 1e-30) {
                sList.push_back(std::move(s));
                yList.push_back(std::move(y));
                rho.push_back(1.0 / sy);
                if (sList.size() > memory) {
                    sList.pop_front();
                    yList.pop_front();
                    rho.pop_front();
                }
            }
            x.swap(xNew);
            g.swap(gNew);
            const bool converged = f - fNew <= 1e-12 * std::max(1.0, f);
            f = fNew;
            history.push_back({id(), k + 1, f});
            report(progress, from + (to - from) * static_cast<double>(k + 1) / static_cast<double>(settings.iterations), id());
            if (converged) break;
        }
        for (std::size_t i = 0; i < n; ++i) phase[i] = wrap(x[i]);
        return Status::success();
    }
};

const GerchbergSaxton kGerchbergSaxton;
const AdjointGradient kAdjointGradient;

// The second moments of a distribution on a grid: its centroid and RMS widths.
struct Moments {
    double cx = 0.0, cy = 0.0, sx = 0.0, sy = 0.0, meanRadius = 0.0;
};
template <typename X, typename Y>
Moments moments(const std::vector<double>& w, std::size_t n, X xOf, Y yOf) {
    Moments m;
    double sum = 0.0;
    for (std::size_t j = 0; j < n; ++j)
        for (std::size_t i = 0; i < n; ++i) {
            const double v = w[i + n * j];
            sum += v;
            m.cx += v * xOf(i);
            m.cy += v * yOf(j);
        }
    if (sum <= 0.0) return m;
    m.cx /= sum;
    m.cy /= sum;
    for (std::size_t j = 0; j < n; ++j)
        for (std::size_t i = 0; i < n; ++i) {
            const double v = w[i + n * j], dx = xOf(i) - m.cx, dy = yOf(j) - m.cy;
            m.sx += v * dx * dx;
            m.sy += v * dy * dy;
            m.meanRadius += v * std::hypot(dx, dy);
        }
    m.sx = std::sqrt(m.sx / sum);
    m.sy = std::sqrt(m.sy / sum);
    m.meanRadius /= sum;
    return m;
}

// The initial phase: flat, random, or a geometric guess that spreads the incident light over
// the target's extent (rays leave the element at x with the direction (f/k) ∂φ/∂x).
std::vector<double> initialPhase(const WaveDesignProblem& p, const std::string& kind, unsigned seed, std::string& chosen) {
    const std::size_t n = p.input.nx;
    std::vector<double> phase(n * n, 0.0);
    const WaveOutputGrid out = waveOutputGrid(p);
    std::string k = kind;
    const std::vector<double>& t = p.target;
    const Moments target = moments(t, n, [&](std::size_t i) { return out.x(i); }, [&](std::size_t j) { return out.y(j); });
    if (k == "auto") {
        const double peak = *std::max_element(t.begin(), t.end());
        std::size_t lit = 0;
        double litSum = 0.0, centre = 0.0;
        std::size_t centreCells = 0;
        for (std::size_t j = 0; j < n; ++j)
            for (std::size_t i = 0; i < n; ++i) {
                const double v = t[i + n * j];
                if (v > 0.1 * peak) {
                    ++lit;
                    litSum += v;
                }
                if (std::hypot(out.x(i) - target.cx, out.y(j) - target.cy) <= 0.3 * target.meanRadius) {
                    centre += v;
                    ++centreCells;
                }
            }
        const double litMean = lit ? litSum / static_cast<double>(lit) : 0.0;
        const double centreMean = centreCells ? centre / static_cast<double>(centreCells) : peak;
        if (static_cast<double>(lit) < 0.01 * static_cast<double>(n * n))
            k = "random";  // sparse targets (spots): no smooth map leads to them
        else if (centreMean < 0.2 * litMean)
            k = "conical";  // hollow targets (rings)
        else
            k = "quadratic";
    }
    chosen = k;
    if (k == "flat") return phase;
    if (k == "random") {
        std::mt19937 gen(seed);
        std::uniform_real_distribution<double> u(0.0, kTwoPi);
        for (double& v : phase) v = u(gen);
        return phase;
    }
    const WaveField& in = p.input;
    std::vector<double> power(n * n);
    for (std::size_t q = 0; q < power.size(); ++q) power[q] = std::norm(in.u[q]);
    const Moments light = moments(power, n, [&](std::size_t i) { return in.x(i); }, [&](std::size_t j) { return in.y(j); });
    const double kz = in.wavenumber() / p.distance;  // ∂φ/∂x = k X / d
    for (std::size_t j = 0; j < n; ++j)
        for (std::size_t i = 0; i < n; ++i) {
            const double x = in.x(i) - light.cx, y = in.y(j) - light.cy;
            double v = kz * (target.cx * x + target.cy * y);
            if (k == "conical") {
                v += kz * target.meanRadius * std::hypot(x, y);
            } else {  // quadratic
                const double ax = light.sx > 0.0 ? target.sx / light.sx : 0.0, ay = light.sy > 0.0 ? target.sy / light.sy : 0.0;
                v += 0.5 * kz * (ax * x * x + ay * y * y);
            }
            phase[i + n * j] = wrap(v);
        }
    return phase;
}

Amplitude bilinear(const std::vector<Amplitude>& v, std::size_t n, double fi, double fj) {
    fi = std::clamp(fi, 0.0, static_cast<double>(n - 1));
    fj = std::clamp(fj, 0.0, static_cast<double>(n - 1));
    const std::size_t i0 = std::min(static_cast<std::size_t>(fi), n - 2), j0 = std::min(static_cast<std::size_t>(fj), n - 2);
    const double a = fi - static_cast<double>(i0), b = fj - static_cast<double>(j0);
    return (1 - a) * (1 - b) * v[i0 + n * j0] + a * (1 - b) * v[i0 + 1 + n * j0] + (1 - a) * b * v[i0 + n * (j0 + 1)] +
           a * b * v[i0 + 1 + n * (j0 + 1)];
}

void computeMetrics(WaveDesignValidation& v, const WaveDesignProblem& p) {
    const std::size_t n = v.grid.nx;
    std::vector<double> t = p.target;
    double tSum = 0.0;
    for (std::size_t q = 0; q < t.size(); ++q) {
        if (!p.signal[q]) t[q] = 0.0;
        tSum += t[q];
    }
    for (double& x : t) x /= tSum;
    double it = 0.0, tt = 0.0, signalPower = 0.0, window = 0.0;
    for (std::size_t q = 0; q < n * n; ++q) {
        window += v.intensity[q];
        if (!p.signal[q]) continue;
        it += v.intensity[q] * t[q];
        tt += t[q] * t[q];
        signalPower += v.intensity[q];
    }
    v.scale = tt > 0.0 ? it / tt : 0.0;
    v.target.resize(n * n);
    v.error.resize(n * n);
    double num = 0.0, den = 0.0, mi = 0.0, mt = 0.0;
    std::size_t count = 0;
    for (std::size_t q = 0; q < n * n; ++q) {
        v.target[q] = v.scale * t[q];
        v.error[q] = v.intensity[q] - v.target[q];
        if (!p.signal[q]) continue;
        num += v.error[q] * v.error[q];
        den += v.target[q] * v.target[q];
        mi += v.intensity[q];
        mt += v.target[q];
        ++count;
    }
    WaveDesignMetrics& m = v.metrics;
    m.rmsError = den > 0.0 ? std::sqrt(num / den) : 1.0;
    if (count) {
        mi /= static_cast<double>(count);
        mt /= static_cast<double>(count);
        double sit = 0.0, sii = 0.0, stt = 0.0;
        for (std::size_t q = 0; q < n * n; ++q) {
            if (!p.signal[q]) continue;
            sit += (v.intensity[q] - mi) * (v.target[q] - mt);
            sii += (v.intensity[q] - mi) * (v.intensity[q] - mi);
            stt += (v.target[q] - mt) * (v.target[q] - mt);
        }
        m.correlation = sii > 0.0 && stt > 0.0 ? sit / std::sqrt(sii * stt) : 0.0;
    }
    const double tPeak = *std::max_element(t.begin(), t.end());
    double lo = 1e300, hi = 0.0, s1 = 0.0, s2 = 0.0;
    std::size_t flat = 0;
    for (std::size_t q = 0; q < n * n; ++q)
        if (t[q] >= 0.9 * tPeak && tPeak > 0.0) {
            lo = std::min(lo, v.intensity[q]);
            hi = std::max(hi, v.intensity[q]);
            const double r = v.intensity[q] / t[q];
            s1 += r;
            s2 += r * r;
            ++flat;
        }
    m.uniformity = flat && hi + lo > 0.0 ? 1.0 - (hi - lo) / (hi + lo) : 0.0;
    if (flat && s1 > 0.0) {
        const double mean = s1 / static_cast<double>(flat);
        m.speckleContrast = std::sqrt(std::max(0.0, s2 / static_cast<double>(flat) - mean * mean)) / mean;
    }
    const double incident = v.energy.incident;
    m.efficiency = incident > 0.0 ? signalPower / incident : 0.0;
    m.windowShare = incident > 0.0 ? window / incident : 0.0;
    m.outsideShare = window > 0.0 ? (window - signalPower) / window : 0.0;
    v.energy.window = window;
    v.energy.signal = signalPower;
}

}  // namespace

std::string waveDesignGeometryId(WaveDesignGeometry g) {
    return g == WaveDesignGeometry::Fresnel ? "fresnel" : "fourier-lens";
}

Result<WaveDesignGeometry> waveDesignGeometryFromId(const std::string& id) {
    if (id == "fourier-lens") return WaveDesignGeometry::FourierLens;
    if (id == "fresnel") return WaveDesignGeometry::Fresnel;
    return Result<WaveDesignGeometry>::failure("the geometry is fourier-lens or fresnel, not '" + id + "'");
}

WaveOutputGrid waveOutputGrid(const WaveDesignProblem& p) {
    WaveOutputGrid g;
    g.nx = p.input.nx;
    g.ny = p.input.ny;
    const double lambda = p.input.wavelengthInMedium();
    if (p.input.nx && p.input.dx > 0.0) g.dx = lambda * p.distance / (static_cast<double>(p.input.nx) * p.input.dx);
    if (p.input.ny && p.input.dy > 0.0) g.dy = lambda * p.distance / (static_cast<double>(p.input.ny) * p.input.dy);
    return g;
}

namespace {
// The half-width about the grid's centre, in cells, that holds all but 10⁻³ of the values' sum
// along one axis (0: x, 1: y): the marginal's farthest cells dropped while their share stays below.
double marginalHalfWidth(const std::vector<double>& values, std::size_t n, int axis) {
    std::vector<double> marginal(n, 0.0);
    double total = 0.0;
    for (std::size_t j = 0; j < n; ++j)
        for (std::size_t i = 0; i < n; ++i) {
            const double v = values[i + n * j];
            marginal[axis == 0 ? i : j] += v;
            total += v;
        }
    if (!(total > 0.0)) return 0.0;
    const long c = static_cast<long>(n / 2);
    // Distances from the centre, farthest first; the outermost cells go while the dropped share stays ≤ 10⁻³.
    double dropped = 0.0;
    for (long d = static_cast<long>(n) - c; d >= 0; --d) {
        double ring = 0.0;
        if (c + d < static_cast<long>(n)) ring += marginal[static_cast<std::size_t>(c + d)];
        if (d > 0 && c - d >= 0) ring += marginal[static_cast<std::size_t>(c - d)];
        if (dropped + ring > 1e-3 * total) return static_cast<double>(d) + 0.5;
        dropped += ring;
    }
    return 0.5;
}
}  // namespace

Status validateWaveDesignProblem(const WaveDesignProblem& p) {
    const std::size_t n = p.input.nx;
    if (n != p.input.ny || n < 16 || n > 1024 || n % 2)
        return Status::failure("the element needs an even, square grid of 16 to 1024 samples a side");
    if (p.input.u.size() != n * n || !(p.input.dx > 0.0) || std::abs(p.input.dx - p.input.dy) > 1e-12 * p.input.dx ||
        !(p.input.wavelength > 0.0))
        return Status::failure("the incident field needs square samples, a pitch and a wavelength");
    if (!(p.distance > 0.0)) return Status::failure("the focal length or distance must be positive");
    if (p.target.size() != n * n) return Status::failure("the target needs one value a cell of the output grid");
    double sum = 0.0;
    for (double t : p.target) {
        if (!(t >= 0.0) || !std::isfinite(t)) return Status::failure("the target's intensities must be finite and non-negative");
        sum += t;
    }
    if (!(sum > 0.0)) return Status::failure("the target is dark: it needs some light");
    if (!p.signal.empty() && p.signal.size() != n * n) return Status::failure("the signal region needs one flag a cell");
    if (p.levels != 0 && (p.levels < 2 || p.levels > 256)) return Status::failure("the phase levels are 0 (continuous) or 2 to 256");
    double power = 0.0;
    for (const Amplitude& a : p.input.u) power += std::norm(a);
    if (!(power > 0.0)) return Status::failure("no light meets the element");
    if (p.geometry == WaveDesignGeometry::Fresnel) {
        const double lambda = p.input.wavelengthInMedium();
        const double critical = static_cast<double>(n) * p.input.dx * p.input.dx / lambda;
        if (p.distance < critical)
            return Status::failure(format("the Fresnel geometry needs the output at least N dx²/λ = %.4g mm away (the single "
                                          "transform's sampling); it is %.4g mm",
                                          critical * 1e3, p.distance * 1e3));
        // The element's cells must carry the light's local spatial frequencies: at the element's
        // point ξ, the light bound for the output point x has the frequency (x − ξ)/(λz) (the
        // Fresnel chirp and the target together), and cells of pitch dx hold only ±1/(2 dx). Per
        // axis, with ξ and x the half-widths about the axis holding all but 10⁻³ of the incident
        // and of the target power: z ≥ 2 dx ξ / (λ (1 − 2x/W)), W = λz/dx the output window.
        // Nearer, the design aliases: its fast model wraps light the element cannot send.
        std::vector<double> lit(n * n);
        for (std::size_t q = 0; q < lit.size(); ++q) lit[q] = std::norm(p.input.u[q]);
        for (int axis = 0; axis < 2; ++axis) {
            const double element = marginalHalfWidth(lit, n, axis) * p.input.dx;
            const double share = marginalHalfWidth(p.target, n, axis) / static_cast<double>(n);  // x / W
            if (share >= 0.49)
                return Status::failure("the target reaches the edge of the Fresnel geometry's output window: keep it nearer the axis");
            const double needed = 2.0 * p.input.dx * element / (lambda * (1.0 - 2.0 * share));
            if (p.distance < needed * (1.0 - 1e-9))
                return Status::failure(format("the Fresnel geometry needs the output at least %.4g mm away (it is %.4g mm): the light "
                                              "on the element reaches %.3g mm from the axis and the target %.0f %% of the output "
                                              "window's width, and the element's cells must carry the spatial frequencies between "
                                              "them, z ≥ 2 dx ξ / (λ (1 − 2x/W)); place it farther, or the target nearer the axis",
                                              needed * 1e3, p.distance * 1e3, element * 1e3, 100.0 * share));
        }
    }
    return Status::success();
}

const std::vector<std::string>& beamShapeKinds() {
    static const std::vector<std::string> kinds = {"ring", "rectangle", "line", "spots", "top-hat"};
    return kinds;
}

Result<std::vector<double>> beamShapeTarget(const BeamShape& s, const WaveOutputGrid& grid) {
    using R = Result<std::vector<double>>;
    if (grid.nx == 0 || grid.ny == 0 || !(grid.dx > 0.0) || !(grid.dy > 0.0)) return R::failure("the output grid is empty");
    const double edge = s.edge > 0.0 ? s.edge : 2.0 * std::max(grid.dx, grid.dy);
    const double halfX = 0.5 * static_cast<double>(grid.nx) * grid.dx, halfY = 0.5 * static_cast<double>(grid.ny) * grid.dy;
    double extent = 0.0;  // the shape's largest distance from the axis
    std::vector<std::pair<double, double>> spots;
    if (s.kind == "ring") {
        if (!(s.radius > 0.0) || !(s.thickness > 0.0)) return R::failure("a ring needs a radius and a thickness");
        extent = s.radius + s.thickness / 2.0;
    } else if (s.kind == "rectangle") {
        if (!(s.width > 0.0) || !(s.height > 0.0)) return R::failure("a rectangle needs a width and a height");
        extent = std::hypot(s.width, s.height) / 2.0;
    } else if (s.kind == "line") {
        if (!(s.length > 0.0) || !(s.thickness > 0.0)) return R::failure("a line needs a length and a thickness");
        extent = std::hypot(s.length, s.thickness) / 2.0;
    } else if (s.kind == "spots") {
        if (s.count < 1 || s.count > 64) return R::failure("spots: 1 to 64");
        if (!(s.spacing > 0.0) || !(s.thickness > 0.0)) return R::failure("spots need a spacing and a diameter (thickness)");
        const std::size_t cols = static_cast<std::size_t>(std::ceil(std::sqrt(static_cast<double>(s.count))));
        const std::size_t rows = (s.count + cols - 1) / cols;
        for (std::size_t k = 0; k < s.count; ++k) {
            const std::size_t r = k / cols, c = k % cols;
            const std::size_t inRow = r + 1 == rows ? s.count - r * cols : cols;
            const double x = (static_cast<double>(c) - 0.5 * static_cast<double>(inRow - 1)) * s.spacing;
            const double y = (0.5 * static_cast<double>(rows - 1) - static_cast<double>(r)) * s.spacing;
            spots.emplace_back(x, y);
            extent = std::max(extent, std::hypot(x, y) + s.thickness / 2.0);
        }
    } else if (s.kind == "top-hat") {
        if (!(s.radius > 0.0)) return R::failure("a top hat needs a radius");
        extent = s.radius;
    } else {
        return R::failure("the target shape is ring, rectangle, line, spots or top-hat, not '" + s.kind + "'");
    }
    extent += edge + std::hypot(s.centreX, s.centreY);
    if (extent > 0.95 * std::min(halfX, halfY))
        return R::failure(format("the target reaches %.4g mm from the axis; the output window holds ±%.4g mm: make it smaller or "
                                 "enlarge the window (a finer element pitch or a longer distance)",
                                 extent * 1e3, std::min(halfX, halfY) * 1e3));
    const double ca = std::cos(s.angle), sa = std::sin(s.angle);
    auto distance = [&](double x, double y) {  // signed: negative inside
        x -= s.centreX;
        y -= s.centreY;
        if (s.kind == "ring") return std::abs(std::hypot(x, y) - s.radius) - s.thickness / 2.0;
        if (s.kind == "top-hat") return std::hypot(x, y) - s.radius;
        double w = s.width, h = s.height;
        if (s.kind == "line") {
            const double u = ca * x + sa * y, v = -sa * x + ca * y;
            x = u;
            y = v;
            w = s.length;
            h = s.thickness;
        }
        if (s.kind == "spots") {
            double d = 1e300;
            for (const auto& p : spots) d = std::min(d, std::hypot(x - p.first, y - p.second) - s.thickness / 2.0);
            return d;
        }
        const double ex = std::abs(x) - w / 2.0, ey = std::abs(y) - h / 2.0;
        if (ex > 0.0 || ey > 0.0) return std::hypot(std::max(ex, 0.0), std::max(ey, 0.0));
        return std::max(ex, ey);
    };
    std::vector<double> t(grid.nx * grid.ny, 0.0);
    double peak = 0.0;
    for (std::size_t j = 0; j < grid.ny; ++j)
        for (std::size_t i = 0; i < grid.nx; ++i) {
            double v = 0.0;
            for (int b = 0; b < 4; ++b)
                for (int a = 0; a < 4; ++a) {
                    const double x = grid.x(i) + (a - 1.5) * grid.dx / 4.0, y = grid.y(j) + (b - 1.5) * grid.dy / 4.0;
                    v += 0.5 * std::erfc(2.0 * distance(x, y) / edge);
                }
            t[i + grid.nx * j] = v / 16.0;
            peak = std::max(peak, t[i + grid.nx * j]);
        }
    if (!(peak > 0.0)) return R::failure("the target falls between the output cells: make it larger");
    for (double& v : t) v /= peak;
    return t;
}

const std::vector<const WaveDesignAlgorithm*>& waveDesignAlgorithms() {
    static const std::vector<const WaveDesignAlgorithm*> list = {&kGerchbergSaxton, &kAdjointGradient};
    return list;
}

const WaveDesignAlgorithm* findWaveDesignAlgorithm(const std::string& id) {
    for (const WaveDesignAlgorithm* a : waveDesignAlgorithms())
        if (a->id() == id) return a;
    return nullptr;
}

Result<double> waveDesignError(const WaveDesignProblem& problem, const std::vector<double>& phase, double outsideWeight,
                               std::vector<double>* gradient, compute::ThreadPool* pool) {
    if (Status ok = validateWaveDesignProblem(problem); !ok) return Result<double>::failure(ok.message());
    if (phase.size() != problem.target.size()) return Result<double>::failure("the phase needs one value a cell");
    const FastModel m(prepared(problem), outsideWeight);
    return m.error(phase, gradient, pool);
}

std::vector<double> quantizeDesignPhase(const std::vector<double>& phase, int levels) {
    std::vector<double> out(phase.size());
    for (std::size_t q = 0; q < phase.size(); ++q) {
        double p = wrap(phase[q]);
        if (levels >= 2) {
            const double step = kTwoPi / levels;
            p = wrap(step * std::round(p / step));
        }
        out[q] = p;
    }
    return out;
}

Result<std::vector<Amplitude>> waveDesignTransmission(const WaveDesignProblem& problem, const std::vector<Amplitude>& output,
                                                      compute::ThreadPool* pool) {
    using R = Result<std::vector<Amplitude>>;
    if (Status ok = validateWaveDesignProblem(problem); !ok) return R::failure(ok.message());
    const std::size_t n = problem.input.nx;
    if (output.size() != n * n) return R::failure("the output field needs one value a cell");
    const FastModel m(prepared(problem), 1.0);
    std::vector<dsp::Complex> e(output.begin(), output.end());
    m.adjoint(e, pool);
    const std::vector<double>& a = m.amplitude();
    const double peak = *std::max_element(a.begin(), a.end());
    std::vector<Amplitude> t(n * n, Amplitude(0.0, 0.0));
    for (std::size_t q = 0; q < t.size(); ++q)
        if (a[q] > 1e-3 * peak) t[q] = e[q] / std::polar(a[q], m.chi()[q]);
    return t;
}

Result<WaveField> pixelatedField(const WaveDesignProblem& problem, const std::vector<Amplitude>& cells, std::size_t upsample) {
    using R = Result<WaveField>;
    const std::size_t n = problem.input.nx;
    if (n == 0 || problem.input.u.size() != n * problem.input.ny) return R::failure("the incident field's samples do not match its grid");
    if (cells.size() != n * n) return R::failure("the transmission needs one value a cell");
    if (upsample < 1 || upsample > 15) return R::failure("a pixel has 1 to 15 samples a side");
    const std::size_t fine = n * upsample;
    auto made = WaveField::zeros(fine, fine, problem.input.dx / static_cast<double>(upsample), problem.input.dy / static_cast<double>(upsample),
                                 problem.input.wavelength, problem.input.index);
    if (!made) return R::failure(made.message());
    WaveField t = made.take();
    t.centreX = problem.input.centreX;
    t.centreY = problem.input.centreY;
    t.z = problem.input.z;
    // The incident light interpolated onto the pixels' samples; each pixel flat in transmission.
    for (std::size_t j = 0; j < fine; ++j)
        for (std::size_t i = 0; i < fine; ++i) {
            const double fi = (t.x(i) - problem.input.centreX) / problem.input.dx + static_cast<double>(n / 2);
            const double fj = (t.y(j) - problem.input.centreY) / problem.input.dy + static_cast<double>(n / 2);
            const Amplitude a = bilinear(problem.input.u, n, fi, fj);
            const std::size_t ci = std::min(n - 1, static_cast<std::size_t>(std::max(0.0, std::floor(fi + 0.5))));
            const std::size_t cj = std::min(n - 1, static_cast<std::size_t>(std::max(0.0, std::floor(fj + 0.5))));
            t.at(i, j) = a * cells[ci + n * cj];
        }
    return t;
}

Result<WaveDesignValidation> validateTransmitted(const WaveDesignProblem& problem, const WaveField& transmitted, std::size_t padding,
                                                 compute::ThreadPool* pool, bool acceptUnreliable, const WaveObservation& observation) {
    using R = Result<WaveDesignValidation>;
    if (Status ok = validateWaveDesignProblem(problem); !ok) return R::failure(ok.message());
    const WaveDesignProblem p = prepared(problem);
    const std::size_t n = p.input.nx;
    if (transmitted.nx == 0 || transmitted.nx != transmitted.ny || transmitted.nx % n || transmitted.u.size() != transmitted.nx * transmitted.ny)
        return R::failure("the transmitted field needs a square grid of a whole number of samples per design cell");
    const std::size_t up = transmitted.nx / n;
    if (std::abs(transmitted.dx * static_cast<double>(up) - p.input.dx) > 1e-9 * p.input.dx)
        return R::failure("the transmitted field's pitch must divide the element's cells");
    if (padding < 1 || padding % 2 == 0 || padding > 9) return R::failure("the validation's padding is odd, 1 to 9");
    if (!(observation.distance >= 0.0)) return R::failure("the observation plane lies behind the element");
    WaveDesignValidation v;
    v.grid = waveOutputGrid(p);
    v.upsample = up;
    v.padding = padding;
    v.energy.incident = 0.0;
    for (const Amplitude& a : transmitted.u) v.energy.incident += std::norm(a);
    v.energy.incident *= transmitted.dx * transmitted.dy;
    v.energy.transmitted = v.energy.incident;  // a phase-only element: the light it receives, on the validation's grid
    const std::size_t m = transmitted.nx * padding;
    auto paddedField = transmitted.padded(m, m);
    if (!paddedField) return R::failure(paddedField.message());
    const bool elsewhere = observation.distance > 0.0 && std::abs(observation.distance - p.distance) > 1e-12 * p.distance;
    Result<PropagationResult> propagated = [&]() -> Result<PropagationResult> {
        if (p.geometry == WaveDesignGeometry::FourierLens) {
            Result<PropagationResult> focal = lensFourierTransform(paddedField.value(), p.distance, pool, acceptUnreliable);
            if (!focal || !elsewhere) return focal;
            // Another plane behind the lens: the focal field carried on by the angular spectrum.
            PropagationRequest request;
            request.distance = observation.distance - p.distance;
            request.method = PropagationMethod::AngularSpectrum;
            request.padding = 1;
            request.acceptUnreliable = true;
            request.pool = pool;
            Result<PropagationResult> moved = propagate(focal.value().field, request);
            if (!moved) return moved;
            PropagationResult both = moved.take();
            const PropagationDiagnostics& f = focal.value().diagnostics;
            both.diagnostics.outsideWindowPower += f.outsideWindowPower;
            both.diagnostics.reliable = both.diagnostics.reliable && f.reliable;
            both.diagnostics.checks.insert(both.diagnostics.checks.begin(), f.checks.begin(), f.checks.end());
            both.model.method = focal.value().model.method + ", then the angular spectrum over " +
                                format("%.4g mm", 1e3 * request.distance);
            return both;
        }
        PropagationRequest request;
        request.distance = elsewhere ? observation.distance : p.distance;
        request.method = PropagationMethod::FresnelSingleTransform;
        request.padding = 1;
        request.acceptUnreliable = acceptUnreliable;
        request.pool = pool;
        return propagate(paddedField.value(), request);
    }();
    if (!propagated) return R::failure("the independent propagation was refused: " + propagated.message());
    const PropagationResult& r = propagated.value();
    v.gridNx = r.field.nx;
    v.gridNy = r.field.ny;
    v.method = r.model.method;
    v.model = r.model;
    v.reliable = r.diagnostics.reliable;
    for (const PropagationCheck& c : r.diagnostics.checks)
        if (!c.passed) v.checks.push_back(c.id + ": " + c.detail);
    for (const PropagationCheck& c : r.diagnostics.checks)
        if (c.passed) v.checks.push_back(c.id + ": " + c.detail);
    // Gather the power into the target's cells by position (padding odd: at the problem's own
    // wavelength and plane each computed cell lies in exactly one).
    v.intensity.assign(n * n, 0.0);
    double total = 0.0;
    const double area = r.field.dx * r.field.dy;
    for (std::size_t j = 0; j < r.field.ny; ++j) {
        const double fj = r.field.y(j) / v.grid.dy + static_cast<double>(n / 2);
        const long cj = static_cast<long>(std::floor(fj + 0.5));
        for (std::size_t i = 0; i < r.field.nx; ++i) {
            const double pw = std::norm(r.field.at(i, j)) * area;
            total += pw;
            if (cj < 0 || cj >= static_cast<long>(n)) continue;
            const double fi = r.field.x(i) / v.grid.dx + static_cast<double>(n / 2);
            const long ci = static_cast<long>(std::floor(fi + 0.5));
            if (ci < 0 || ci >= static_cast<long>(n)) continue;
            v.intensity[static_cast<std::size_t>(ci) + n * static_cast<std::size_t>(cj)] += pw;
        }
    }
    computeMetrics(v, p);
    v.energy.outsideWindow = total - v.energy.window + r.diagnostics.outsideWindowPower;
    v.energy.unaccounted = v.energy.transmitted - v.energy.window - v.energy.outsideWindow;
    return v;
}

namespace {

Result<WaveDesignValidation> validatePixels(const WaveDesignProblem& problem, const std::vector<double>& phase, std::size_t upsample,
                                            std::size_t padding, compute::ThreadPool* pool) {
    using R = Result<WaveDesignValidation>;
    std::vector<Amplitude> cells(phase.size());
    for (std::size_t q = 0; q < phase.size(); ++q) cells[q] = std::polar(1.0, phase[q]);
    auto t = pixelatedField(problem, cells, upsample);
    if (!t) return R::failure(t.message());
    return validateTransmitted(problem, t.value(), padding, pool);
}

}  // namespace

Result<WaveDesignValidation> validatePhase(const WaveDesignProblem& problem, const std::vector<double>& phase, std::size_t upsample,
                                           std::size_t padding, compute::ThreadPool* pool) {
    using R = Result<WaveDesignValidation>;
    if (Status ok = validateWaveDesignProblem(problem); !ok) return R::failure(ok.message());
    const std::size_t n = problem.input.nx;
    if (phase.size() != n * n) return R::failure("the phase needs one value a cell");
    if (upsample > 9 || (upsample && upsample % 2 == 0)) return R::failure("the validation's pixels per cell are odd, 1 to 9 (0: chosen)");
    if (upsample) return validatePixels(problem, phase, upsample, padding, pool);
    // Chosen: the sharp edges of the pixels carry light to every angle; an odd number of samples
    // a pixel puts the zeros of the pixel's own diffraction pattern at the grid's Nyquist
    // frequency. The coarsest of 3, 5, 7 and 9 whose field the engine accepts as sampled (light
    // near the cells' own Nyquist frequency leaves a sidelobe sinc²(U/2) at the grid's).
    std::string refusal;
    for (std::size_t u : {3u, 5u, 7u, 9u}) {
        if (u * padding * n > 4096 && u > 3) break;
        auto v = validatePixels(problem, phase, u, padding, pool);
        if (v) return v;
        refusal = v.message();
        if (refusal.find("Nyquist") == std::string::npos) break;
    }
    return R::failure(refusal);
}

Result<WaveDesignResult> designPhase(const WaveDesignProblem& problem, const WaveDesignSettings& settings, compute::ThreadPool* pool,
                                     const WaveDesignProgress* progress) {
    using R = Result<WaveDesignResult>;
    const auto start = std::chrono::steady_clock::now();
    if (Status ok = validateWaveDesignProblem(problem); !ok) return R::failure(ok.message());
    if (settings.iterations > 5000 || settings.levelIterations > 5000) return R::failure("at most 5000 iterations");
    std::vector<const WaveDesignAlgorithm*> chain;
    if (settings.algorithm == "auto") {
        chain = {&kGerchbergSaxton, &kAdjointGradient};
    } else if (const WaveDesignAlgorithm* a = findWaveDesignAlgorithm(settings.algorithm)) {
        chain = {a};
    } else {
        return R::failure("the algorithm is gerchberg-saxton, adjoint-gradient or auto, not '" + settings.algorithm + "'");
    }
    const std::string& init = settings.initial;
    if (init != "auto" && init != "random" && init != "quadratic" && init != "conical" && init != "flat")
        return R::failure("the initial phase is auto, random, quadratic, conical or flat, not '" + init + "'");
    const WaveDesignProblem p = prepared(problem);
    WaveDesignResult result;
    result.initialPhase = initialPhase(p, init, settings.seed, result.initial);
    for (const WaveDesignAlgorithm* a : chain) result.algorithm += (result.algorithm.empty() ? "" : " + ") + a->id();
    report(progress, 0.0, "initial");
    // The initial phase is propagated too (the improvement is judged by the same propagation);
    // a random phase can be too rough for the engine's sampling check, which is then stated.
    auto initialCheck = validatePhase(p, result.initialPhase, settings.upsample, settings.padding, pool);
    if (initialCheck) {
        result.initialValidation = initialCheck.take();
        result.initialValidated = true;
    } else {
        result.statements.push_back("The initial phase could not be propagated independently: " + initialCheck.message());
    }

    std::vector<double> phase = result.initialPhase;
    const double span = p.levels >= 2 ? 0.75 : 0.9;
    for (std::size_t c = 0; c < chain.size(); ++c) {
        const double from = 0.05 + span * static_cast<double>(c) / static_cast<double>(chain.size());
        const double to = 0.05 + span * static_cast<double>(c + 1) / static_cast<double>(chain.size());
        if (Status ok = chain[c]->improve(p, settings, phase, result.history, pool, progress, from, to); !ok)
            return R::failure(ok.message());
    }
    result.continuousPhase = quantizeDesignPhase(phase, 0);
    if (p.levels >= 2) {
        // Projected onto its levels, then refined on them: each iterative-Fourier step followed
        // by the projection, the best kept.
        const FastModel m(p, 1.0);
        std::vector<double> q = quantizeDesignPhase(phase, p.levels), best = q;
        double bestError = m.error(q, nullptr, pool);
        result.history.push_back({"levels", 0, bestError});
        for (std::size_t k = 0; k < settings.levelIterations; ++k) {
            if (cancelled(progress)) return R::failure("the design was cancelled");
            iftaStep(m, q, std::clamp(settings.freedom, 0.0, 1.0), pool);
            q = quantizeDesignPhase(q, p.levels);
            const double err = m.error(q, nullptr, pool);
            result.history.push_back({"levels", k + 1, err});
            if (err < bestError) {
                bestError = err;
                best = q;
            }
            report(progress, 0.8 + 0.1 * static_cast<double>(k + 1) / static_cast<double>(std::max<std::size_t>(1, settings.levelIterations)),
                   "levels");
        }
        result.phase = best;
    } else {
        result.phase = result.continuousPhase;
    }
    report(progress, 0.92, "validation");
    auto continuous = validatePhase(p, result.continuousPhase, settings.upsample, settings.padding, pool);
    if (!continuous) return R::failure(continuous.message());
    result.continuousValidation = continuous.take();
    if (p.levels >= 2) {
        auto constrained = validatePhase(p, result.phase, settings.upsample, settings.padding, pool);
        if (!constrained) return R::failure(constrained.message());
        result.validation = constrained.take();
    } else {
        result.validation = result.continuousValidation;
    }
    const WaveDesignMetrics& a = result.initialValidation.metrics;
    const WaveDesignMetrics& b = result.validation.metrics;
    result.statements.push_back("Initial phase: " + result.initial + "; algorithm: " + result.algorithm + ".");
    result.statements.push_back(format("The optimizer judges its phase by the discrete Fourier transform of %.0f × %.0f cells; ",
                                       static_cast<double>(p.input.nx), static_cast<double>(p.input.nx)) +
                                format("every figure reported comes from an independent propagation of %.0f × %.0f samples (each "
                                       "cell a flat pixel of %.0f × %.0f samples",
                                       static_cast<double>(result.validation.gridNx), static_cast<double>(result.validation.gridNy),
                                       static_cast<double>(result.validation.upsample), static_cast<double>(result.validation.upsample)) +
                                format(", the window padded %.0f times): " , static_cast<double>(settings.padding)) +
                                result.validation.method + ".");
    if (result.initialValidated)
        result.statements.push_back(format("Independently propagated: efficiency %.1f %% (initial %.1f %%), RMS error %.3f (initial %.3f).",
                                           100.0 * b.efficiency, 100.0 * a.efficiency, b.rmsError, a.rmsError));
    else
        result.statements.push_back(format("Independently propagated: efficiency %.1f %%, RMS error %.3f.", 100.0 * b.efficiency, b.rmsError));
    if (p.levels >= 2)
        result.statements.push_back(format("On %.0f levels the efficiency is %.1f %% against %.1f %% for the continuous phase.",
                                           static_cast<double>(p.levels), 100.0 * b.efficiency,
                                           100.0 * result.continuousValidation.metrics.efficiency));
    report(progress, 1.0, "done");
    result.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return result;
}

}  // namespace resonant::optics
