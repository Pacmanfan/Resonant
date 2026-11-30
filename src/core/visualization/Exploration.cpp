#include "visualization/Exploration.h"

#include "foundation/Dimensions.h"
#include "visualization/DerivedQuantities.h"
#include "visualization/FieldSampling.h"

#include <Eigen/Dense>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace resonant::visualization {

namespace {

std::string number(double v)
{
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.4g", v);
    return buffer;
}

// The frame(s) and weight for a time: (k, k + 1, w) with w = 0 for one frame.
std::tuple<std::size_t, std::size_t, double> bracket(const FieldDataset& d, double t, TimeReading reading)
{
    const auto& f = d.frames;
    std::size_t k = 0;
    while (k + 1 < f.size() && f[k + 1].time <= t)
        ++k;
    if (reading == TimeReading::LinearBetweenFrames && k + 1 < f.size() && t > f[k].time)
        return {k, k + 1, (t - f[k].time) / (f[k + 1].time - f[k].time)};
    return {k, k, 0.0};
}

}  // namespace

Result<FieldDataset> atTime(const FieldDataset& d, double t, TimeReading reading)
{
    using R = Result<FieldDataset>;
    if (Status s = d.validate(); !s)
        return R::failure(s.message());
    if (d.metadata.time.kind == TimeKind::Harmonic) {
        if (d.metadata.time.phaseConvention != "e^{+j omega t}")
            return R::failure("a harmonic dataset is read at a time under the convention e^{+j omega t}");
        return instantaneous(d, 2.0 * kPi * d.metadata.time.frequencyHz * t);
    }
    if (d.metadata.time.kind == TimeKind::Static)
        return d;
    const auto [a, b, w] = bracket(d, t, reading);
    FieldDataset out = d;
    out.frames.clear();
    if (w == 0.0) {
        out.frames.push_back(d.frames[a]);
        out.metadata.time = {TimeKind::Static, 0.0, "", "", "", "the frame at t = " + number(d.frames[a].time) + " s"};
    } else {
        FieldFrame f;
        f.time = t;
        for (std::size_t c = 0; c < d.frames[a].components.size(); ++c) {
            if (d.complex) {
                std::vector<std::complex<double>> v(d.tupleCount());
                for (std::size_t i = 0; i < v.size(); ++i)
                    v[i] = (1.0 - w) * d.frames[a].components[c].value(i) + w * d.frames[b].components[c].value(i);
                f.components.push_back(ValueView::own(std::move(v)));
            } else {
                std::vector<double> v(d.tupleCount());
                for (std::size_t i = 0; i < v.size(); ++i)
                    v[i] = (1.0 - w) * d.frames[a].components[c].real(i) + w * d.frames[b].components[c].real(i);
                f.components.push_back(ValueView::own(std::move(v)));
            }
        }
        out.frames.push_back(std::move(f));
        out.metadata.provenance = Provenance::Derived;
        out.metadata.derivation.push_back("linear interpolation in time between the frames at " + number(d.frames[a].time) + " s and " +
                                          number(d.frames[b].time) + " s (a reconstruction: nothing was computed at " + number(t) + " s)");
        out.metadata.time = {TimeKind::Static, 0.0, "", "", "", "interpolated at t = " + number(t) + " s"};
    }
    return out;
}

