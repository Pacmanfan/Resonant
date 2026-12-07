#include "optics/Fluence.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace resonant::optics {

using nlohmann::json;

namespace {

constexpr double kSpeedOfLight = 299792458.0;  // m/s
constexpr double kInf = std::numeric_limits<double>::infinity();

json arr(const Vec3& v)
{
    return json::array({v.x(), v.y(), v.z()});
}

Result<Vec3> readVec(const json& j, const char* key, const Vec3& fallback)
{
    if (!j.contains(key))
        return fallback;
    const json& a = j.at(key);
    if (!a.is_array() || a.size() != 3 || !a[0].is_number() || !a[1].is_number() || !a[2].is_number())
        return Result<Vec3>::failure(std::string("'") + key + "' must be [x, y, z]");
    return Vec3(a[0].get<double>(), a[1].get<double>(), a[2].get<double>());
}

// The power carried over [s0, s1] of a segment that starts with `power` and decays by exp(-alpha s).
double trackOver(double power, double alpha, double s0, double s1)
{
    if (alpha <= 0)
        return power * (s1 - s0);
    return power * (std::exp(-alpha * s0) - std::exp(-alpha * s1)) / alpha;
}

}  // namespace

json OpticalVolume::toJson() const
{
    return {{"id", id}, {"name", name}, {"center", arr(center)}, {"size", arr(size)}, {"cells", json::array({nx, ny, nz})}};
}

Result<OpticalVolume> OpticalVolume::fromJson(const json& j)
{
    using R = Result<OpticalVolume>;
    if (!j.is_object())
        return R::failure("a volume is {\"id\", \"center\", \"size\", \"cells\"}");
    OpticalVolume v;
    v.id = j.value("id", v.id);
    v.name = j.value("name", v.id);
    auto c = readVec(j, "center", v.center);
    if (!c)
        return R::failure("volume '" + v.id + "': " + c.message());
    v.center = c.value();
    auto s = readVec(j, "size", v.size);
    if (!s)
        return R::failure("volume '" + v.id + "': " + s.message());
    v.size = s.value();
    if (!(v.size.x() > 0 && v.size.y() > 0 && v.size.z() > 0) || !v.size.allFinite())
        return R::failure("volume '" + v.id + "': every side of 'size' must be positive");
    if (j.contains("cells")) {
        const json& n = j.at("cells");
        if (n.is_number_integer()) {
            v.nx = v.ny = v.nz = n.get<int>();
        } else if (n.is_array() && n.size() == 3 && n[0].is_number_integer() && n[1].is_number_integer() && n[2].is_number_integer()) {
            v.nx = n[0].get<int>();
            v.ny = n[1].get<int>();
            v.nz = n[2].get<int>();
        } else {
            return R::failure("volume '" + v.id + "': 'cells' is n or [nx, ny, nz]");
        }
    }
    // Every block of a trace holds its own copy (24 bytes a voxel), so the grid is bounded.
    if (v.nx < 1 || v.ny < 1 || v.nz < 1 || double(v.nx) * v.ny * v.nz > 2.5e6)
        return R::failure("volume '" + v.id + "': 1 to 2.5 million voxels");
    return v;
}

json OpticalProbe::toJson() const
{
    return {{"id", id}, {"position", arr(position)}, {"radius", radius}};
}

Result<OpticalProbe> OpticalProbe::fromJson(const json& j)
{
    using R = Result<OpticalProbe>;
    if (!j.is_object())
        return R::failure("a probe is {\"id\", \"position\": [x, y, z], \"radius\"}");
    OpticalProbe p;
    p.id = j.value("id", p.id);
    auto pos = readVec(j, "position", p.position);
    if (!pos)
        return R::failure("probe '" + p.id + "': " + pos.message());
    p.position = pos.value();
    p.radius = j.value("radius", p.radius);
    if (!(p.radius > 0) || !std::isfinite(p.radius))
        return R::failure("probe '" + p.id + "': the radius must be positive");
    return p;
}

