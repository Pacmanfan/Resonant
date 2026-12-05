#include "visualization/FlowLines.h"

#include "foundation/Dimensions.h"
#include "visualization/FieldSampling.h"

#include <Eigen/Dense>

#include <algorithm>
#include <cmath>
#include <array>
#include <cstdio>
#include <functional>
#include <limits>
#include <optional>
#include <random>

namespace resonant::visualization {

namespace {

constexpr double kPi = 3.14159265358979323846;

std::string number(double v)
{
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.4g", v);
    return buffer;
}

// Reads a real vector dataset at a position (and, for a series, at a time between frames).
class VectorSource {
public:
    VectorSource(const FieldDataset& d, double tolerance) : d_(d), tolerance_(tolerance) {}

    // The vector at `p` in frame `frame`, or the reason there is none.
    std::optional<Vec3> at(std::size_t frame, const Vec3& p, Termination* why) const
    {
        auto s = sampleValidated(d_, frame, p, tolerance_);
        if (!s || !s.value().inside) {
            if (why)
                *why = Termination::LeftDomain;
            return std::nullopt;
        }
        if (!s.value().valid) {
            if (why)
                *why = Termination::NoValue;
            return std::nullopt;
        }
        const auto& v = s.value().values;
        return Vec3(v[0].real(), v[1].real(), v[2].real());
    }