Probe probe(const std::vector<const FieldDataset*>& datasets, const Vec3& position, double time, TimeReading reading)
{
    Probe p;
    p.position = position;
    p.time = time;
    for (const FieldDataset* d : datasets) {
        ProbeReading r;
        if (!d) {
            r.reason = "no dataset";
            p.readings.push_back(r);
            continue;
        }
        r.dataset = d->name;
        r.quantity = d->metadata.quantity.name;
        r.unit = d->metadata.quantity.unit;
        r.source = d->metadata.sourceSolver + (d->metadata.sourceResult.empty() ? "" : " / " + d->metadata.sourceResult);
        r.provenance = std::string(toString(d->metadata.provenance));
        r.frame = d->metadata.frame;
        r.labels = d->layout.labels;
        for (const UncertaintyEntry& u : d->metadata.uncertainty)
            r.uncertainty.push_back(std::string(toString(u.category)) + ": " + u.description);
        if (d->metadata.uncertainty.empty())
            for (const Unknown& u : d->metadata.unknowns)
                if (u.fact == "uncertainty")
                    r.uncertainty.push_back("not stated: " + u.reason);
        std::size_t frame = 0;
        double w = 0.0;
        std::size_t next = 0;
        if (d->metadata.time.kind == TimeKind::Series) {
            std::tie(frame, next, w) = bracket(*d, time, reading);
            r.time = w > 0.0 ? time : d->frames[frame].time;
            r.timeInterpolated = w > 0.0;
        } else {
            r.time = time;
        }
        Result<FieldSample> s = d->geometry->kind == GeometryKind::Axis ? sampleAxisAt(*d, frame, position.x()) : sampleAt(*d, frame, position);
        if (!s) {
            r.reason = s.message();
            p.readings.push_back(r);
            continue;
        }
        if (!s.value().valid) {
            r.reason = s.value().reason;
            p.readings.push_back(r);
            continue;
        }
        r.values = s.value().values;
        if (w > 0.0) {
            auto s2 = sampleAt(*d, next, position);
            if (!s2 || !s2.value().valid) {
                r.reason = "no value at the next frame";
                r.values.clear();
                p.readings.push_back(r);
                continue;
            }
            for (std::size_t c = 0; c < r.values.size(); ++c)
                r.values[c] = (1.0 - w) * r.values[c] + w * s2.value().values[c];
        }
        r.valid = true;
        if (d->complex)
            for (const auto& v : r.values) {
                r.magnitude.push_back(std::abs(v));
                r.phase.push_back(wrapPhase(std::arg(v)));
            }
        p.readings.push_back(std::move(r));
    }
    return p;
}

Result<Profile> profileAlong(const FieldDataset& d, const std::vector<Vec3>& path, double step, double time, TimeReading reading)
{
    using R = Result<Profile>;
    if (path.size() < 2 || !(step > 0.0))
        return R::failure("a path of at least two points and a positive step");
    auto at = atTime(d, time, reading);
    if (!at)
        return R::failure(at.message());
    Profile p;
    p.unit = d.metadata.quantity.unit;
    double travelled = 0.0;
    for (std::size_t i = 0; i + 1 < path.size(); ++i) {
        const double length = (path[i + 1] - path[i]).norm();
        const int steps = std::max(1, static_cast<int>(std::ceil(length / step)));
        for (int k = (i == 0 ? 0 : 1); k <= steps; ++k) {
            const double f = static_cast<double>(k) / steps;
            const Vec3 x = path[i] + f * (path[i + 1] - path[i]);
            auto s = sampleAt(at.value(), 0, x);
            p.points.push_back(x);
            p.distance.push_back(travelled + f * length);
            if (s && s.value().valid)
                p.values.push_back(s.value().values);
            else {
                p.values.emplace_back();
                ++p.withoutValue;
            }
        }
        travelled += length;
    }
    return p;
}

int LinkedState::listen(Listener l)
{
    listeners_[next_] = std::move(l);
    return next_++;
}

void LinkedState::forget(int id)
{
    listeners_.erase(id);
}

void LinkedState::notify(const std::string& what)
{
    for (const auto& [id, l] : std::map<int, Listener>(listeners_))
        l(what);
}

void LinkedState::setTime(double t)
{
    if (t == time_)
        return;
    time_ = t;
    notify("time");
}

void LinkedState::setFrequency(double hz)
{
    if (hz == frequency_)
        return;
    frequency_ = hz;
    notify("frequency");
}

void LinkedState::setSelection(const std::string& id)
{
    if (id == selection_)
        return;
    selection_ = id;
    notify("selection");
}

void LinkedState::setProbe(const Vec3& position)
{
    probe_ = position;
    notify("probe");
}

Timeline::Timeline(double start, double end) : start_(start), end_(std::max(start, end)), time_(start) {}

void Timeline::stop()
{
    playing_ = false;
    time_ = reverse_ ? end_ : start_;
}

void Timeline::setSpeed(double speed)
{
    if (speed > 0.0 && std::isfinite(speed))
        speed_ = speed;
}

void Timeline::scrub(double t)
{
    time_ = std::clamp(t, start_, end_);
}