void FluenceGrid::reset(const OpticalVolume& v)
{
    volume = v.id;
    nx = v.nx;
    ny = v.ny;
    nz = v.nz;
    lower = v.lower();
    cell = v.cellSize();
    const std::size_t n = std::size_t(nx) * ny * nz;
    track.assign(n, 0.0);
    trackSquared.assign(n, 0.0);
    energy.assign(n, 0.0);
}

void FluenceGrid::add(const FluenceGrid& o)
{
    for (std::size_t c = 0; c < track.size() && c < o.track.size(); ++c) {
        track[c] += o.track[c];
        trackSquared[c] += o.trackSquared[c];
        energy[c] += o.energy[c];
    }
}

Vec3 FluenceGrid::cellCentre(int i, int j, int k) const
{
    return lower + Vec3((i + 0.5) * cell.x(), (j + 0.5) * cell.y(), (k + 0.5) * cell.z());
}

double FluenceGrid::fluenceRate(std::size_t c) const
{
    return track[c] / cellVolume();
}

double FluenceGrid::energyDensity(std::size_t c) const
{
    return energy[c] / cellVolume();
}

double FluenceGrid::relativeError(std::size_t c) const
{
    return track[c] > 0 ? std::sqrt(trackSquared[c]) / track[c] : 1.0;
}

double FluenceGrid::totalEnergy() const
{
    double e = 0;
    for (double v : energy)
        e += v;
    return e;
}

long FluenceGrid::peak(const Vec3& near, double radius) const
{
    long best = -1;
    double value = 0;
    for (int k = 0; k < nz; ++k)
        for (int j = 0; j < ny; ++j)
            for (int i = 0; i < nx; ++i) {
                if (radius > 0 && (cellCentre(i, j, k) - near).norm() > radius)
                    continue;
                const std::size_t c = index(i, j, k);
                if (energy[c] > value) {
                    value = energy[c];
                    best = long(c);
                }
            }
    return best;
}

Raster FluenceGrid::slice(char axis, int at, bool energyDensity) const
{
    auto value = [&](int i, int j, int k) {
        const std::size_t c = index(i, j, k);
        return energyDensity ? this->energyDensity(c) : fluenceRate(c);
    };
    if (axis == 'x') {
        Raster r(ny, nz);
        at = std::clamp(at, 0, nx - 1);
        for (int k = 0; k < nz; ++k)
            for (int j = 0; j < ny; ++j)
                r.at(j, k) = value(at, j, k);
        return r;
    }
    if (axis == 'y') {
        Raster r(nx, nz);
        at = std::clamp(at, 0, ny - 1);
        for (int k = 0; k < nz; ++k)
            for (int i = 0; i < nx; ++i)
                r.at(i, k) = value(i, at, k);
        return r;
    }
    Raster r(nx, ny);
    at = std::clamp(at, 0, nz - 1);
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i)
            r.at(i, j) = value(i, j, at);
    return r;
}

Raster FluenceGrid::projection(char axis, bool energyDensity) const
{
    const int n = axis == 'x' ? nx : axis == 'y' ? ny : nz;
    Raster out;
    for (int s = 0; s < n; ++s) {
        const Raster r = slice(axis, s, energyDensity);
        if (s == 0) {
            out = r;
            continue;
        }
        for (std::size_t c = 0; c < r.v.size(); ++c)
            out.v[c] = std::max(out.v[c], r.v[c]);
    }
    return out;
}

std::vector<double> FluenceGrid::profile(char axis, bool energyDensity) const
{
    const int n = axis == 'x' ? nx : axis == 'y' ? ny : nz;
    std::vector<double> p(std::size_t(std::max(n, 0)), 0.0);
    for (int s = 0; s < n; ++s) {
        const Raster r = slice(axis, s, energyDensity);
        double sum = 0;
        for (double v : r.v)
            sum += v;
        p[std::size_t(s)] = r.v.empty() ? 0.0 : sum / double(r.v.size());
    }
    return p;
}

