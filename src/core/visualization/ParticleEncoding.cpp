#include "visualization/ParticleEncoding.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <unordered_map>

namespace resonant::visualization {

namespace {

std::string number(double v)
{
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.4g", v);
    return buffer;
}

// The value of a scalar attribute (or the magnitude of a vector one) of particle i at frame f.
double attributeValue(const ParticleAttribute& a, std::size_t f, std::size_t i)
{
    const auto& views = a.frames[a.constant() ? 0 : f];
    if (a.layout.rank == 0)
        return views[0].real(i);
    double s = 0.0;
    for (const ValueView& v : views)
        s += v.real(i) * v.real(i);
    return std::sqrt(s);
}

Vec3 attributeVector(const ParticleAttribute& a, std::size_t f, std::size_t i)
{
    const auto& views = a.frames[a.constant() ? 0 : f];
    return {views[0].real(i), views[1].real(i), views[2].real(i)};
}

}  // namespace

Result<ParticleView> particleView(const ParticleDataset& p, double time, const ParticleEncoding& e)
{
    using R = Result<ParticleView>;
    if (Status s = p.validate(); !s)
        return R::failure(s.message());
    if (!(e.radius >= 0.0) || !(e.sizeScale >= 0.0) || e.trailFrames < 0)
        return R::failure("a non-negative radius, size scale and trail length");
    const ParticleAttribute* color = e.color.empty() ? nullptr : p.attribute(e.color);
    const ParticleAttribute* size = e.size.empty() ? nullptr : p.attribute(e.size);
    const ParticleAttribute* direction = e.direction.empty() ? nullptr : p.attribute(e.direction);
    if (!e.color.empty() && !color)
        return R::failure("the population has no attribute '" + e.color + "' to colour by");
    if (!e.size.empty() && !size)
        return R::failure("the population has no attribute '" + e.size + "' to size by");
    if (!e.direction.empty() && (!direction || direction->layout.rank != 1))
        return R::failure("a direction comes from a vector attribute ('" + e.direction + "' is not one)");
    if (size && !size->categories.empty())
        return R::failure("a size needs a numeric attribute, not categories");
    if (e.trailFrames > 0 && !p.persistentIdentity)
        return R::failure("trails need particles that keep their identity from frame to frame");

    ParticleView view;
    const auto& frames = p.frames;
    std::size_t k = 0;
    while (k + 1 < frames.size() && frames[k + 1].time <= time)
        ++k;
    view.frame = k;
    const bool between = k + 1 < frames.size() && time > frames[k].time && time < frames[k + 1].time;
    view.interpolated = between && p.metadata.interpolation == Interpolation::Linear && p.persistentIdentity;
    view.time = view.interpolated ? time : frames[k].time;
    const double w = view.interpolated ? (time - frames[k].time) / (frames[k + 1].time - frames[k].time) : 0.0;
    if (!view.interpolated && std::abs(time - frames[k].time) > 1e-12 * std::max(1.0, std::abs(time)))
        view.notes.push_back("shown at the recorded frame t = " + number(frames[k].time) + " s (the population is not interpolated between frames)");
    const std::size_t count = frames[k].count;
    const std::size_t stride = e.maximumParticles > 0 && count > e.maximumParticles ? (count + e.maximumParticles - 1) / e.maximumParticles : 1;
    if (stride > 1)
        view.notes.push_back("every " + std::to_string(stride) + " particle(s) shown (" + std::to_string((count + stride - 1) / stride) + " of " +
                             std::to_string(count) + "): the display limit");
    for (std::size_t i = 0; i < count; i += stride) {
        Vec3 x = p.position(k, i);
        if (view.interpolated)
            x = (1.0 - w) * x + w * p.position(k + 1, i);
        view.indices.push_back(i);
        view.positions.push_back(x);
    }
    // The radius: a hundredth of the extent unless stated.
    double radius = e.radius;
    if (!(radius > 0.0)) {
        Vec3 lo = Vec3::Constant(std::numeric_limits<double>::infinity()), hi = -lo;
        for (const Vec3& x : view.positions) {
            lo = lo.cwiseMin(x);
            hi = hi.cwiseMax(x);
        }
        radius = lo.allFinite() && (hi - lo).norm() > 0.0 ? 0.01 * (hi - lo).norm() : 1e-3;
    }
    const auto valueAt = [&](const ParticleAttribute& a, std::size_t i) {
        const double v0 = attributeValue(a, k, i);
        if (!view.interpolated || a.constant() || !a.categories.empty())
            return v0;
        return (1.0 - w) * v0 + w * attributeValue(a, k + 1, i);
    };
    view.colorValues.assign(view.indices.size(), 0.0);
    if (color) {
        view.colorUnit = color->quantity.unit;
        view.categories = color->categories;
        for (std::size_t n = 0; n < view.indices.size(); ++n)
            view.colorValues[n] = valueAt(*color, view.indices[n]);
        if (color->layout.rank == 1)
            view.notes.push_back("coloured by the magnitude of " + color->quantity.name + " (" + color->quantity.unit + ")");
    }
    view.radii.assign(view.indices.size(), radius);
    if (size) {
        view.sizeUnit = size->quantity.unit;
        double largest = 0.0;
        for (std::size_t n = 0; n < view.indices.size(); ++n)
            largest = std::max(largest, std::abs(valueAt(*size, view.indices[n])));
        const double scale = e.sizeScale > 0.0 ? e.sizeScale : (largest > 0.0 ? 2.0 * radius / largest : 0.0);
        for (std::size_t n = 0; n < view.indices.size(); ++n)
            view.radii[n] = scale * std::abs(valueAt(*size, view.indices[n]));
        view.notes.push_back("radius " + number(scale) + " m per " + size->quantity.unit + " of |" + size->quantity.name + "|");
    }
    view.opacities.assign(view.indices.size(), 1.0);
    if (e.opacityByDensity && !view.positions.empty()) {
        // Neighbours within 4 radii through a uniform hash grid of that cell size.
        const double cell = 4.0 * radius;
        std::unordered_map<long long, std::vector<std::size_t>> grid;
        const auto key = [&](const Vec3& x, int dx, int dy, int dz) {
            const long long ix = static_cast<long long>(std::floor(x.x() / cell)) + dx, iy = static_cast<long long>(std::floor(x.y() / cell)) + dy,
                            iz = static_cast<long long>(std::floor(x.z() / cell)) + dz;
            return (ix * 73856093LL) ^ (iy * 19349663LL) ^ (iz * 83492791LL);
        };
        for (std::size_t n = 0; n < view.positions.size(); ++n)
            grid[key(view.positions[n], 0, 0, 0)].push_back(n);
        for (std::size_t n = 0; n < view.positions.size(); ++n) {
            int neighbours = 0;
            for (int dx = -1; dx <= 1; ++dx)
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dz = -1; dz <= 1; ++dz) {
                        auto it = grid.find(key(view.positions[n], dx, dy, dz));
                        if (it == grid.end())
                            continue;
                        for (std::size_t m : it->second)
                            neighbours += m != n && (view.positions[m] - view.positions[n]).norm() <= cell;
                    }
            view.opacities[n] = 1.0 / std::sqrt(1.0 + neighbours);
        }
        view.notes.push_back("opacity 1 / sqrt(1 + n) with n the neighbours within " + number(cell) + " m: dense regions are drawn transparent");
    }
    if (direction) {
        std::size_t zero = 0;
        for (std::size_t n = 0; n < view.indices.size(); ++n) {
            Vec3 v = attributeVector(*direction, k, view.indices[n]);
            if (view.interpolated && !direction->constant())
                v = (1.0 - w) * v + w * attributeVector(*direction, k + 1, view.indices[n]);
            const double m = v.norm();
            zero += !(m > 0.0);
            view.directions.push_back(m > 0.0 ? Vec3(v / m) : Vec3::Zero());
        }
        if (zero > 0)
            view.notes.push_back(std::to_string(zero) + " particle(s) at rest have no direction");
    }
    if (e.trailFrames > 0) {
        const std::size_t first = k >= static_cast<std::size_t>(e.trailFrames) ? k - static_cast<std::size_t>(e.trailFrames) : 0;
        for (std::size_t n = 0; n < view.indices.size(); ++n) {
            std::vector<Vec3> trail;
            for (std::size_t f = first; f <= k; ++f)
                trail.push_back(p.position(f, view.indices[n]));
            if (view.interpolated)
                trail.push_back(view.positions[n]);
            view.trails.push_back(std::move(trail));
        }
        view.notes.push_back("trails: the recorded positions of the last " + std::to_string(k - first) + " frame(s), straight between them");
    }
    view.notes.push_back(p.simulated ? "simulated particles: their motion is the simulation's"
                                     : "visualization tracers following " + p.tracedField + ": their motion is the field's, they have no dynamics of their own");
    view.radii.shrink_to_fit();
    (void)radius;
    return view;
}