void Timeline::stepForward(const std::vector<double>& frames, double dt)
{
    if (!frames.empty()) {
        auto it = std::upper_bound(frames.begin(), frames.end(), time_ + 1e-12 * std::max(1.0, std::abs(time_)));
        if (it != frames.end())
            time_ = std::min(*it, end_);
        return;
    }
    scrub(time_ + dt);
}

void Timeline::stepBackward(const std::vector<double>& frames, double dt)
{
    if (!frames.empty()) {
        auto it = std::lower_bound(frames.begin(), frames.end(), time_ - 1e-12 * std::max(1.0, std::abs(time_)));
        if (it != frames.begin())
            time_ = std::max(*(it - 1), start_);
        return;
    }
    scrub(time_ - dt);
}

double Timeline::advance(double wall)
{
    if (!playing_ || !(wall > 0.0))
        return time_;
    double t = time_ + (reverse_ ? -1.0 : 1.0) * speed_ * wall;
    const double span = end_ - start_;
    if (t > end_ || t < start_) {
        if (loop_ && span > 0.0) {
            t = start_ + std::fmod(std::fmod(t - start_, span) + span, span);
        } else {
            t = std::clamp(t, start_, end_);
            playing_ = false;
        }
    }
    time_ = t;
    return time_;
}

void Timeline::bookmark(const std::string& name)
{
    bookmarks_[name] = time_;
}

Result<double> Timeline::jumpTo(const std::string& name)
{
    auto it = bookmarks_.find(name);
    if (it == bookmarks_.end())
        return Result<double>::failure("no bookmark '" + name + "'");
    time_ = it->second;
    return time_;
}

Result<FieldDataset> difference(const FieldDataset& a, const FieldDataset& b)
{
    using R = Result<FieldDataset>;
    if (Status s = a.validate(); !s)
        return R::failure(s.message());
    if (Status s = b.validate(); !s)
        return R::failure(s.message());
    if (a.layout.components() != b.layout.components() || a.layout.rank != b.layout.rank || a.complex != b.complex)
        return R::failure("only the same kind of quantity can be compared (rank, components, real or complex)");
    auto factor = convertUnit(1.0, b.metadata.quantity.unit, a.metadata.quantity.unit);
    if (!factor)
        return R::failure("'" + b.metadata.quantity.unit + "' and '" + a.metadata.quantity.unit + "' are not one quantity");
    if (a.association != Association::Point && a.geometry != b.geometry)
        return R::failure("cell values are compared on the same geometry only");
    // Which frame of b goes with each frame of a: the same instant of two series, or b's one frame.
    const bool aSeries = a.metadata.time.kind == TimeKind::Series, bSeries = b.metadata.time.kind == TimeKind::Series;
    if (aSeries != bSeries && bSeries)
        return R::failure("a series is compared with a series recorded at the same instants (or a single state with a single state)");
    std::vector<std::size_t> partner(a.frames.size(), 0);
    if (aSeries && bSeries) {
        if (a.frames.size() != b.frames.size())
            return R::failure("the two series have different numbers of instants");
        for (std::size_t f = 0; f < a.frames.size(); ++f) {
            const double ta = a.frames[f].time, tb = b.frames[f].time;
            if (std::abs(ta - tb) > 1e-9 * std::max({1.0, std::abs(ta), std::abs(tb)}))
                return R::failure("the two series were recorded at different instants (" + std::to_string(ta) + " s and " + std::to_string(tb) + " s)");
            partner[f] = f;
        }
    }
    const std::size_t n = a.tupleCount();
    const int components = a.layout.components();
    std::vector<std::uint8_t> valid(n, 1);
    bool any = false;
    FieldDataset out = a;
    out.frames.clear();
    for (std::size_t f = 0; f < a.frames.size(); ++f) {
        std::vector<std::vector<std::complex<double>>> v(static_cast<std::size_t>(components), std::vector<std::complex<double>>(n));
        for (std::size_t t = 0; t < n; ++t) {
            std::vector<std::complex<double>> other;
            if (a.geometry == b.geometry) {
                for (int c = 0; c < components; ++c)
                    other.push_back(b.value(partner[f], t, c));
                if (!b.valid(t))
                    other.clear();
            } else {
                auto sample = sampleAt(b, partner[f], a.geometry->position(t));
                if (sample && sample.value().valid)
                    other = sample.value().values;
            }
            if (other.empty() || !a.valid(t)) {
                valid[t] = 0;
                any = true;
                continue;
            }
            for (int c = 0; c < components; ++c)
                v[static_cast<std::size_t>(c)][t] = a.value(f, t, c) - factor.value() * other[static_cast<std::size_t>(c)];
        }
        FieldFrame frame;
        frame.time = a.frames[f].time;
        for (auto& c : v) {
            if (a.complex) {
                frame.components.push_back(ValueView::own(std::move(c)));
            } else {
                std::vector<double> r(c.size());
                for (std::size_t i = 0; i < c.size(); ++i)
                    r[i] = c[i].real();
                frame.components.push_back(ValueView::own(std::move(r)));
            }
        }
        out.frames.push_back(std::move(frame));
    }
    out.id = a.id + "-minus-" + b.id;
    out.name = a.name + " - " + b.name;
    out.metadata.derivation.push_back("difference: '" + a.name + "' (" + std::string(toString(a.metadata.provenance)) + ") minus '" + b.name + "' (" +
                                      std::string(toString(b.metadata.provenance)) + ")" + (a.geometry == b.geometry ? "" : ", read on the first's samples") +
                                      (aSeries && bSeries ? ", instant by instant" : ""));
    out.metadata.provenance = Provenance::Derived;
    out.metadata.quantity = {a.metadata.quantity.id + ".difference", "difference of " + a.metadata.quantity.name, a.metadata.quantity.unit};
    out.metadata.uncertainty.clear();
    out.metadata.declareUnknown("uncertainty", "not propagated through the difference");
    out.mask = any ? std::optional<Mask>(Mask{ValueView::own(valid), true, "one of the two has no value there"}) : std::nullopt;
    if (Status s = out.validate(); !s)
        return R::failure(s.message());
    return out;
}