json FluenceGrid::summary() const
{
    json j = {{"volume", volume},
              {"cells", json::array({nx, ny, nz})},
              {"lower", arr(lower)},
              {"cellSize", arr(cell)},
              {"totalEnergy", totalEnergy()},
              {"quantities", "fluence rate (W/m^2) and energy density (J/m^3) of incoherent light, time-averaged; "
                             "not irradiance on a surface, and not a three-dimensional image"}};
    const long p = peak();
    if (p >= 0) {
        const std::size_t c = std::size_t(p);
        const int i = int(c % std::size_t(nx)), jj = int((c / std::size_t(nx)) % std::size_t(ny)), k = int(c / (std::size_t(nx) * ny));
        j["peak"] = {{"position", arr(cellCentre(i, jj, k))},
                     {"energyDensity", energyDensity(c)},
                     {"fluenceRate", fluenceRate(c)},
                     {"relativeError", relativeError(c)}};
    }
    return j;
}

json ProbeResult::toJson() const
{
    return {{"id", id}, {"position", arr(position)}, {"radius", radius}, {"power", power}, {"branches", branches}};
}

void accumulateSegment(FluenceGrid& g, const Vec3& o, const Vec3& d, double length, double power, double n, double alpha)
{
    if (g.track.empty() || !(power > 0))
        return;
    const Vec3 lo = g.lower, hi = g.lower + Vec3(g.cell.x() * g.nx, g.cell.y() * g.ny, g.cell.z() * g.nz);
    // The part of the segment inside the box (slabs).
    double t0 = 0, t1 = length;
    for (int a = 0; a < 3; ++a) {
        if (std::abs(d[a]) < 1e-15) {
            if (o[a] < lo[a] || o[a] > hi[a])
                return;
            continue;
        }
        double ta = (lo[a] - o[a]) / d[a], tb = (hi[a] - o[a]) / d[a];
        if (ta > tb)
            std::swap(ta, tb);
        t0 = std::max(t0, ta);
        t1 = std::min(t1, tb);
    }
    if (!(t1 > t0) || !std::isfinite(t1))
        return;
    // Walk the voxels (Amanatides and Woo).
    const int nn[3] = {g.nx, g.ny, g.nz};
    int idx[3], step[3];
    double tMax[3], tDelta[3];
    const Vec3 p = o + (0.5 * (t0 + std::min(t1, t0 + 1e-12))) * d;
    for (int a = 0; a < 3; ++a) {
        idx[a] = std::clamp(int(std::floor((p[a] - lo[a]) / g.cell[a])), 0, nn[a] - 1);
        if (d[a] > 0) {
            step[a] = 1;
            tMax[a] = (lo[a] + (idx[a] + 1) * g.cell[a] - o[a]) / d[a];
            tDelta[a] = g.cell[a] / d[a];
        } else if (d[a] < 0) {
            step[a] = -1;
            tMax[a] = (lo[a] + idx[a] * g.cell[a] - o[a]) / d[a];
            tDelta[a] = -g.cell[a] / d[a];
        } else {
            step[a] = 0;
            tMax[a] = kInf;
            tDelta[a] = kInf;
        }
    }
    const double perEnergy = n / kSpeedOfLight;
    double t = t0;
    for (int guard = 0; guard < g.nx + g.ny + g.nz + 8 && t < t1; ++guard) {
        const int a = tMax[0] <= tMax[1] ? (tMax[0] <= tMax[2] ? 0 : 2) : (tMax[1] <= tMax[2] ? 1 : 2);
        const double tNext = std::min(tMax[a], t1);
        if (tNext > t) {
            const std::size_t c = g.index(idx[0], idx[1], idx[2]);
            const double piece = trackOver(power, alpha, t, tNext);
            g.track[c] += piece;
            g.trackSquared[c] += piece * piece;
            g.energy[c] += piece * perEnergy;
        }
        t = tNext;
        if (t >= t1)
            break;
        idx[a] += step[a];
        if (idx[a] < 0 || idx[a] >= nn[a])
            break;
        tMax[a] += tDelta[a];
    }
}

double probeApproach(const OpticalProbe& probe, const Vec3& o, const Vec3& d, double length)
{
    double s = (probe.position - o).dot(d);
    s = std::max(0.0, std::isfinite(length) ? std::min(s, length) : s);
    return (o + s * d - probe.position).norm() <= probe.radius ? s : -1.0;
}

}  // namespace resonant::optics
