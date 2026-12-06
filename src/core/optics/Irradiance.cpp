#include "optics/Irradiance.h"

#include <algorithm>
#include <cmath>

namespace resonant::optics {

using nlohmann::json;

void IrradianceMap::reset(int cellsX, int cellsY)
{
    nx = cellsX;
    ny = cellsY;
    const std::size_t n = std::size_t(std::max(nx, 0)) * std::max(ny, 0);
    power.assign(n, 0.0);
    powerSquared.assign(n, 0.0);
    hits.assign(n, 0);
    bandPower.assign(bands.size(), std::vector<double>(n, 0.0));
}

void IrradianceMap::add(const IrradianceMap& other)
{
    for (std::size_t c = 0; c < power.size() && c < other.power.size(); ++c) {
        power[c] += other.power[c];
        powerSquared[c] += other.powerSquared[c];
        hits[c] += other.hits[c];
    }
    for (std::size_t b = 0; b < bandPower.size() && b < other.bandPower.size(); ++b)
        for (std::size_t c = 0; c < bandPower[b].size(); ++c)
            bandPower[b][c] += other.bandPower[b][c];
}

double IrradianceMap::irradiance(std::size_t cell) const
{
    return cellArea[cell] > 0 ? power[cell] / cellArea[cell] : 0.0;
}

std::vector<double> IrradianceMap::irradiance() const
{
    std::vector<double> e(power.size());
    for (std::size_t c = 0; c < power.size(); ++c)
        e[c] = irradiance(c);
    return e;
}

double IrradianceMap::relativeError(std::size_t cell) const
{
    return power[cell] > 0 ? std::sqrt(powerSquared[cell]) / power[cell] : 1.0;
}

double IrradianceMap::total() const
{
    double t = 0;
    for (double p : power)
        t += p;
    return t;
}

double IrradianceMap::peak() const
{
    double m = 0;
    for (std::size_t c = 0; c < power.size(); ++c)
        m = std::max(m, irradiance(c));
    return m;
}

double IrradianceMap::mean() const
{
    double area = 0;
    for (double a : cellArea)
        area += a;
    return area > 0 ? total() / area : 0.0;
}

std::uint64_t IrradianceMap::rays() const
{
    std::uint64_t n = 0;
    for (auto h : hits)
        n += h;
    return n;
}

json IrradianceMap::summary() const
{
    // The sampling error of the brightest tenth of the cells: what the picture rests on.
    std::vector<std::size_t> lit;
    for (std::size_t c = 0; c < power.size(); ++c)
        if (power[c] > 0)
            lit.push_back(c);
    std::sort(lit.begin(), lit.end(), [&](std::size_t a, std::size_t b) { return irradiance(a) > irradiance(b); });
    double err = 0;
    const std::size_t top = std::max<std::size_t>(1, lit.size() / 10);
    for (std::size_t k = 0; k < std::min(top, lit.size()); ++k)
        err += relativeError(lit[k]);
    err = lit.empty() ? 1.0 : err / double(std::min(top, lit.size()));
    return {{"target", target},
            {"layout", layout},
            {"nx", nx},
            {"ny", ny},
            {"width", width},
            {"height", height},
            {"power", total()},
            {"peakIrradiance", peak()},
            {"meanIrradiance", mean()},
            {"rays", rays()},
            {"litCells", lit.size()},
            {"relativeErrorBrightestTenth", err}};
}

}  // namespace resonant::optics