double distance(const Vec3& a, const Vec3& b) { return (b - a).norm(); }

double angle(const Vec3& a, const Vec3& vertex, const Vec3& b)
{
    const Vec3 u = a - vertex, v = b - vertex;
    return std::atan2(u.cross(v).norm(), u.dot(v));
}

Result<double> polygonArea(const std::vector<Vec3>& p)
{
    if (p.size() < 3)
        return Result<double>::failure("a polygon has at least three points");
    Vec3 sum = Vec3::Zero();
    for (std::size_t i = 0; i < p.size(); ++i)
        sum += p[i].cross(p[(i + 1) % p.size()]);
    const Vec3 normal = sum.normalized();
    for (const Vec3& q : p)
        if (std::abs((q - p[0]).dot(normal)) > 1e-9 * (1.0 + (q - p[0]).norm()))
            return Result<double>::failure("the polygon is not planar");
    return 0.5 * sum.norm();
}

Result<double> enclosedVolume(const std::vector<Vec3>& points, const std::vector<std::array<std::uint32_t, 3>>& triangles)
{
    std::map<std::pair<std::uint32_t, std::uint32_t>, int> directed;
    double volume = 0.0;
    for (const auto& t : triangles) {
        for (std::uint32_t i : t)
            if (i >= points.size())
                return Result<double>::failure("a triangle refers to a point that does not exist");
        for (int e = 0; e < 3; ++e)
            ++directed[{t[static_cast<std::size_t>(e)], t[static_cast<std::size_t>((e + 1) % 3)]}];
        volume += points[t[0]].dot(points[t[1]].cross(points[t[2]])) / 6.0;
    }
    for (const auto& [e, count] : directed)
        if (count != 1 || !directed.count({e.second, e.first}))
            return Result<double>::failure("the surface is not closed and consistently oriented: it encloses no volume");
    return std::abs(volume);
}

