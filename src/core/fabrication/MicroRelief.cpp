#include "fabrication/MicroRelief.h"


#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

namespace resonant::fabrication {

namespace {

using json = nlohmann::json;

// Run lengths of `raised` (or not) along the rows and the columns; runs that touch the grid's
// edge are cut by it and not counted unless no other run exists.
void runLengths(const MicroRelief& r, const std::vector<bool>& raised, double& feature, double& gap)
{
    double f = std::numeric_limits<double>::infinity(), g = f, fEdge = f, gEdge = f;
    auto scan = [&](std::size_t count, std::size_t length, double pitch, auto value) {
        for (std::size_t line = 0; line < count; ++line) {
            std::size_t start = 0;
            for (std::size_t k = 1; k <= length; ++k) {
                if (k < length && value(line, k) == value(line, start))
                    continue;
                const double w = static_cast<double>(k - start) * pitch;
                const bool edge = start == 0 || k == length;
                double& target = value(line, start) ? (edge ? fEdge : f) : (edge ? gEdge : g);
                target = std::min(target, w);
                start = k;
            }
        }
    };
    scan(r.ny, r.nx, r.dx, [&](std::size_t j, std::size_t i) { return static_cast<bool>(raised[i + r.nx * j]); });
    scan(r.nx, r.ny, r.dy, [&](std::size_t i, std::size_t j) { return static_cast<bool>(raised[i + r.nx * j]); });
    if (!std::isfinite(f))
        f = fEdge;
    if (!std::isfinite(g))
        g = gEdge;
    feature = std::isfinite(f) ? f : 0.0;
    gap = std::isfinite(g) ? g : 0.0;
}

}  // namespace

Status validateRelief(const MicroRelief& r)
{
    if (r.nx < 2 || r.ny < 2)
        return Status::failure("a relief needs at least 2 × 2 samples");
    if (!(r.dx > 0.0) || !(r.dy > 0.0) || !std::isfinite(r.dx) || !std::isfinite(r.dy))
        return Status::failure("a relief's pitch must be positive");
    if (r.height.size() != r.nx * r.ny)
        return Status::failure("the relief holds " + std::to_string(r.height.size()) + " heights for " + std::to_string(r.nx * r.ny) +
                               " samples");
    for (double h : r.height)
        if (!std::isfinite(h))
            return Status::failure("the relief holds a height that is not finite");
    for (std::size_t k = 1; k < r.levels.size(); ++k)
        if (!(r.levels[k] > r.levels[k - 1]))
            return Status::failure("the relief's levels must ascend");
    return Status::success();
}

MicroRelief snapToLevels(const MicroRelief& relief, const std::vector<double>& levels, double* largestChange)
{
    MicroRelief out = relief;
    out.levels = levels;
    std::sort(out.levels.begin(), out.levels.end());
    double worst = 0.0;
    if (!out.levels.empty())
        for (double& h : out.height) {
            const auto it = std::lower_bound(out.levels.begin(), out.levels.end(), h);
            double best = it == out.levels.end() ? out.levels.back() : *it;
            if (it != out.levels.begin() && std::abs(*(it - 1) - h) < std::abs(best - h))
                best = *(it - 1);
            worst = std::max(worst, std::abs(best - h));
            h = best;
        }
    if (largestChange)
        *largestChange = worst;
    return out;
}

json ReliefInspection::toJson() const
{
    return {{"minHeight", minHeight},
            {"maxHeight", maxHeight},
            {"depth", depth},
            {"levels", levelCount},
            {"smallestFeature", smallestFeature},
            {"smallestGap", smallestGap},
            {"maxSlope", maxSlope},
            {"largestStep", largestStep},
            {"stepped", stepped},
            {"pitch", pitch},
            {"samplesPerFeature", samplesPerFeature},
            {"width", width},
            {"height", height},
            {"summary", summary}};
}

ReliefInspection inspectRelief(const MicroRelief& r)
{
    ReliefInspection in;
    if (!validateRelief(r))
        return in;
    const auto [lo, hi] = std::minmax_element(r.height.begin(), r.height.end());
    in.minHeight = *lo;
    in.maxHeight = *hi;
    in.depth = in.maxHeight - in.minHeight;
    in.levelCount = r.levels.size();
    in.pitch = std::max(r.dx, r.dy);
    in.width = static_cast<double>(r.nx) * r.dx;
    in.height = static_cast<double>(r.ny) * r.dy;
    double slope = 0.0, step = 0.0;
    for (std::size_t j = 0; j < r.ny; ++j)
        for (std::size_t i = 0; i < r.nx; ++i) {
            if (i + 1 < r.nx) {
                const double d = std::abs(r.at(i + 1, j) - r.at(i, j));
                step = std::max(step, d);
                slope = std::max(slope, d / r.dx);
            }
            if (j + 1 < r.ny) {
                const double d = std::abs(r.at(i, j + 1) - r.at(i, j));
                step = std::max(step, d);
                slope = std::max(slope, d / r.dy);
            }
        }
    in.maxSlope = std::atan(slope);
    in.largestStep = step;
    in.stepped = in.depth > 0.0 && (r.levels.size() >= 2 || step > 0.5 * in.depth);
    // Features and gaps: each level against the one below it for a levelled relief (the narrowest
    // run of any level), the relief split at its mid-depth for a continuous one.
    double feature = std::numeric_limits<double>::infinity(), gap = feature;
    std::vector<double> thresholds;
    if (r.levels.size() >= 2)
        for (std::size_t k = 1; k < r.levels.size(); ++k)
            thresholds.push_back(0.5 * (r.levels[k - 1] + r.levels[k]));
    else
        thresholds.push_back(in.minHeight + 0.5 * in.depth);
    if (in.depth > 0.0)
        for (double t : thresholds) {
            std::vector<bool> raised(r.height.size());
            for (std::size_t k = 0; k < r.height.size(); ++k)
                raised[k] = r.height[k] > t;
            double f = 0.0, g = 0.0;
            runLengths(r, raised, f, g);
            if (f > 0.0)
                feature = std::min(feature, f);
            if (g > 0.0)
                gap = std::min(gap, g);
        }
    in.smallestFeature = std::isfinite(feature) ? feature : 0.0;
    in.smallestGap = std::isfinite(gap) ? gap : 0.0;
    const double narrowest = in.smallestGap > 0.0 && in.smallestFeature > 0.0 ? std::min(in.smallestFeature, in.smallestGap)
                                                                              : std::max(in.smallestFeature, in.smallestGap);
    in.samplesPerFeature = narrowest > 0.0 ? narrowest / in.pitch : 0.0;
    char b[400];
    std::snprintf(b, sizeof b,
                  "%.3g × %.3g mm, depth %.4g µm, %s; smallest feature %.3g µm, smallest gap %.3g µm, steepest slope %.1f°, "
                  "sampled at %.3g µm (%.1f samples across the narrowest)",
                  in.width * 1e3, in.height * 1e3, in.depth * 1e6,
                  in.levelCount ? (std::to_string(in.levelCount) + " levels").c_str() : "continuous", in.smallestFeature * 1e6,
                  in.smallestGap * 1e6, in.maxSlope * 180.0 / 3.141592653589793, in.pitch * 1e6, in.samplesPerFeature);
    in.summary = b;
    return in;
}

}  // namespace resonant::fabrication