    // The vector at time t: linear in time between the frames that bracket it.
    std::optional<Vec3> at(double t, const Vec3& p, Termination* why) const
    {
        const auto& f = d_.frames;
        if (t < f.front().time - 1e-12 * std::abs(f.front().time) || t > f.back().time + 1e-12 * std::abs(f.back().time)) {
            if (why)
                *why = Termination::MaximumTime;
            return std::nullopt;
        }
        std::size_t k = 0;
        while (k + 2 < f.size() && f[k + 1].time < t)
            ++k;
        const double t0 = f[k].time, t1 = f[k + 1].time, w = std::clamp((t - t0) / (t1 - t0), 0.0, 1.0);
        auto a = at(k, p, why);
        if (!a)
            return std::nullopt;
        if (w == 0.0)
            return a;
        auto b = at(k + 1, p, why);
        if (!b)
            return std::nullopt;
        return (1.0 - w) * *a + w * *b;
    }

private:
    const FieldDataset& d_;
    double tolerance_;
};

// Dormand-Prince 5(4) coefficients.
constexpr double kA[7][6] = {{0, 0, 0, 0, 0, 0},
                             {1.0 / 5, 0, 0, 0, 0, 0},
                             {3.0 / 40, 9.0 / 40, 0, 0, 0, 0},
                             {44.0 / 45, -56.0 / 15, 32.0 / 9, 0, 0, 0},
                             {19372.0 / 6561, -25360.0 / 2187, 64448.0 / 6561, -212.0 / 729, 0, 0},
                             {9017.0 / 3168, -355.0 / 33, 46732.0 / 5247, 49.0 / 176, -5103.0 / 18656, 0},
                             {35.0 / 384, 0, 500.0 / 1113, 125.0 / 192, -2187.0 / 6784, 11.0 / 84}};
constexpr double kC[7] = {0, 1.0 / 5, 3.0 / 10, 4.0 / 5, 8.0 / 9, 1, 1};
constexpr double kB5[7] = {35.0 / 384, 0, 500.0 / 1113, 125.0 / 192, -2187.0 / 6784, 11.0 / 84, 0};
constexpr double kB4[7] = {5179.0 / 57600, 0, 7571.0 / 16695, 393.0 / 640, -92097.0 / 339200, 187.0 / 2100, 1.0 / 40};

// One integration of dx/dq = f(q, x) from (q0, x0) in the direction of sign(h), until a stop.
struct Track {
    std::vector<Vec3> points;
    std::vector<double> parameter, tau, speed;
    Termination end = Termination::None;
};

using Rhs = std::function<std::optional<Vec3>(double, const Vec3&, Termination*)>;

Track integrate(const Rhs& f, const std::function<double(double, const Vec3&)>& speedAt, double q0, const Vec3& x0, double h,
                double qLimit, double lengthLimit, int maxSteps, Integrator method, double tolerance, double hMax, bool tauFromSpeed)
{
    Track track;
    Termination why = Termination::None;
    auto f0 = f(q0, x0, &why);
    if (!f0) {
        track.end = why;
        return track;
    }
    double q = q0, length = 0.0, tau = 0.0;
    Vec3 x = x0;
    track.points.push_back(x);
    track.parameter.push_back(q);
    track.tau.push_back(0.0);
    track.speed.push_back(speedAt(q, x));
    const double sign = h > 0.0 ? 1.0 : -1.0;
    double step = std::abs(h);
    for (int n = 0; n < maxSteps; ++n) {
        if (std::abs(q - q0) >= std::abs(qLimit - q0) - 1e-15 * std::max(1.0, std::abs(qLimit))) {
            track.end = Termination::MaximumTime;
            return track;
        }
        step = std::min(step, std::abs(qLimit - q));
        Vec3 next;
        bool accepted = false;
        while (!accepted) {
            const double hs = sign * step;
            if (method == Integrator::RungeKutta4) {
                auto k1 = f(q, x, &why);
                auto k2 = k1 ? f(q + 0.5 * hs, x + 0.5 * hs * *k1, &why) : std::nullopt;
                auto k3 = k2 ? f(q + 0.5 * hs, x + 0.5 * hs * *k2, &why) : std::nullopt;
                auto k4 = k3 ? f(q + hs, x + hs * *k3, &why) : std::nullopt;
                if (!k4) {
                    track.end = why;
                    return track;
                }
                next = x + hs / 6.0 * (*k1 + 2.0 * *k2 + 2.0 * *k3 + *k4);
                accepted = true;
            } else {
                std::array<Vec3, 7> k;
                bool ok = true;
                for (int i = 0; i < 7 && ok; ++i) {
                    Vec3 xi = x;
                    for (int j = 0; j < i; ++j)
                        xi += hs * kA[i][j] * k[static_cast<std::size_t>(j)];
                    auto ki = f(q + kC[i] * hs, xi, &why);
                    if (!ki)
                        ok = false;
                    else
                        k[static_cast<std::size_t>(i)] = *ki;
                }
                if (!ok) {
                    // A stage left the data: retry smaller, and stop when the step is negligible.
                    step *= 0.5;
                    if (step < 1e-6 * hMax) {
                        track.end = why;
                        return track;
                    }
                    continue;
                }
                Vec3 high = x, error = Vec3::Zero();
                for (int i = 0; i < 7; ++i) {
                    high += hs * kB5[i] * k[static_cast<std::size_t>(i)];
                    error += hs * (kB5[i] - kB4[i]) * k[static_cast<std::size_t>(i)];
                }
                const double e = error.norm();
                const double factor = e > 0.0 ? 0.9 * std::pow(tolerance / e, 0.2) : 5.0;
                if (e <= tolerance) {
                    next = high;
                    accepted = true;
                    step = std::min(hMax, step * std::clamp(factor, 0.2, 5.0));
                    // The step taken was hs; continue with the new one next time.
                    q += hs;
                    // Streamlines: the parameter is the arc length (unit tangent), so ds = |h|, not the chord.
                    const double ds = tauFromSpeed ? std::abs(hs) : (next - x).norm();
                    length += ds;
                    const double s0 = track.speed.back(), s1 = speedAt(q, next);
                    tau += tauFromSpeed ? 0.5 * ds * (1.0 / std::max(s0, 1e-300) + 1.0 / std::max(s1, 1e-300)) : std::abs(hs);
                    x = next;
                    track.points.push_back(x);
                    track.parameter.push_back(q);
                    track.tau.push_back(sign * tau);
                    track.speed.push_back(s1);
                    if (length >= lengthLimit) {
                        track.end = Termination::MaximumLength;
                        return track;
                    }
                    break;
                }
                step *= std::clamp(factor, 0.2, 1.0);
                if (step < 1e-9 * hMax) {
                    track.end = Termination::StepTooSmall;
                    return track;
                }
            }
        }
        if (method == Integrator::RungeKutta4) {
            const double hs = sign * step;
            q += hs;
            const double ds = tauFromSpeed ? std::abs(hs) : (next - x).norm();
            length += ds;
            const double s0 = track.speed.back(), s1 = speedAt(q, next);
            tau += tauFromSpeed ? 0.5 * ds * (1.0 / std::max(s0, 1e-300) + 1.0 / std::max(s1, 1e-300)) : std::abs(hs);
            x = next;
            track.points.push_back(x);
            track.parameter.push_back(q);
            track.tau.push_back(sign * tau);
            track.speed.push_back(s1);
            if (length >= lengthLimit) {
                track.end = Termination::MaximumLength;
                return track;
            }
        }
    }
    track.end = Termination::MaximumSteps;
    return track;
}

Status checkVectorField(const FieldDataset& d)
{
    if (Status s = d.validate(); !s)
        return s;
    if (d.layout.rank != 1)
        return Status::failure("flow lines follow a vector field ('" + d.metadata.quantity.name + "' is not one)");
    if (d.complex)
        return Status::failure("harmonic phasors have no single direction: choose an instant first (the instantaneous value at a phase)");
    if (d.geometry->kind == GeometryKind::Axis || d.geometry->kind == GeometryKind::Points)
        return Status::failure("flow lines need a field defined between its samples (a grid or a mesh)");
    if (d.metadata.interpolation == Interpolation::None)
        return Status::failure("the field has values only at its samples: nothing can be followed between them");
    return Status::success();
}

double extentOf(const Geometry& g)
{
    Vec3 lo = Vec3::Constant(std::numeric_limits<double>::infinity()), hi = -lo;
    if (g.kind == GeometryKind::Grid) {
        const StructuredGrid& s = g.grid;
        for (int a : {0, s.nu - 1})
            for (int b : {0, s.nv - 1})
                for (int c : {0, s.nw - 1}) {
                    const Vec3 p = s.point(a, b, c);
                    lo = lo.cwiseMin(p);
                    hi = hi.cwiseMax(p);
                }
    } else {
        for (std::size_t i = 0; i < g.pointCount(); ++i) {
            lo = lo.cwiseMin(g.position(i));
            hi = hi.cwiseMax(g.position(i));
        }
    }
    return lo.allFinite() ? (hi - lo).norm() : 0.0;
}

bool isVelocity(const std::string& unit)
{
    const auto v = parseUnit("m/s");
    return v.ok() && hasDimension(unit, v.value().dimension);
}

}  // namespace

std::string_view toString(Termination t)
{
    switch (t) {
    case Termination::None: return "none";
    case Termination::LeftDomain: return "left the data";
    case Termination::NoValue: return "reached data without a value";
    case Termination::Stagnation: return "stagnation (speed below the minimum)";
    case Termination::MaximumLength: return "maximum length";
    case Termination::MaximumSteps: return "maximum number of steps";
    case Termination::MaximumTime: return "end of the time interval";
    case Termination::StepTooSmall: return "step too small for the tolerance";
    case Termination::PointBudget: return "the line's share of the point budget";
    }
    return "none";
}

double FlowLine::length() const
{
    double l = 0.0;
    for (std::size_t i = 1; i < points.size(); ++i)
        l += (points[i] - points[i - 1]).norm();
    return l;
}

std::vector<Vec3> seedGrid(const StructuredGrid& grid)
{
    const Geometry g = Geometry::ofGrid(grid);
    std::vector<Vec3> seeds;
    for (std::size_t i = 0; i < g.pointCount(); ++i)
        seeds.push_back(g.position(i));
    return seeds;
}

std::size_t FlowLineSet::pointCount() const
{
    std::size_t n = 0;
    for (const FlowLine& l : lines)
        n += l.points.size();
    return n;
}

Seeding seedsAcross(const Geometry& g, int stride, std::size_t maximum)
{
    Seeding s;
    s.stride = std::max(stride, 1);
    const auto along = [](int n, int step) { return static_cast<std::size_t>((std::max(n, 1) + step - 1) / step); };
    const auto count = [&](int step) {
        if (g.kind == GeometryKind::Grid)
            return along(g.grid.nu, step) * along(g.grid.nv, step) * along(g.grid.nw, step);
        return (g.pointCount() + static_cast<std::size_t>(step) - 1) / static_cast<std::size_t>(step);
    };
    s.requested = count(s.stride);
    if (maximum > 0 && s.requested > maximum) {
        if (g.kind == GeometryKind::Grid) {
            const int longest = std::max({g.grid.nu, g.grid.nv, g.grid.nw, 1});
            while (count(s.stride) > maximum && s.stride < longest)
                ++s.stride;
        } else {
            s.stride = static_cast<int>(std::min<std::size_t>((g.pointCount() + maximum - 1) / maximum, std::numeric_limits<int>::max()));
        }
        s.notice = "seeds every " + std::to_string(s.stride) + (g.kind == GeometryKind::Grid ? " samples along each axis" : " points") + ": " +
                   std::to_string(count(s.stride)) + " lines instead of " + std::to_string(s.requested) + " (the line budget is " +
                   std::to_string(maximum) + ")";
    }
    if (g.kind == GeometryKind::Grid) {
        const StructuredGrid& grid = g.grid;
        for (int w = 0; w < grid.nw; w += s.stride)
            for (int v = 0; v < grid.nv; v += s.stride)
                for (int u = 0; u < grid.nu; u += s.stride)
                    s.seeds.push_back(grid.point(u, v, w));
    } else {
        for (std::size_t i = 0; i < g.pointCount(); i += static_cast<std::size_t>(s.stride))
            s.seeds.push_back(g.position(i));
    }
    return s;
}

Result<std::vector<Vec3>> seedRegion(const Geometry& g, int region, int stride)
{
    using R = Result<std::vector<Vec3>>;
    if (g.kind != GeometryKind::Mesh || g.mesh.cellRegion.empty())
        return R::failure("seeding by region needs a mesh with regions");
    if (region < 0 || region >= static_cast<int>(g.regions.size()))
        return R::failure("no region " + std::to_string(region));
    if (stride < 1)
        return R::failure("a stride of at least 1");
    std::vector<Vec3> seeds;
    int k = 0;
    for (std::size_t c = 0; c < g.mesh.cellCount(); ++c) {
        if (g.mesh.cellRegion[c] != region)
            continue;
        if (k++ % stride != 0)
            continue;
        const int corners = g.mesh.types[c] == CellType::Hexa20 ? 8 : g.mesh.nodesOf(c);
        Vec3 p = Vec3::Zero();
        for (int n = 0; n < corners; ++n)
            p += (*g.mesh.points)[g.mesh.node(c, n)];
        seeds.push_back(p / corners);
    }
    return seeds;
}

Result<FlowLineSet> streamlines(const FieldDataset& d, std::size_t frame, const std::vector<Vec3>& seeds, const FlowOptions& o)
{
    using R = Result<FlowLineSet>;
    if (Status s = checkVectorField(d); !s)
        return R::failure(s.message());
    if (frame >= d.frames.size())
        return R::failure("the dataset has no frame " + std::to_string(frame));
    const double spacing = std::max(d.geometry->characteristicSpacing(), 1e-300);
    const double extent = extentOf(*d.geometry);
    const double h = o.step > 0.0 ? o.step : 0.25 * spacing;
    const double lengthLimit = o.maximumLength > 0.0 ? o.maximumLength : 10.0 * extent;
    const VectorSource source(d, 1e-6 * spacing);
    const Rhs unit = [&](double, const Vec3& x, Termination* why) -> std::optional<Vec3> {
        auto v = source.at(frame, x, why);
        if (!v)
            return std::nullopt;
        const double m = v->norm();
        if (!(m > o.minimumSpeed) || !(m > 0.0)) {
            if (why)
                *why = Termination::Stagnation;
            return std::nullopt;
        }
        return *v / m;
    };
    const auto speed = [&](double, const Vec3& x) {
        auto v = source.at(frame, x, nullptr);
        return v ? v->norm() : 0.0;
    };
    FlowLineSet set;
    set.kind = "streamline";
    set.unit = d.metadata.quantity.unit;
    set.seeds = seeds.size();
    const double inf = std::numeric_limits<double>::infinity();
    // The point budget (REQ-CHAT-20261203-003): every n-th seed when the seeds are more than the budget
    // gives lines of kMinimumPointsPerLine, and each line its even share of the budget - a line of
    // both directions has at most 2 * steps + 1 points. The work is then bounded by the budget.
    const bool both = o.direction == FlowDirection::Both;
    std::size_t seedStride = 1, stepsPerDirection = static_cast<std::size_t>(std::max(o.maximumSteps, 0));
    if (o.maximumPoints > 0 && !seeds.empty()) {
        const std::size_t lines = std::max<std::size_t>(o.maximumPoints / kMinimumPointsPerLine, 1);
        seedStride = (seeds.size() + lines - 1) / lines;
        const std::size_t traced = (seeds.size() + seedStride - 1) / seedStride;
        const std::size_t share = o.maximumPoints / traced;
        stepsPerDirection = std::min(stepsPerDirection, share > 1 ? (both ? (share - 1) / 2 : share - 1) : std::size_t{0});
    }
    const bool budgeted = stepsPerDirection < static_cast<std::size_t>(std::max(o.maximumSteps, 0));
    const int steps = static_cast<int>(std::min<std::size_t>(stepsPerDirection, static_cast<std::size_t>(std::numeric_limits<int>::max())));
    const auto ended = [&](Termination end) { return budgeted && end == Termination::MaximumSteps ? Termination::PointBudget : end; };
    for (std::size_t s = 0; s < seeds.size(); s += seedStride) {
        const Vec3& seed = seeds[s];
        ++set.traced;
        FlowLine line;
        line.seed = seed;
        Track forward, backward;
        if (o.direction != FlowDirection::Backward) {
            forward = integrate(unit, speed, 0.0, seed, h, inf, lengthLimit, steps, o.integrator, o.tolerance * spacing, spacing, true);
            forward.end = ended(forward.end);
        }
        if (o.direction != FlowDirection::Forward) {
            backward = integrate(unit, speed, 0.0, seed, -h, -inf, lengthLimit, steps, o.integrator, o.tolerance * spacing, spacing, true);
            backward.end = ended(backward.end);
        }
        set.cut += forward.end == Termination::PointBudget || backward.end == Termination::PointBudget ? 1 : 0;
        // Points from the backward end through the seed to the forward end; arc length negative backward.
        for (std::size_t i = backward.points.size(); i-- > 1;) {
            line.points.push_back(backward.points[i]);
            line.parameter.push_back(-std::abs(backward.parameter[i]));
            line.timeOfFlight.push_back(backward.tau[i]);
            line.speed.push_back(backward.speed[i]);
        }
        line.seedIndex = line.points.size();
        const Track& start = !forward.points.empty() ? forward : backward;
        if (start.points.empty()) {
            line.forwardEnd = forward.end;
            line.backwardEnd = backward.end;
            set.lines.push_back(std::move(line));  // a seed without a value: an empty line, with the reason
            continue;
        }
        for (std::size_t i = 0; i < forward.points.size(); ++i) {
            line.points.push_back(forward.points[i]);
            line.parameter.push_back(forward.parameter[i]);
            line.timeOfFlight.push_back(forward.tau[i]);
            line.speed.push_back(forward.speed[i]);
        }
        if (forward.points.empty()) {
            line.points.push_back(backward.points[0]);
            line.parameter.push_back(0.0);
            line.timeOfFlight.push_back(0.0);
            line.speed.push_back(backward.speed[0]);
        }
        line.forwardEnd = o.direction == FlowDirection::Backward ? Termination::None : forward.end;
        line.backwardEnd = o.direction == FlowDirection::Forward ? Termination::None : backward.end;
        set.lines.push_back(std::move(line));
    }
    set.notes.push_back(std::string(o.integrator == Integrator::RungeKutta4 ? "fourth-order Runge-Kutta, fixed step " + number(h) + " m"
                                                                           : "Dormand-Prince 5(4), position tolerance " + number(o.tolerance * spacing) + " m per step") +
                        "; the field read by its " + std::string(toString(d.metadata.interpolation)) + " interpolation");
    set.notes.push_back(isVelocity(d.metadata.quantity.unit) && d.frames.size() == 1
                            ? "the time of flight is the time a massless tracer needs in this (steady) field"
                            : "the time of flight is a parameter (integral of ds / |v|), not a time: the field is not a steady velocity");
    if (set.truncated()) {
        std::string notice = "point budget " + std::to_string(o.maximumPoints) + ":";
        if (set.traced < set.seeds)
            notice += " every " + std::to_string(seedStride) + (seedStride == 2 ? "nd" : seedStride == 3 ? "rd" : "th") + " seed traced (" +
                      std::to_string(set.traced) + " lines of " + std::to_string(set.seeds) + " seeds)" + (set.cut > 0 ? ";" : "");
        if (set.cut > 0)
            notice += " " + std::to_string(set.cut) + " of " + std::to_string(set.traced) + " lines end at their share of " +
                      std::to_string(both ? 2 * stepsPerDirection + 1 : stepsPerDirection + 1) +
                      " points (the flow goes on beyond them)";
        set.budgetNotice = notice;
        set.notes.push_back(notice);
    }
    return set;
}

Result<FlowLineSet> pathlines(const FieldDataset& d, const std::vector<Vec3>& seeds, double start, double end, const FlowOptions& o)
{
    using R = Result<FlowLineSet>;
    if (Status s = checkVectorField(d); !s)
        return R::failure(s.message());
    if (d.metadata.time.kind != TimeKind::Series || d.frames.size() < 2)
        return R::failure("a pathline needs a time series of the field (at least two frames); one frame gives streamlines, not pathlines");
    if (!isVelocity(d.metadata.quantity.unit))
        return R::failure("a pathline follows a velocity: '" + d.metadata.quantity.unit + "' is not m/s");
    if (!(end > start))
        return R::failure("a pathline runs forward in time: end after start");
    const double spacing = std::max(d.geometry->characteristicSpacing(), 1e-300);
    double interval = std::numeric_limits<double>::infinity();
    for (std::size_t f = 1; f < d.frames.size(); ++f)
        interval = std::min(interval, d.frames[f].time - d.frames[f - 1].time);
    const double h = o.step > 0.0 ? o.step : 0.25 * interval;
    const VectorSource source(d, 1e-6 * spacing);
    const Rhs velocity = [&](double t, const Vec3& x, Termination* why) { return source.at(t, x, why); };
    const auto speed = [&](double t, const Vec3& x) {
        auto v = source.at(t, x, nullptr);
        return v ? v->norm() : 0.0;
    };
    FlowLineSet set;
    set.kind = "pathline";
    set.unit = d.metadata.quantity.unit;
    const double lengthLimit = o.maximumLength > 0.0 ? o.maximumLength : std::numeric_limits<double>::infinity();
    // The time step is bounded by the frame interval; the position tolerance is a fraction of the spacing.
    for (const Vec3& seed : seeds) {
        Track t = integrate(velocity, speed, start, seed, h, end, lengthLimit, o.maximumSteps, o.integrator, o.tolerance * spacing, interval, false);
        FlowLine line;
        line.seed = seed;
        line.points = t.points;
        line.parameter = t.parameter;
        line.timeOfFlight = t.parameter;
        line.speed = t.speed;
        line.forwardEnd = t.end;
        set.lines.push_back(std::move(line));
    }
    set.notes.push_back("pathlines: massless particles in the time-dependent field, read linearly in time between frames, from " + number(start) +
                        " s to " + number(end) + " s");
    return set;
}

Result<FlowLineSet> streaklines(const FieldDataset& d, const std::vector<Vec3>& seeds, double start, double at, double interval, const FlowOptions& o)
{
    using R = Result<FlowLineSet>;
    if (!(interval > 0.0) || !(at > start))
        return R::failure("a streakline needs a positive release interval and an instant after the first release");
    FlowLineSet set;
    set.kind = "streakline";
    set.unit = d.metadata.quantity.unit;
    std::size_t lost = 0;
    for (const Vec3& seed : seeds) {
        FlowLine line;
        line.seed = seed;
        for (int k = 0;; ++k) {
            const double release = start + k * interval;
            if (!(release < at - 1e-9 * interval))
                break;
            auto p = pathlines(d, {seed}, release, at, o);
            if (!p)
                return R::failure(p.message());
            const FlowLine& path = p.value().lines.front();
            if (path.forwardEnd != Termination::MaximumTime || path.points.empty()) {
                ++lost;
                continue;
            }
            line.points.push_back(path.points.back());
            line.parameter.push_back(release);
            line.timeOfFlight.push_back(at - release);
            line.speed.push_back(path.speed.back());
        }
        line.points.push_back(seed);  // the newest particle, released now
        line.parameter.push_back(at);
        line.timeOfFlight.push_back(0.0);
        line.speed.push_back(0.0);
        line.seedIndex = line.points.size() - 1;
        line.forwardEnd = Termination::MaximumTime;
        set.lines.push_back(std::move(line));
    }
    set.notes.push_back("streaklines at t = " + number(at) + " s: particles released every " + number(interval) + " s from " + number(start) + " s");
    if (lost > 0)
        set.notes.push_back(std::to_string(lost) + " released particle(s) left the data before " + number(at) + " s and are not shown");
    return set;
}

Result<ParticleDataset> streamlineTracers(const FlowLineSet& lines, const std::string& field, int perLine, int frames, double period)
{
    using R = Result<ParticleDataset>;
    if (lines.kind != "streamline")
        return R::failure("tracers move along streamlines");
    if (perLine < 1 || frames < 1 || !(period > 0.0))
        return R::failure("at least one tracer per line, one frame and a positive frame period");
    ParticleDataset p;
    p.id = field + "/tracers";
    p.name = "tracers on the streamlines of " + field;
    p.simulated = false;
    p.tracedField = field;
    p.persistentIdentity = true;
    Metadata& m = p.metadata;
    m.sourceSolver = "visualization.streamline-tracers";
    m.sourceResult = field;
    m.quantity = {"position", "tracer position", "m"};
    m.time.kind = frames > 1 ? TimeKind::Series : TimeKind::Static;
    m.time.origin = "the start of the animation";
    m.interpolation = Interpolation::None;
    m.computedPrecision = "double";
    m.provenance = Provenance::Derived;
    m.resolution = std::to_string(perLine) + " tracer(s) on each of " + std::to_string(lines.lines.size()) + " line(s), " + std::to_string(frames) +
                   " frame(s) of " + number(period) + " s";
    m.declareUnknown("uncertainty", "tracers are a display of the field, not a measurement");
    m.derivation.push_back("tracers moved along the streamlines by their time of flight (a massless tracer in a steady field); at the forward "
                           "end a tracer re-enters at the backward end");
    for (const std::string& n : lines.notes)
        m.assumptions.push_back(n);
    std::vector<std::vector<double>> x(static_cast<std::size_t>(frames)), y(x), z(x);
    for (const FlowLine& line : lines.lines) {
        if (line.points.size() < 2)
            continue;
        const double t0 = line.timeOfFlight.front(), t1 = line.timeOfFlight.back(), range = t1 - t0;
        if (!(range > 0.0))
            continue;
        for (int k = 0; k < perLine; ++k)
            for (int f = 0; f < frames; ++f) {
                double tau = t0 + std::fmod(range * k / perLine + f * period, range);
                // The point at time of flight tau (linear between the line's points).
                auto it = std::upper_bound(line.timeOfFlight.begin(), line.timeOfFlight.end(), tau);
                const std::size_t i = std::clamp<std::size_t>(static_cast<std::size_t>(it - line.timeOfFlight.begin()), 1, line.points.size() - 1);
                const double a = line.timeOfFlight[i - 1], b = line.timeOfFlight[i];
                const double w = b > a ? std::clamp((tau - a) / (b - a), 0.0, 1.0) : 0.0;
                const Vec3 q = (1.0 - w) * line.points[i - 1] + w * line.points[i];
                x[static_cast<std::size_t>(f)].push_back(q.x());
                y[static_cast<std::size_t>(f)].push_back(q.y());
                z[static_cast<std::size_t>(f)].push_back(q.z());
            }
    }
    for (int f = 0; f < frames; ++f) {
        ParticleFrame frame;
        frame.time = f * period;
        frame.count = x[static_cast<std::size_t>(f)].size();
        frame.position = {ValueView::own(x[static_cast<std::size_t>(f)]), ValueView::own(y[static_cast<std::size_t>(f)]),
                          ValueView::own(z[static_cast<std::size_t>(f)])};
        p.frames.push_back(std::move(frame));
    }
    if (Status s = p.validate(); !s)
        return R::failure(s.message());
    return p;
}

Result<FieldDataset> lineIntegralConvolution(const FieldDataset& d, std::size_t frame, const LicOptions& o)
{
    using R = Result<FieldDataset>;
    if (Status s = checkVectorField(d); !s)
        return R::failure(s.message());
    if (d.geometry->kind != GeometryKind::Grid || d.geometry->grid.dimension() != 2)
        return R::failure("LIC is computed on a planar grid; for a volume, take a slice");
    if (frame >= d.frames.size())
        return R::failure("the dataset has no frame " + std::to_string(frame));
    if (o.width < 2 || o.height < 2 || !(o.kernelLength >= 0.0) || !(o.contrast > 0.0) || !(o.phase >= 0.0 && o.phase < 1.0))
        return R::failure("LIC options: at least 2 x 2 texels, a non-negative kernel length, a positive contrast, a phase in [0, 1)");
    const StructuredGrid& g = d.geometry->grid;
    std::array<int, 2> axes{0, 1};
    {
        int k = 0;
        const int n[3] = {g.nu, g.nv, g.nw};
        for (int a = 0; a < 3 && k < 2; ++a)
            if (n[a] > 1)
                axes[static_cast<std::size_t>(k++)] = a;
    }
    const Vec3 A = axes[0] == 0 ? g.axisU : axes[0] == 1 ? g.axisV : g.axisW;
    const Vec3 B = axes[1] == 0 ? g.axisU : axes[1] == 1 ? g.axisV : g.axisW;
    // Plane coordinates (s, t) in [0, 1]^2 of a point: the dual basis of A, B.
    Eigen::Matrix<double, 3, 2> basis;
    basis << A, B;
    const Eigen::Matrix<double, 2, 3> dual = (basis.transpose() * basis).inverse() * basis.transpose();
    const double extent = std::max(A.norm(), B.norm());
    const double L = o.kernelLength > 0.0 ? o.kernelLength : extent / 20.0;
    const double texel = std::min(A.norm() / (o.width - 1), B.norm() / (o.height - 1));
    const double h = 0.5 * texel;
    const int steps = std::max(1, static_cast<int>(std::ceil(L / h)));
    // White noise on the output texels, read bilinearly.
    std::mt19937_64 rng(o.seed);
    std::uniform_real_distribution<double> uniform(0.0, 1.0);
    std::vector<double> noise(static_cast<std::size_t>(o.width) * static_cast<std::size_t>(o.height));
    for (double& n : noise)
        n = uniform(rng);
    const auto noiseAt = [&](const Vec3& p) {
        const Eigen::Vector2d st = dual * (p - g.origin);
        const double x = std::clamp(st.x(), 0.0, 1.0) * (o.width - 1), y = std::clamp(st.y(), 0.0, 1.0) * (o.height - 1);
        const int i = std::min(static_cast<int>(x), o.width - 2), j = std::min(static_cast<int>(y), o.height - 2);
        const double fx = x - i, fy = y - j;
        const auto n = [&](int a, int b) { return noise[static_cast<std::size_t>(a) + static_cast<std::size_t>(o.width) * static_cast<std::size_t>(b)]; };
        return (1 - fx) * (1 - fy) * n(i, j) + fx * (1 - fy) * n(i + 1, j) + fx * fy * n(i + 1, j + 1) + (1 - fx) * fy * n(i, j + 1);
    };
    const VectorSource source(d, 1e-6 * std::max(d.geometry->characteristicSpacing(), 1e-300));
    // The in-plane unit direction of the field (its component normal to the plane is not drawn).
    const auto direction = [&](const Vec3& p) -> std::optional<Vec3> {
        auto v = source.at(frame, p, nullptr);
        if (!v)
            return std::nullopt;
        const Eigen::Vector2d c = dual * *v;
        const Vec3 inPlane = basis * c;
        const double m = inPlane.norm();
        if (!(m > 0.0))
            return std::nullopt;
        return inPlane / m;
    };
    const auto kernel = [&](double s) {
        if (!o.periodicKernel)
            return 1.0;
        const double window = 0.5 * (1.0 + std::cos(kPi * s / L));
        return window * 0.5 * (1.0 + std::cos(2.0 * kPi * (2.0 * s / L - o.phase)));
    };
    StructuredGrid out;
    out.origin = g.origin;
    out.nu = out.nv = out.nw = 1;
    out.axisU = out.axisV = out.axisW = Vec3::Zero();
    (axes[0] == 0 ? out.axisU : axes[0] == 1 ? out.axisV : out.axisW) = A;
    (axes[1] == 0 ? out.axisU : axes[1] == 1 ? out.axisV : out.axisW) = B;
    (axes[0] == 0 ? out.nu : axes[0] == 1 ? out.nv : out.nw) = o.width;
    (axes[1] == 0 ? out.nu : axes[1] == 1 ? out.nv : out.nw) = o.height;
    std::vector<float> values(static_cast<std::size_t>(o.width) * static_cast<std::size_t>(o.height), 0.0f);
    std::vector<std::uint8_t> valid(values.size(), 1);
    bool anyInvalid = false;
    for (int j = 0; j < o.height; ++j)
        for (int i = 0; i < o.width; ++i) {
            const Vec3 p0 = g.origin + A * (static_cast<double>(i) / (o.width - 1)) + B * (static_cast<double>(j) / (o.height - 1));
            // Texel order follows the output grid's index along its two sampled axes.
            const std::size_t texelIndex = static_cast<std::size_t>(i) + static_cast<std::size_t>(o.width) * static_cast<std::size_t>(j);
            if (!direction(p0)) {
                valid[texelIndex] = 0;
                anyInvalid = true;
                values[texelIndex] = 0.5f;
                continue;
            }
            double sum = kernel(0.0) * noiseAt(p0), weight = kernel(0.0);
            for (const double sign : {1.0, -1.0}) {
                Vec3 p = p0;
                for (int k = 1; k <= steps; ++k) {
                    // Midpoint (second-order Runge-Kutta) along the normalized field.
                    auto d1 = direction(p);
                    if (!d1)
                        break;
                    auto d2 = direction(p + 0.5 * h * sign * *d1);
                    if (!d2)
                        break;
                    p += h * sign * *d2;
                    const double s = sign * k * h;
                    const double w = kernel(s);
                    sum += w * noiseAt(p);
                    weight += w;
                }
            }
            const double v = weight > 0.0 ? sum / weight : 0.5;
            values[texelIndex] = static_cast<float>(std::clamp(0.5 + o.contrast * (v - 0.5), 0.0, 1.0));
        }
    FieldDataset lic;
    lic.id = d.id + "/lic";
    lic.name = "LIC of " + d.metadata.quantity.name;
    lic.geometry = std::make_shared<const Geometry>(Geometry::ofGrid(out));
    Metadata& m = lic.metadata;
    m = d.metadata;
    m.derivation.push_back("source: " + std::string(toString(d.metadata.provenance)) + " dataset '" + d.name + "'");
    m.derivation.push_back("line integral convolution of white noise (seed " + std::to_string(o.seed) + ") along the in-plane direction of the field, " +
                           (o.periodicKernel ? "periodic Hann kernel at phase " + number(o.phase) : std::string("box kernel")) + " of half-length " +
                           number(L) + " m, second-order steps of " + number(h) + " m; contrast x" + number(o.contrast));
    m.quantity = {d.metadata.quantity.id + ".lic", "LIC texture of " + d.metadata.quantity.name, "1"};
    m.provenance = Provenance::Derived;
    m.interpolation = Interpolation::Linear;
    m.time.kind = TimeKind::Static;
    m.time.meaning = "a texture of the field's direction: its brightness is noise, not a physical value";
    m.spacing = texel;
    m.resolution = std::to_string(o.width) + " x " + std::to_string(o.height) + " texels";
    m.uncertainty.clear();
    m.declareUnknown("uncertainty", "a texture of direction has no physical value to be uncertain about");
    lic.frames.push_back({0.0, {ValueView::own(values)}});
    if (anyInvalid)
        lic.mask = Mask{ValueView::own(valid), true, "the field has no value or no in-plane direction there"};
    if (Status s = lic.validate(); !s)
        return R::failure(s.message());
    return lic;
}

}  // namespace resonant::visualization