Result<double> lineIntegral(const FieldDataset& d, std::size_t frame, const std::vector<Vec3>& path, double step)
{
    if (Status s = d.validate(); !s)
        return Result<double>::failure(s.message());
    if (d.complex || d.layout.rank > 1)
        return Result<double>::failure("a line integral here is of a real scalar (f dl) or a real vector (F . dl)");
    if (path.size() < 2 || !(step > 0.0))
        return Result<double>::failure("a path of at least two points and a positive step");
    double total = 0.0;
    for (std::size_t i = 0; i + 1 < path.size(); ++i) {
        const Vec3 a = path[i], b = path[i + 1], dl = b - a;
        const int n = std::max(1, static_cast<int>(std::ceil(dl.norm() / step)));
        // Composite trapezoid rule along the segment.
        for (int k = 0; k <= n; ++k) {
            auto s = sampleAt(d, frame, a + (static_cast<double>(k) / n) * dl);
            if (!s || !s.value().valid)
                return Result<double>::failure("the path leaves the field (or crosses masked samples)");
            const auto& v = s.value().values;
            const double f = d.layout.rank == 0 ? v[0].real() * dl.norm() : Vec3(v[0].real(), v[1].real(), v[2].real()).dot(dl);
            total += f / n * ((k == 0 || k == n) ? 0.5 : 1.0);
        }
    }
    return total;
}

Result<double> surfaceIntegral(const FieldDataset& d, std::size_t frame, const std::vector<Vec3>& points, const std::vector<std::array<std::uint32_t, 3>>& triangles)
{
    if (Status s = d.validate(); !s)
        return Result<double>::failure(s.message());
    if (d.complex || d.layout.rank != 1)
        return Result<double>::failure("a flux is the surface integral of a real vector field");
    double total = 0.0;
    for (const auto& t : triangles) {
        const Vec3 a = points[t[0]], b = points[t[1]], c = points[t[2]];
        const Vec3 area = 0.5 * (b - a).cross(c - a);
        // The three-point rule at the edge midpoints: exact for quadratic fields on the triangle.
        const std::array<Vec3, 3> midpoints{Vec3(0.5 * (a + b)), Vec3(0.5 * (b + c)), Vec3(0.5 * (c + a))};
        for (const Vec3& q : midpoints) {
            auto s = sampleAt(d, frame, q);
            if (!s || !s.value().valid)
                return Result<double>::failure("the surface leaves the field (or crosses masked samples)");
            const auto& v = s.value().values;
            total += Vec3(v[0].real(), v[1].real(), v[2].real()).dot(area) / 3.0;
        }
    }
    return total;
}

Result<double> volumeIntegral(const FieldDataset& d, std::size_t frame)
{
    if (Status s = d.validate(); !s)
        return Result<double>::failure(s.message());
    if (d.complex || d.layout.rank != 0)
        return Result<double>::failure("a volume integral here is of a real scalar");
    if (frame >= d.frames.size())
        return Result<double>::failure("no such frame");
    const Geometry& g = *d.geometry;
    if (g.kind != GeometryKind::Grid || g.grid.dimension() != 3)
        return Result<double>::failure("the volume integral is taken over a three-dimensional grid");
    const StructuredGrid& s = g.grid;
    const double cell = std::abs((Eigen::Matrix3d() << s.axisU / (s.nu - 1), s.axisV / (s.nv - 1), s.axisW / (s.nw - 1)).finished().determinant());
    double total = 0.0;
    if (d.association == Association::Cell) {
        for (std::size_t c = 0; c < s.cellCount(); ++c) {
            if (!d.valid(c))
                return Result<double>::failure("a cell is masked: the integral would leave it out");
            total += d.real(frame, c) * cell;
        }
        return total;
    }
    // Point values: the trapezoid rule of the trilinear interpolant (exact for it).
    for (int w = 0; w < s.nw; ++w)
        for (int v = 0; v < s.nv; ++v)
            for (int u = 0; u < s.nu; ++u) {
                const std::size_t t = s.index(u, v, w);
                if (!d.valid(t))
                    return Result<double>::failure("a sample is masked: the integral would leave it out");
                const double weight = (u == 0 || u == s.nu - 1 ? 0.5 : 1.0) * (v == 0 || v == s.nv - 1 ? 0.5 : 1.0) * (w == 0 || w == s.nw - 1 ? 0.5 : 1.0);
                total += weight * d.real(frame, t) * cell;
            }
    return total;
}

}  // namespace resonant::visualization