Result<ParticleInspection> inspectParticle(const ParticleDataset& p, std::size_t frame, std::size_t index)
{
    using R = Result<ParticleInspection>;
    if (Status s = p.validate(); !s)
        return R::failure(s.message());
    if (frame >= p.frames.size() || index >= p.frames[frame].count)
        return R::failure("no particle " + std::to_string(index) + " in frame " + std::to_string(frame));
    ParticleInspection in;
    in.index = index;
    in.time = p.frames[frame].time;
    in.position = p.position(frame, index);
    in.simulated = p.simulated;
    for (const ParticleAttribute& a : p.attributes) {
        AttributeReading r;
        r.id = a.quantity.id;
        r.name = a.quantity.name;
        r.unit = a.quantity.unit;
        r.labels = a.layout.labels;
        for (const ValueView& v : a.frames[a.constant() ? 0 : frame])
            r.values.push_back(v.real(index));
        if (!a.categories.empty())
            r.category = a.categories[static_cast<std::size_t>(r.values.front())];
        in.attributes.push_back(std::move(r));
    }
    return in;
}

std::optional<std::size_t> pickParticle(const ParticleView& view, const Vec3& origin, const Vec3& direction, double tolerance)
{
    const double length = direction.norm();
    if (!(length > 0.0))
        return std::nullopt;
    const Vec3 d = direction / length;
    std::optional<std::size_t> best;
    double bestAlong = std::numeric_limits<double>::infinity();
    for (std::size_t n = 0; n < view.positions.size(); ++n) {
        const Vec3 r = view.positions[n] - origin;
        const double along = r.dot(d);
        if (along < 0.0)
            continue;
        const double off = (r - along * d).norm();
        if (off <= tolerance + view.radii[n] && along < bestAlong) {
            bestAlong = along;
            best = view.indices[n];
        }
    }
    return best;
}

}  // namespace resonant::visualization
