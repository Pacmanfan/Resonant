#include "multiscale/Resolution.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <map>

namespace resonant::multiscale {

using nlohmann::json;

json ResolutionReport::toJson() const
{
    json ps = json::array(), is = json::array();
    for (const auto& p : phases)
        ps.push_back({{"phase", p.phase},
                      {"fraction", p.fraction},
                      {"present", p.present},
                      {"thickness", p.thickness},
                      {"thicknessVoxels", p.thicknessVoxels},
                      {"smallestThickness", p.smallestThickness},
                      {"underResolved", p.underResolved},
                      {"resolved", p.resolved}});
    for (const auto& i : interfaces)
        is.push_back({{"between", {i.a, i.b}}, {"area", i.area}});
    return {{"voxels", voxels},
            {"resolvedDimensions", size},
            {"meshResolution", voxel},
            {"requiredVoxels", requiredVoxels},
            {"phases", ps},
            {"interfaces", is},
            {"minimumFeature", minimumFeature},
            {"resolved", resolved},
            {"limitations", limitations}};
}

bool resolves(double featureSize, double voxelEdge, int requiredVoxels)
{
    return voxelEdge > 0.0 && featureSize >= requiredVoxels * voxelEdge * (1.0 - 1e-12);
}

ResolutionReport resolutionOf(const VoxelRve& rve, int requiredVoxels)
{
    ResolutionReport out;
    out.voxels = rve.n;
    out.size = rve.size;
    out.requiredVoxels = std::max(1, requiredVoxels);
    for (int a = 0; a < 3; ++a)
        out.voxel[static_cast<size_t>(a)] = rve.voxel(a);
    const int n[3] = {rve.n[0], rve.n[1], rve.n[2]};
    const size_t count = rve.count();
    const double smallestEdge = std::min({out.voxel[0], out.voxel[1], out.voxel[2]});
    // The chord through each voxel along each axis, in metres; infinity when it runs through the whole cell.
    const double unbounded = std::numeric_limits<double>::infinity();
    std::vector<double> local(count, unbounded);
    auto index = [&](int i, int j, int k) { return rve.index(i, j, k); };
    for (int axis = 0; axis < 3; ++axis) {
        const int a1 = (axis + 1) % 3, a2 = (axis + 2) % 3;
        const double h = out.voxel[static_cast<size_t>(axis)];
        for (int p = 0; p < n[a1]; ++p)
            for (int q = 0; q < n[a2]; ++q) {
                auto at = [&](int s) {
                    int c[3];
                    c[axis] = s;
                    c[a1] = p;
                    c[a2] = q;
                    return index(c[0], c[1], c[2]);
                };
                const int len = n[axis];
                // The runs of equal phase along the row; with a periodic cell the row is a ring.
                bool uniform = true;
                for (int s = 1; s < len; ++s)
                    uniform = uniform && rve.phase[at(s)] == rve.phase[at(0)];
                if (uniform)
                    continue;  // the phase runs through the whole cell here: no chord ends
                int start = 0;
                if (rve.periodic)
                    while (rve.phase[at(start)] == rve.phase[at((start + len - 1) % len)])
                        ++start;  // begin at a phase change, so that a run across the cell's face is one run
                int s = 0;
                while (s < len) {
                    const int first = (start + s) % len;
                    int run = 1;
                    while (s + run < len && rve.phase[at((start + s + run) % len)] == rve.phase[at(first)])
                        ++run;
                    for (int t = 0; t < run; ++t) {
                        double& v = local[at((start + s + t) % len)];
                        v = std::min(v, run * h);
                    }
                    s += run;
                }
            }
    }
    out.phases.resize(rve.phases.size());
    std::vector<double> sum(rve.phases.size(), 0.0), least(rve.phases.size(), unbounded);
    std::vector<size_t> voxels(rve.phases.size(), 0), bounded(rve.phases.size(), 0), thin(rve.phases.size(), 0);
    for (size_t v = 0; v < count; ++v) {
        const size_t p = rve.phase[v];
        if (p >= rve.phases.size())
            continue;
        ++voxels[p];
        if (std::isfinite(local[v])) {
            ++bounded[p];
            sum[p] += local[v];
            least[p] = std::min(least[p], local[v]);
            if (local[v] < out.requiredVoxels * smallestEdge * (1.0 - 1e-12))
                ++thin[p];
        }
    }
    out.resolved = true;
    out.minimumFeature = unbounded;
    for (size_t p = 0; p < rve.phases.size(); ++p) {
        PhaseResolution& r = out.phases[p];
        r.phase = rve.phases[p];
        r.fraction = count ? static_cast<double>(voxels[p]) / static_cast<double>(count) : 0.0;
        r.present = voxels[p] > 0;
        if (!r.present)
            continue;
        if (bounded[p] == 0) {
            // The phase fills the cell: nothing bounds it.
            r.thickness = r.smallestThickness = std::min({rve.size[0], rve.size[1], rve.size[2]});
            r.thicknessVoxels = r.thickness / smallestEdge;
            r.resolved = true;
        } else {
            r.thickness = sum[p] / static_cast<double>(bounded[p]);
            r.thicknessVoxels = r.thickness / smallestEdge;
            r.smallestThickness = least[p];
            r.underResolved = static_cast<double>(thin[p]) / static_cast<double>(voxels[p]);
            r.resolved = r.thicknessVoxels >= out.requiredVoxels * (1.0 - 1e-12);
        }
        out.minimumFeature = std::min(out.minimumFeature, r.thickness);
        if (!r.resolved) {
            out.resolved = false;
            char text[200];
            std::snprintf(text, sizeof text, "the phase '%s' is %.2f voxels thick on average, below the %d required: it is not resolved, and fields inside it are not meaningful",
                          r.phase.c_str(), r.thicknessVoxels, out.requiredVoxels);
            out.limitations.push_back(text);
        }
    }
    if (!std::isfinite(out.minimumFeature))
        out.minimumFeature = 0.0;
    // The interfaces: voxel faces between different phases.
    std::map<std::pair<size_t, size_t>, double> area;
    for (int k = 0; k < n[2]; ++k)
        for (int j = 0; j < n[1]; ++j)
            for (int i = 0; i < n[0]; ++i)
                for (int axis = 0; axis < 3; ++axis) {
                    int c[3] = {i, j, k};
                    if (c[axis] + 1 >= n[axis] && !rve.periodic)
                        continue;
                    c[axis] = (c[axis] + 1) % n[axis];
                    const size_t a = rve.phase[index(i, j, k)], b = rve.phase[index(c[0], c[1], c[2])];
                    if (a == b)
                        continue;
                    const double face = out.voxel[static_cast<size_t>((axis + 1) % 3)] * out.voxel[static_cast<size_t>((axis + 2) % 3)];
                    area[{std::min(a, b), std::max(a, b)}] += face;
                }
    for (const auto& [pair, value] : area)
        if (pair.first < rve.phases.size() && pair.second < rve.phases.size())
            out.interfaces.push_back({rve.phases[pair.first], rve.phases[pair.second], value});
    out.limitations.push_back("a voxel model: curved surfaces are staircases, so interface areas are overestimated (by up to one half) and thin members are stiffer than they are");
    out.limitations.push_back("fields are piecewise trilinear: a peak at a re-entrant corner or at a contact point does not converge with the voxel size");
    out.limitations.push_back("nothing below the voxel edge is represented: roughness, interphases and defects enter only through the phases' own properties");
    return out;
}

}  // namespace resonant::multiscale
