#include "optics/IrradianceQuality.h"

#include <algorithm>
#include <cmath>

namespace resonant::optics {

using nlohmann::json;

json IrradianceQuality::toJson() const
{
    json r = json::array();
    for (const RegionError& e : regions)
        r.push_back({{"name", e.name},
                     {"cells", e.cells},
                     {"meanTarget", e.meanTarget},
                     {"meanResult", e.meanResult},
                     {"meanAbsoluteError", e.meanAbsoluteError},
                     {"bias", e.bias}});
    return {{"edgeSharpness", edgeSharpness}, {"edgeWidth", edgeWidth}, {"coverage", coverage}, {"uniformity", uniformity},
            {"shift", {shiftX, shiftY}},      {"spread", {spreadX, spreadY}}, {"litCells", litCells}, {"edgeCells", edgeCells},
            {"regions", r}};
}

namespace {

double gradient(const Raster& r, int i, int j)
{
    const int i0 = std::max(0, i - 1), i1 = std::min(r.nx - 1, i + 1);
    const int j0 = std::max(0, j - 1), j1 = std::min(r.ny - 1, j + 1);
    const double gx = i1 > i0 ? (r.at(i1, j) - r.at(i0, j)) / (i1 - i0) : 0.0;
    const double gy = j1 > j0 ? (r.at(i, j1) - r.at(i, j0)) / (j1 - j0) : 0.0;
    return std::hypot(gx, gy);
}

struct Moments {
    double cx = 0, cy = 0, sx = 0, sy = 0;
};

Moments moments(const Raster& r)
{
    Moments m;
    double s = 0;
    for (int j = 0; j < r.ny; ++j)
        for (int i = 0; i < r.nx; ++i) {
            const double w = std::max(0.0, r.at(i, j));
            s += w;
            m.cx += w * (i + 0.5);
            m.cy += w * (j + 0.5);
        }
    if (!(s > 0))
        return m;
    m.cx /= s;
    m.cy /= s;
    for (int j = 0; j < r.ny; ++j)
        for (int i = 0; i < r.nx; ++i) {
            const double w = std::max(0.0, r.at(i, j));
            m.sx += w * (i + 0.5 - m.cx) * (i + 0.5 - m.cx);
            m.sy += w * (j + 0.5 - m.cy) * (j + 0.5 - m.cy);
        }
    m.sx = std::sqrt(m.sx / s);
    m.sy = std::sqrt(m.sy / s);
    return m;
}

}  // namespace

IrradianceQuality assessIrradiance(const Raster& result, const Raster& target, const std::vector<unsigned char>& maskIn)
{
    IrradianceQuality q;
    const std::size_t n = target.v.size();
    if (n == 0 || result.v.size() != n)
        return q;
    double sumT = 0, sumR = 0, peak = 0;
    for (std::size_t k = 0; k < n; ++k) {
        sumT += target.v[k];
        sumR += result.v[k];
        peak = std::max(peak, target.v[k]);
    }
    if (!(sumT > 0) || !(peak > 0))
        return q;
    Raster r = result;
    const double scale = sumR > 0 ? sumT / sumR : 0.0;
    for (double& v : r.v)
        v *= scale;
    std::vector<unsigned char> mask = maskIn;
    if (mask.size() != n) {
        mask.assign(n, 0);
        for (std::size_t k = 0; k < n; ++k)
            mask[k] = target.v[k] >= 0.5 * peak ? 1 : 0;
    }
    auto lit = [&](int i, int j) { return mask[std::size_t(j) * std::size_t(target.nx) + std::size_t(i)] != 0; };

    // Edges.
    double gradR = 0, gradT = 0, litR = 0, darkR = 0;
    int litCount = 0, darkCount = 0;
    for (int j = 0; j < target.ny; ++j)
        for (int i = 0; i < target.nx; ++i) {
            const bool l = lit(i, j);
            (l ? litR : darkR) += r.at(i, j);
            ++(l ? litCount : darkCount);
            bool edge = false;
            for (const auto [di, dj] : {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
                const int a = i + di, b = j + dj;
                if (a >= 0 && b >= 0 && a < target.nx && b < target.ny && lit(a, b) != l)
                    edge = true;
            }
            if (!edge)
                continue;
            ++q.edgeCells;
            gradR += gradient(r, i, j);
            gradT += gradient(target, i, j);
        }
    q.litCells = litCount;
    if (q.edgeCells > 0 && gradT > 0)
        q.edgeSharpness = gradR / gradT;
    if (q.edgeCells > 0 && gradR > 0 && litCount > 0 && darkCount > 0)
        q.edgeWidth = 0.8 * (litR / litCount - darkR / darkCount) / (gradR / q.edgeCells);

    // Coverage and uniformity over the lit cells.
    int covered = 0;
    double sumRatio = 0, sumRatio2 = 0;
    int ratios = 0;
    for (std::size_t k = 0; k < n; ++k) {
        if (!mask[k])
            continue;
        covered += r.v[k] >= 0.5 * target.v[k] ? 1 : 0;
        if (target.v[k] > 0) {
            const double ratio = r.v[k] / target.v[k];
            sumRatio += ratio;
            sumRatio2 += ratio * ratio;
            ++ratios;
        }
    }
    if (litCount > 0)
        q.coverage = double(covered) / litCount;
    if (ratios > 0 && sumRatio > 0) {
        const double mean = sumRatio / ratios;
        const double sd = std::sqrt(std::max(0.0, sumRatio2 / ratios - mean * mean));
        q.uniformity = std::max(0.0, 1.0 - sd / mean);
    }

    // Placement and size.
    const Moments mr = moments(r), mt = moments(target);
    q.shiftX = mr.cx - mt.cx;
    q.shiftY = mr.cy - mt.cy;
    q.spreadX = mt.sx > 0 ? mr.sx / mt.sx : 1.0;
    q.spreadY = mt.sy > 0 ? mr.sy / mt.sy : 1.0;

    // The grey levels' regions.
    RegionError regions[3] = {{"dark"}, {"middle"}, {"bright"}};
    for (std::size_t k = 0; k < n; ++k) {
        const double t = target.v[k] / peak;
        RegionError& e = regions[t < 1.0 / 3.0 ? 0 : t < 2.0 / 3.0 ? 1 : 2];
        ++e.cells;
        e.meanTarget += t;
        e.meanResult += r.v[k] / peak;
        e.meanAbsoluteError += std::abs(r.v[k] - target.v[k]) / peak;
    }
    for (RegionError& e : regions) {
        if (e.cells == 0)
            continue;
        e.meanTarget /= e.cells;
        e.meanResult /= e.cells;
        e.meanAbsoluteError /= e.cells;
        e.bias = e.meanResult - e.meanTarget;
        q.regions.push_back(e);
    }
    return q;
}

}  // namespace resonant::optics
