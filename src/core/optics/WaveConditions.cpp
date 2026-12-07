#include "optics/WaveConditions.h"

#include "optics/Hologram.h"
#include "optics/WaveFastModel.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <numeric>

namespace resonant::optics {

namespace {

using wavedesign_detail::FastModel;

constexpr double kPi = 3.141592653589793238462643383280;
constexpr double kTwoPi = 2.0 * kPi;

std::string format(const char* f, double a = 0.0, double b = 0.0, double c = 0.0, double d = 0.0, double e = 0.0) {
    char text[512];
    std::snprintf(text, sizeof text, f, a, b, c, d, e);
    return text;
}

bool cancelled(const WaveDesignProgress* progress) { return progress && progress->cancel && progress->cancel->load(); }

void report(const WaveDesignProgress* progress, double fraction, const std::string& stage) {
    if (progress && progress->report) progress->report(std::clamp(fraction, 0.0, 1.0), stage);
}

double wrap(double p) {
    double w = std::fmod(p, kTwoPi);
    if (w < 0.0) w += kTwoPi;
    return w;
}

std::string label(const WaveCondition& c, std::size_t k) {
    return c.name.empty() ? std::string(1, static_cast<char>('A' + k)) : c.name;
}

bool sameScales(const WaveConditionsProblem& p) {
    for (const WaveCondition& c : p.conditions)
        if (std::abs(c.phaseScale - 1.0) > 1e-12) return false;
    return true;
}

double chosenDepth(const WaveConditionsProblem& p) {
    if (p.depth > 0.0) return p.depth;
    return sameScales(p) ? kTwoPi : 4.0 * kTwoPi;
}

// Whether the design phase is kept within its depth (a deep relief, or scales that are not 1)
// or free to wrap (one wave, every condition seeing the same phase).
bool bounded(const WaveConditionsProblem& p, double depth) { return !(sameScales(p) && std::abs(depth - kTwoPi) < 1e-12); }

bool samePlane(const WaveCondition& a, const WaveCondition& b) {
    const WaveField& x = a.problem.input;
    const WaveField& y = b.problem.input;
    return a.problem.geometry == b.problem.geometry && std::abs(a.problem.distance - b.problem.distance) <= 1e-9 * a.problem.distance &&
           std::abs(x.wavelength - y.wavelength) <= 1e-12 * x.wavelength && std::abs(x.index - y.index) <= 1e-12;
}

bool sameLight(const WaveCondition& a, const WaveCondition& b) {
    return samePlane(a, b) && std::abs(a.phaseScale - b.phaseScale) <= 1e-9 &&
           std::abs(std::sin(a.incidence) - std::sin(b.incidence)) <= 1e-9;
}

// A condition in the element's own frame: light tilted by θ meets the same element and its output
// is the untilted output moved by Δ = N dx sin θ / λ_medium cells along x (the pixels' envelope
// moves with it). The fast model therefore computes the untilted output on the cells' band, and a
// condition's target lies there at its own position less Δ (shifted by linear interpolation for a
// fraction of a cell). `visible` marks the cells this condition's observer sees (those that land
// within its window once moved); `lost` is the share of the target's light that would have to
// come from beyond the band the cells address.
struct ElementFrame {
    WaveDesignProblem problem;          // untilted light, the target and signal moved by −Δ
    std::vector<unsigned char> visible;
    double shift = 0.0;                 // Δ [cells]
    double lost = 0.0;
};

double shiftCells(const WaveCondition& c) {
    const WaveField& f = c.problem.input;
    return static_cast<double>(f.nx) * f.dx * std::sin(c.incidence) / f.wavelengthInMedium();
}

ElementFrame elementFrame(const WaveCondition& c) {
    ElementFrame e;
    e.problem = wavedesign_detail::prepared(c.problem);
    e.shift = shiftCells(c);
    const std::size_t n = e.problem.input.nx;
    e.visible.assign(n * n, 1);
    if (std::abs(e.shift) < 1e-12) return e;
    const std::vector<double> t = e.problem.target;
    const std::vector<unsigned char> s = e.problem.signal;
    std::vector<double> moved(n * n, 0.0);
    std::vector<unsigned char> signal(n * n, 0);
    const long whole = std::lround(e.shift);
    for (std::size_t j = 0; j < n; ++j)
        for (std::size_t i = 0; i < n; ++i) {
            const double src = static_cast<double>(i) + e.shift;  // the cell this one becomes under the condition
            const std::size_t q = i + n * j;
            e.visible[q] = src >= -0.5 && src < static_cast<double>(n) - 0.5;
            if (src >= 0.0 && src <= static_cast<double>(n - 1)) {
                const std::size_t i0 = std::min(static_cast<std::size_t>(src), n - 2);
                const double a = src - static_cast<double>(i0);
                moved[q] = (1.0 - a) * t[i0 + n * j] + a * t[i0 + 1 + n * j];
            }
            const long is = static_cast<long>(i) + whole;
            if (is >= 0 && is < static_cast<long>(n)) signal[q] = s[static_cast<std::size_t>(is) + n * j];
        }
    double total = 0.0, kept = 0.0;
    for (double v : t) total += v;
    for (double v : moved) kept += v;
    e.lost = total > 0.0 ? std::max(0.0, 1.0 - kept / total) : 0.0;
    e.problem.target = std::move(moved);
    e.problem.signal = std::move(signal);
    return e;
}

bool sameFrame(const WaveCondition& a, const WaveCondition& b) {
    return samePlane(a, b) && std::abs(a.phaseScale - b.phaseScale) <= 1e-9;
}

// The cells condition a does not weigh: those its observer does not see, and those where another
// condition sharing its output frame needs its own picture.
std::vector<unsigned char> freeCells(const WaveConditionsProblem& p, std::size_t a, const ElementFrame& fa) {
    const std::size_t n = fa.problem.input.nx;
    std::vector<unsigned char> free(n * n, 0);
    for (std::size_t q = 0; q < free.size(); ++q) free[q] = !fa.visible[q];
    for (std::size_t b = 0; b < p.conditions.size(); ++b) {
        if (b == a || !sameFrame(p.conditions[a], p.conditions[b])) continue;
        const ElementFrame fb = elementFrame(p.conditions[b]);
        for (std::size_t q = 0; q < free.size(); ++q)
            if (fb.problem.signal[q] && !fa.problem.signal[q]) free[q] = 1;
    }
    return free;
}

struct ConditionModel {
    std::unique_ptr<FastModel> fast;
    double scale = 1.0, weight = 1.0;
};

std::vector<ConditionModel> models(const WaveConditionsProblem& p, double outsideWeight) {
    std::vector<ConditionModel> out;
    for (std::size_t k = 0; k < p.conditions.size(); ++k) {
        const WaveCondition& c = p.conditions[k];
        const ElementFrame frame = elementFrame(c);
        const std::vector<unsigned char> free = freeCells(p, k, frame);
        ConditionModel m;
        m.fast = std::make_unique<FastModel>(frame.problem, outsideWeight, &free);
        m.scale = c.phaseScale;
        m.weight = c.weight;
        out.push_back(std::move(m));
    }
    return out;
}

// The joint error: for each condition, its squared difference from the target at one common
// target scale, relative to the light in its picture, L_k = Σ w (I − sT)² / (Σ_signal I)² (every
// target carries the incident power, so that a common scale asks for the same share of the light
// in every picture: a design cannot make one picture dim to perfect another; and relative to the
// picture's own light, so that no design improves by sending its light nowhere); weighted and
// averaged, with its gradient (the scale's derivative vanishes at the best scale).
double jointError(const std::vector<ConditionModel>& ms, const std::vector<double>& phi, std::vector<double>* gradient,
                  compute::ThreadPool* pool) {
    const std::size_t n = phi.size();
    std::vector<std::vector<dsp::Complex>> us(ms.size()), es(ms.size());
    std::vector<double> phase(n);
    double it = 0.0, tt = 0.0, weights = 0.0;
    for (std::size_t k = 0; k < ms.size(); ++k) {
        const ConditionModel& m = ms[k];
        for (std::size_t q = 0; q < n; ++q) phase[q] = m.scale * phi[q];
        m.fast->output(phase, us[k], es[k], pool);
        double a = 0.0, b = 0.0;
        m.fast->scaleMoments(es[k], a, b);
        it += m.weight * a;
        tt += m.weight * b;
        weights += m.weight;
    }
    const double scale = tt > 0.0 ? it / tt : 0.0;
    double total = 0.0;
    if (gradient) gradient->assign(n, 0.0);
    std::vector<double> gn, gd;
    for (std::size_t k = 0; k < ms.size(); ++k) {
        const ConditionModel& m = ms[k];
        const double d = std::max(m.fast->signalShare(us[k], es[k], gradient ? &gd : nullptr, pool), 1e-6);
        const double num = m.fast->residual(us[k], es[k], scale, gradient ? &gn : nullptr, pool);
        total += m.weight * num / (d * d);
        if (gradient)
            for (std::size_t q = 0; q < n; ++q)
                (*gradient)[q] += m.weight * m.scale * (gn[q] / (d * d) - 2.0 * num * gd[q] / (d * d * d));
    }
    if (weights <= 0.0) return 0.0;
    if (gradient)
        for (double& v : *gradient) v /= weights;
    return total / weights;
}

// The joint iterative Fourier transform (every condition sees the same phase): each condition's
// output takes its target's amplitude inside its signal region (the rest kept), is carried back to
// the element and the conditions' fields are averaged there (their incident phases removed).
void jointTransformStep(const std::vector<ConditionModel>& ms, std::vector<double>& phi, compute::ThreadPool* pool) {
    const std::size_t n = phi.size();
    std::vector<dsp::Complex> sum(n, dsp::Complex(0.0, 0.0)), e;
    for (const ConditionModel& m : ms) {
        m.fast->field(phi, e);
        m.fast->forward(e, pool);
        const std::vector<double>& t = m.fast->target();
        const std::vector<unsigned char>& s = m.fast->signal();
        for (std::size_t q = 0; q < n; ++q)
            if (s[q]) {
                const double a = std::abs(e[q]);
                e[q] = a > 0.0 ? e[q] * (std::sqrt(t[q]) / a) : dsp::Complex(std::sqrt(t[q]), 0.0);
            }
        m.fast->adjoint(e, pool);
        const double norm = m.weight / std::sqrt(std::max(m.fast->power(), 1e-300));
        for (std::size_t q = 0; q < n; ++q) sum[q] += norm * e[q] * std::polar(1.0, -m.fast->chi()[q]);
    }
    for (std::size_t q = 0; q < n; ++q)
        if (std::abs(sum[q]) > 0.0) phi[q] = wrap(std::arg(sum[q]));
}

std::vector<double> quantized(const std::vector<double>& phi, double depth, int levels, bool isBounded) {
    if (levels < 2) {
        std::vector<double> out = phi;
        for (double& v : out) v = isBounded ? std::clamp(v, 0.0, depth) : wrap(v);
        return out;
    }
    if (!isBounded) return quantizeDesignPhase(phi, levels);
    const double step = depth / static_cast<double>(levels);
    std::vector<double> out(phi.size());
    for (std::size_t q = 0; q < phi.size(); ++q)
        out[q] = std::clamp(std::round(phi[q] / step), 0.0, static_cast<double>(levels - 1)) * step;
    return out;
}

double pearson(const std::vector<double>& a, const std::vector<double>& b) {
    const std::size_t n = std::min(a.size(), b.size());
    if (n == 0) return 0.0;
    double ma = 0.0, mb = 0.0;
    for (std::size_t q = 0; q < n; ++q) {
        ma += a[q];
        mb += b[q];
    }
    ma /= static_cast<double>(n);
    mb /= static_cast<double>(n);
    double ab = 0.0, aa = 0.0, bb = 0.0;
    for (std::size_t q = 0; q < n; ++q) {
        ab += (a[q] - ma) * (b[q] - mb);
        aa += (a[q] - ma) * (a[q] - ma);
        bb += (b[q] - mb) * (b[q] - mb);
    }
    return aa > 0.0 && bb > 0.0 ? ab / std::sqrt(aa * bb) : 0.0;
}

// The optimization itself (no validation): from the initial phase, the joint transform when every
// condition sees the same phase, then L-BFGS on the joint error (on v, φ = depth (1 − cos v)/2,
// when the phase is bounded). Returns φ (continuous).
Result<std::vector<double>> optimize(const WaveConditionsProblem& p, const WaveConditionsSettings& s, double depth,
                                     std::vector<WaveDesignIterate>& history, compute::ThreadPool* pool,
                                     const WaveDesignProgress* progress, double from, double to) {
    using R = Result<std::vector<double>>;
    const std::vector<ConditionModel> ms = models(p, std::max(0.0, s.outsideWeight));
    const bool isBounded = bounded(p, depth);
    std::vector<double> phi = initialDesignPhase(elementFrame(p.conditions.front()).problem, s.initial, s.seed);
    // A deep relief starts in the middle of its depth (the phase is periodic only at one wavelength).
    if (isBounded) {
        const double lift = std::floor(0.5 * (depth / kTwoPi - 1.0)) * kTwoPi;
        for (double& v : phi) v = std::clamp(v + std::max(0.0, lift), 0.0, depth);
    }
    const double mid = from + 0.3 * (to - from);
    if (sameScales(p) && !isBounded && s.jointIterations > 0) {
        double best = jointError(ms, phi, nullptr, pool);
        std::vector<double> bestPhi = phi;
        for (std::size_t k = 0; k < s.jointIterations; ++k) {
            if (cancelled(progress)) return R::failure("the design was cancelled");
            jointTransformStep(ms, phi, pool);
            const double e = jointError(ms, phi, nullptr, pool);
            history.push_back({"joint-transform", k + 1, e});
            if (e < best) {
                best = e;
                bestPhi = phi;
            }
            report(progress, from + (mid - from) * static_cast<double>(k + 1) / static_cast<double>(s.jointIterations),
                   "joint-transform");
        }
        phi = bestPhi;
    }
    if (!isBounded) {
        const auto objective = [&](const std::vector<double>& x, std::vector<double>& g) { return jointError(ms, x, &g, pool); };
        if (Status ok = wavedesign_detail::minimizeLbfgs(objective, phi, s.iterations, "joint-gradient", history, progress, mid, to); !ok)
            return R::failure(ok.message());
        for (double& v : phi) v = wrap(v);
        return phi;
    }
    std::vector<double> v(phi.size());
    for (std::size_t q = 0; q < phi.size(); ++q) v[q] = std::acos(std::clamp(1.0 - 2.0 * phi[q] / depth, -1.0, 1.0));
    std::vector<double> x(phi.size()), gx;
    const auto objective = [&](const std::vector<double>& vv, std::vector<double>& g) {
        for (std::size_t q = 0; q < vv.size(); ++q) x[q] = 0.5 * depth * (1.0 - std::cos(vv[q]));
        const double e = jointError(ms, x, &gx, pool);
        g.resize(vv.size());
        for (std::size_t q = 0; q < vv.size(); ++q) g[q] = gx[q] * 0.5 * depth * std::sin(vv[q]);
        return e;
    };
    if (Status ok = wavedesign_detail::minimizeLbfgs(objective, v, s.iterations, "joint-gradient", history, progress, mid, to); !ok)
        return R::failure(ok.message());
    for (std::size_t q = 0; q < phi.size(); ++q) phi[q] = 0.5 * depth * (1.0 - std::cos(v[q]));
    return phi;
}

// The levels: the continuous phase projected onto them, then a few rounds of a short joint
// gradient descent from the projection and a new projection, the best (by the joint fast error) kept.
Result<std::vector<double>> onLevels(const WaveConditionsProblem& p, const WaveConditionsSettings& s, double depth,
                                     const std::vector<double>& continuous, std::vector<WaveDesignIterate>& history,
                                     compute::ThreadPool* pool, const WaveDesignProgress* progress) {
    const bool isBounded = bounded(p, depth);
    const std::vector<ConditionModel> ms = models(p, std::max(0.0, s.outsideWeight));
    std::vector<double> best = quantized(continuous, depth, p.levels, isBounded);
    double bestError = jointError(ms, best, nullptr, pool);
    history.push_back({"levels", 0, bestError});
    std::vector<double> phi = continuous;
    for (std::size_t r = 0; r < s.levelIterations; ++r) {
        if (cancelled(progress)) return Result<std::vector<double>>::failure("the design was cancelled");
        WaveConditionsSettings shortRun = s;
        shortRun.iterations = 15;
        // Descend from the projection, within the depth.
        std::vector<double> start = quantized(phi, depth, p.levels, isBounded);
        std::vector<double> x = start;
        const auto objective = [&](const std::vector<double>& v, std::vector<double>& g) { return jointError(ms, v, &g, pool); };
        std::vector<WaveDesignIterate> ignored;
        if (Status ok = wavedesign_detail::minimizeLbfgs(objective, x, 15, "levels", ignored, nullptr, 0.0, 1.0); !ok)
            return Result<std::vector<double>>::failure(ok.message());
        for (double& v : x) v = isBounded ? std::clamp(v, 0.0, depth) : v;
        phi = x;
        const std::vector<double> q = quantized(x, depth, p.levels, isBounded);
        const double e = jointError(ms, q, nullptr, pool);
        history.push_back({"levels", r + 1, e});
        if (e < bestError) {
            bestError = e;
            best = q;
        }
    }
    return best;
}

}  // namespace

double conditionShiftCells(const WaveCondition& a, const WaveCondition& b) { return shiftCells(b) - shiftCells(a); }

double conditionOverlap(const WaveCondition& a, const WaveCondition& b) {
    const ElementFrame fa = elementFrame(a), fb = elementFrame(b);
    std::size_t both = 0, total = 0;
    for (std::size_t q = 0; q < fa.problem.signal.size(); ++q) {
        if (!fa.problem.signal[q]) continue;
        ++total;
        if (q < fb.problem.signal.size() && fb.problem.signal[q]) ++both;
    }
    return total ? static_cast<double>(both) / static_cast<double>(total) : 0.0;
}

Status validateWaveConditions(const WaveConditionsProblem& p) {
    const std::size_t count = p.conditions.size();
    if (count < 2 || count > 4) return Status::failure("a multi-condition design has two to four conditions");
    if (p.levels == 1 || p.levels < 0 || p.levels > 256) return Status::failure("the levels are 0 (continuous) or 2 to 256");
    if (p.depth < 0.0 || p.depth > 20.0 * kTwoPi) return Status::failure("the relief's depth is 0 (chosen) to 20 waves");
    const WaveField& first = p.conditions.front().problem.input;
    for (std::size_t k = 0; k < count; ++k) {
        const WaveCondition& c = p.conditions[k];
        const std::string name = label(c, k);
        if (Status ok = validateWaveDesignProblem(c.problem); !ok) return Status::failure("condition " + name + ": " + ok.message());
        const WaveField& f = c.problem.input;
        if (f.nx != first.nx || f.ny != first.ny || std::abs(f.dx - first.dx) > 1e-12 * first.dx ||
            std::abs(f.dy - first.dy) > 1e-12 * first.dy)
            return Status::failure("the conditions share one element: the same cells (N × N of the same pitch) for every condition");
        if (!(std::abs(c.incidence) < 0.5)) return Status::failure("condition " + name + ": the illumination's tilt is below 0.5 rad");
        if (!(c.phaseScale > 0.0) || c.phaseScale > 10.0) return Status::failure("condition " + name + ": the phase scale is above 0 and at most 10");
        if (!(c.weight > 0.0)) return Status::failure("condition " + name + ": the weight is positive");
        if (c.incidence != 0.0) {
            const ElementFrame frame = elementFrame(c);
            if (frame.lost > 0.02)
                return Status::failure("condition " + name +
                                       format(": light tilted by %.2f° moves the picture by %.1f cells, and %.0f %% of it would have "
                                              "to come from beyond the angles the cells can address (±%.2f°): use a smaller tilt, "
                                              "smaller cells, or place the picture towards the other side",
                                              c.incidence * 180.0 / kPi, frame.shift, 100.0 * frame.lost,
                                              std::asin(std::min(1.0, 0.5 * f.wavelengthInMedium() / f.dx)) * 180.0 / kPi));
        }
    }
    for (std::size_t a = 0; a < count; ++a)
        for (std::size_t b = a + 1; b < count; ++b) {
            const WaveCondition& ca = p.conditions[a];
            const WaveCondition& cb = p.conditions[b];
            if (!sameLight(ca, cb)) continue;
            double diff = 0.0, sum = 0.0, sa = 0.0, sb = 0.0;
            for (double v : ca.problem.target) sa += v;
            for (double v : cb.problem.target) sb += v;
            for (std::size_t q = 0; q < ca.problem.target.size(); ++q) {
                diff += std::abs(ca.problem.target[q] / sa - cb.problem.target[q] / sb);
                sum += ca.problem.target[q] / sa;
            }
            if (diff > 1e-6 * sum)
                return Status::failure("conditions " + label(ca, a) + " and " + label(cb, b) +
                                       " are the same light for a thin element (wavelength, tilt and plane) and ask for different "
                                       "outputs: no element can show both");
        }
    return Status::success();
}

std::vector<std::string> waveConditionsAnalysis(const WaveConditionsProblem& p) {
    std::vector<std::string> out;
    if (p.conditions.size() < 2) return out;
    const double depth = chosenDepth(p);
    for (std::size_t a = 0; a < p.conditions.size(); ++a)
        for (std::size_t b = a + 1; b < p.conditions.size(); ++b) {
            const WaveCondition& ca = p.conditions[a];
            const WaveCondition& cb = p.conditions[b];
            const std::string na = label(ca, a), nb = label(cb, b);
            if (samePlane(ca, cb) && std::abs(ca.phaseScale - cb.phaseScale) <= 1e-9) {
                if (std::abs(std::sin(ca.incidence) - std::sin(cb.incidence)) > 1e-9) {
                    const double shift = conditionShiftCells(ca, cb);
                    const WaveOutputGrid grid = waveOutputGrid(ca.problem);
                    const double overlap = conditionOverlap(ca, cb);
                    std::string line = na + " and " + nb +
                                       format(" differ only in the light's angle (%.2f° apart): a thin element shows the same far "
                                              "field turned with the light, so ",
                                              std::abs(ca.incidence - cb.incidence) * 180.0 / kPi) +
                                       nb + "'s output is " + na + "'s moved by " +
                                       format("%.1f cells (%.3g mm). ", shift, std::abs(shift) * grid.dx * 1e3);
                    if (overlap > 0.0)
                        line += format("After the shift their pictures overlap over %.0f %% of ", 100.0 * overlap) + na +
                                "'s: there each condition shows part of the other's picture.";
                    else
                        line += "After the shift their pictures do not overlap: both can be made, each taking a share of the light.";
                    out.push_back(line);
                }
            } else if (std::abs(ca.problem.input.wavelength - cb.problem.input.wavelength) > 1e-12 * ca.problem.input.wavelength) {
                out.push_back(na + " and " + nb +
                              format(" use different wavelengths (%.0f and %.0f nm): the relief gives phases in the ratio %.3f, and "
                                     "the outputs also scale with the wavelength. ",
                                     ca.problem.input.wavelength * 1e9, cb.problem.input.wavelength * 1e9,
                                     cb.phaseScale / ca.phaseScale) +
                              (depth > kTwoPi * 1.001
                                   ? format("A relief %.1f waves deep lets the two phases differ; a deeper relief separates them "
                                            "better and is harder to make.",
                                            depth / kTwoPi)
                                   : std::string("A relief one wave deep makes nearly the same output at both: the pictures "
                                                 "cannot be told apart without a deeper relief.")));
            } else if (ca.problem.geometry == cb.problem.geometry &&
                       std::abs(ca.problem.distance - cb.problem.distance) > 1e-9 * ca.problem.distance) {
                // The depth of focus of the element's light, λ (2z/D)² at the nearer plane.
                const WaveField& f = ca.problem.input;
                const double aperture = static_cast<double>(f.nx) * f.dx;
                const double z = std::min(ca.problem.distance, cb.problem.distance);
                const double focus = f.wavelengthInMedium() * std::pow(2.0 * z / aperture, 2.0);
                const double apart = std::abs(ca.problem.distance - cb.problem.distance);
                std::string line = na + " and " + nb +
                                   format(" are planes %.0f and %.0f mm from the element: each picture is focused in its plane and "
                                          "spread out, as a blur, in the other. ",
                                          ca.problem.distance * 1e3, cb.problem.distance * 1e3);
                if (apart < focus)
                    line += format("The element's depth of focus, λ(2z/D)² = %.0f mm, is longer than the planes' separation (%.0f mm): "
                                   "the light at one plane still resembles the picture at the other. Separate the planes further, "
                                   "or use a larger element.",
                                   focus * 1e3, apart * 1e3);
                else
                    line += format("They are %.1f depths of focus (λ(2z/D)² = %.0f mm) apart.", apart / focus, focus * 1e3);
                out.push_back(line);
            }
        }
    out.push_back("A scalar thin element has no polarization freedom: a design that changes with polarization needs birefringent "
                  "or sub-wavelength structures, which this engine does not model.");
    return out;
}

std::vector<Amplitude> conditionTransmission(const WaveCondition& c, const std::vector<double>& phase) {
    std::vector<Amplitude> t(phase.size());
    for (std::size_t q = 0; q < phase.size(); ++q) t[q] = std::polar(1.0, c.phaseScale * phase[q]);
    return t;
}

Result<WaveDesignValidation> evaluateWaveCondition(const WaveCondition& c, const std::vector<double>& phase, std::size_t upsample,
                                                   std::size_t padding, compute::ThreadPool* pool, bool acceptUnreliable) {
    HologramCondition h;
    h.incidence = c.incidence;  // the wavelength is the condition's own (its problem's light)
    const std::vector<Amplitude> t = conditionTransmission(c, phase);
    // The finest pixels the engine's checks accept first; only then, when asked, a flagged result.
    auto strict = reconstructHologram(c.problem, t, h, upsample, padding, pool, false);
    if (strict || !acceptUnreliable) return strict;
    return reconstructHologram(c.problem, t, h, upsample ? upsample : 9, padding, pool, true);
}

std::vector<double> targetOnGrid(const WaveCondition& from, const WaveOutputGrid& grid) {
    const WaveOutputGrid g = waveOutputGrid(from.problem);
    const std::vector<double>& t = from.problem.target;
    std::vector<double> out(grid.nx * grid.ny, 0.0);
    for (std::size_t j = 0; j < grid.ny; ++j)
        for (std::size_t i = 0; i < grid.nx; ++i) {
            const double fi = grid.x(i) / g.dx + static_cast<double>(g.nx / 2);
            const double fj = grid.y(j) / g.dy + static_cast<double>(g.ny / 2);
            if (fi < 0.0 || fj < 0.0 || fi > static_cast<double>(g.nx - 1) || fj > static_cast<double>(g.ny - 1)) continue;
            const std::size_t i0 = std::min(static_cast<std::size_t>(fi), g.nx - 2), j0 = std::min(static_cast<std::size_t>(fj), g.ny - 2);
            const double a = fi - static_cast<double>(i0), b = fj - static_cast<double>(j0);
            out[i + grid.nx * j] = (1 - a) * (1 - b) * t[i0 + g.nx * j0] + a * (1 - b) * t[i0 + 1 + g.nx * j0] +
                                   (1 - a) * b * t[i0 + g.nx * (j0 + 1)] + a * b * t[i0 + 1 + g.nx * (j0 + 1)];
        }
    return out;
}

Result<double> waveConditionsError(const WaveConditionsProblem& problem, const std::vector<double>& phase, double outsideWeight,
                                   std::vector<double>* gradient, compute::ThreadPool* pool) {
    if (Status ok = validateWaveConditions(problem); !ok) return Result<double>::failure(ok.message());
    const std::size_t n = problem.conditions.front().problem.input.nx;
    if (phase.size() != n * n) return Result<double>::failure("the phase needs one value a cell");
    return jointError(models(problem, std::max(0.0, outsideWeight)), phase, gradient, pool);
}

Result<WaveConditionsResult> designWaveConditions(const WaveConditionsProblem& problem, const WaveConditionsSettings& settings,
                                                  compute::ThreadPool* pool, const WaveDesignProgress* progress) {
    using R = Result<WaveConditionsResult>;
    const auto start = std::chrono::steady_clock::now();
    if (Status ok = validateWaveConditions(problem); !ok) return R::failure(ok.message());
    if (settings.iterations > 5000 || settings.jointIterations > 5000 || settings.levelIterations > 100)
        return R::failure("at most 5000 iterations and 100 rounds on the levels");
    if (settings.initial != "random" && settings.initial != "quadratic" && settings.initial != "flat")
        return R::failure("the initial phase is random, quadratic or flat, not '" + settings.initial + "'");
    const std::size_t count = problem.conditions.size();
    WaveConditionsResult result;
    result.depth = chosenDepth(problem);
    result.levels = problem.levels;
    result.analysis = waveConditionsAnalysis(problem);
    // Each condition alone shares the run's time.
    const double designShare = settings.compareAlone ? 0.55 : 0.85;
    report(progress, 0.0, "initial");
    auto phi = optimize(problem, settings, result.depth, result.history, pool, progress, 0.02, designShare);
    if (!phi) return R::failure(phi.message());
    result.continuousPhase = phi.take();
    if (problem.levels >= 2) {
        auto q = onLevels(problem, settings, result.depth, result.continuousPhase, result.history, pool, progress);
        if (!q) return R::failure(q.message());
        result.phase = q.take();
    } else {
        result.phase = quantized(result.continuousPhase, result.depth, 0, bounded(problem, result.depth));
    }
    report(progress, designShare + 0.05, "validation");
    for (std::size_t k = 0; k < count; ++k) {
        const WaveCondition& c = problem.conditions[k];
        WaveConditionOutcome o;
        o.name = label(c, k);
        auto v = evaluateWaveCondition(c, result.phase, settings.upsample, settings.padding, pool, true);
        if (!v) return R::failure("condition " + o.name + ": " + v.message());
        o.validation = v.take();
        // Over the cells where either picture lies (this condition's own and the other's, placed on
        // this condition's grid by position): which of the pictures the output resembles.
        const std::vector<unsigned char> own = wavedesign_detail::prepared(c.problem).signal;
        for (const WaveCondition& other : problem.conditions) {
            const std::vector<double> t = targetOnGrid(other, o.validation.grid);
            const double peak = t.empty() ? 0.0 : *std::max_element(t.begin(), t.end());
            std::vector<double> a, b;
            for (std::size_t q = 0; q < t.size(); ++q)
                if (own[q] || t[q] > 1e-3 * peak) {
                    a.push_back(o.validation.intensity[q]);
                    b.push_back(t[q]);
                }
            o.pictureCorrelation.push_back(pearson(a, b));
        }
        result.outcomes.push_back(std::move(o));
    }
    if (settings.compareAlone) {
        for (std::size_t k = 0; k < count; ++k) {
            if (cancelled(progress)) return R::failure("the design was cancelled");
            // The same condition, the only one: the same algorithm, iterations and levels (over one wave).
            WaveConditionsProblem alone;
            WaveCondition c = problem.conditions[k];
            c.phaseScale = 1.0;
            alone.conditions = {c};
            alone.levels = problem.levels;
            alone.depth = kTwoPi;
            std::vector<WaveDesignIterate> ignored;
            const double from = designShare + 0.05 + 0.35 * static_cast<double>(k) / static_cast<double>(count);
            const double to = designShare + 0.05 + 0.35 * static_cast<double>(k + 1) / static_cast<double>(count);
            auto lonePhi = optimize(alone, settings, kTwoPi, ignored, pool, progress, from, to);
            if (!lonePhi) return R::failure(lonePhi.message());
            std::vector<double> lone = lonePhi.take();
            if (problem.levels >= 2) {
                auto q = onLevels(alone, settings, kTwoPi, lone, ignored, pool, nullptr);
                if (!q) return R::failure(q.message());
                lone = q.take();
            }
            auto v = evaluateWaveCondition(c, lone, settings.upsample, settings.padding, pool, true);
            if (v) {
                result.outcomes[k].alone = v.take();
                result.outcomes[k].aloneValidated = true;
            }
        }
    }
    // The compromises, from the propagations.
    for (std::size_t k = 0; k < count; ++k) {
        const WaveConditionOutcome& o = result.outcomes[k];
        const WaveDesignMetrics& m = o.validation.metrics;
        std::string line = "Under " + o.name + format(": correlation %.2f with its own picture, %.0f %% of the light in it", m.correlation,
                                                      100.0 * m.efficiency);
        if (o.aloneValidated)
            line = "Under " + o.name +
                   format(": correlation %.2f with its own picture, %.0f %% of the light in it (designed for it alone: %.2f and %.0f %%)",
                          m.correlation, 100.0 * m.efficiency, o.alone.metrics.correlation, 100.0 * o.alone.metrics.efficiency);
        double worstOther = 0.0;
        std::string worstName;
        for (std::size_t j = 0; j < count; ++j)
            if (j != k && o.pictureCorrelation[j] > worstOther) {
                worstOther = o.pictureCorrelation[j];
                worstName = result.outcomes[j].name;
            }
        if (!worstName.empty())
            line += format("; its output correlates %.2f with ", worstOther) + worstName + "'s picture.";
        else
            line += "; its output does not resemble the other pictures.";
        result.compromises.push_back(line);
        if (o.aloneValidated && o.alone.metrics.efficiency > 0.0) {
            const double share = m.efficiency / o.alone.metrics.efficiency;
            if (share < 0.8)
                result.compromises.push_back(o.name + format(" keeps %.0f %% of the light a lone design gives it: the element divides "
                                                             "its light between the conditions.",
                                                             100.0 * share));
        }
        if (m.correlation < 0.5)
            result.compromises.push_back(o.name + " is not met (its correlation is below 0.5): the conditions conflict, or ask for "
                                                  "more than the cells can carry.");
        if (!o.validation.reliable && !o.validation.checks.empty())
            result.compromises.push_back(o.name + "'s propagation flagged a check: " + o.validation.checks.front());
    }
    result.statements.push_back(format("One element of %.0f × %.0f cells, its design phase over %.2f waves",
                                       static_cast<double>(problem.conditions.front().problem.input.nx),
                                       static_cast<double>(problem.conditions.front().problem.input.nx), result.depth / kTwoPi) +
                                (problem.levels >= 2 ? format(" on %.0f levels", static_cast<double>(problem.levels)) : std::string(", continuous")) +
                                format(", designed for %.0f conditions at once by ", static_cast<double>(count)) +
                                (sameScales(problem) && !bounded(problem, result.depth) ? "the joint iterative Fourier transform and " : "") +
                                "limited-memory BFGS on the conditions' summed error.");
    result.statements.push_back("Every figure comes from an independent propagation of the one element under each condition (flat "
                                "pixels, the condition's wavelength and tilt, the engine's lens or Fresnel transform), never from the "
                                "optimizer.");
    if (settings.compareAlone)
        result.statements.push_back("Each condition was also designed alone with the same algorithm and propagated the same way: "
                                    "the difference is what sharing the element costs.");
    report(progress, 1.0, "done");
    result.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return result;
}

}  // namespace resonant::optics
