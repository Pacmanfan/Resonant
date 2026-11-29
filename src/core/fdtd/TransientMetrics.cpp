#include "fdtd/TransientMetrics.h"

#include <algorithm>
#include <cmath>

namespace resonant::fdtd {

namespace {

struct Grid {
    const FdtdPlan& plan;
    Vec3 e[3];   // unit vectors of the grid axes
    int n[3];
    double dx;

    explicit Grid(const FdtdPlan& p) : plan(p), n{p.nx, p.ny, p.nz}, dx(p.dx)
    {
        const Vec3 axes[3] = {p.frame.axisU, p.frame.axisV, p.frame.axisW};
        for (int a = 0; a < 3; ++a)
            e[a] = axes[a].norm() > 0.0 ? axes[a].normalized() : Vec3::Zero().eval();
    }
    size_t index(int i, int j, int k) const
    {
        return static_cast<size_t>(i) + static_cast<size_t>(n[0]) * (static_cast<size_t>(j) + static_cast<size_t>(n[1]) * static_cast<size_t>(k));
    }
    Vec3 point(int i, int j, int k) const { return plan.frame.origin + dx * (i * e[0] + j * e[1] + k * e[2]); }
    // The cell whose centre is nearest to a world point, clamped to the region.
    std::array<int, 3> cellOf(const Vec3& world) const
    {
        std::array<int, 3> c{0, 0, 0};
        for (int a = 0; a < 3; ++a)
            c[static_cast<size_t>(a)] = std::clamp(static_cast<int>(std::lround((world - plan.frame.origin).dot(e[a]) / dx)), 0, n[a] - 1);
        return c;
    }
};

}  // namespace

TransientMetrics transientMetrics(const FdtdResult& result, const MetricsRequest& request)
{
    TransientMetrics m;
    const RunOutput& out = result.output;
    const Grid g(result.plan);
    const size_t cells = static_cast<size_t>(g.n[0]) * static_cast<size_t>(g.n[1]) * static_cast<size_t>(g.n[2]);
    if (out.peakMap.size() != cells || out.exposure.size() != cells) {
        m.problem = "the run recorded no field statistics: switch them on in the solver settings and run again";
        return m;
    }
    if (!(request.targetRadius > 0.0)) {
        m.problem = "the target region needs a radius";
        return m;
    }
    const double rho = result.medium.density, c = result.medium.soundSpeed;

    // --- the peak among the ranked cells, and the target region -----------------
    const double exclusion2 = request.sourceExclusion * request.sourceExclusion;
    const double radius2 = request.targetRadius * request.targetRadius;
    std::array<int, 3> peakCell{0, 0, 0};
    double targetPeakSum = 0.0, targetExposureSum = 0.0;
    for (int k = 0; k < g.n[2]; ++k)
        for (int j = 0; j < g.n[1]; ++j)
            for (int i = 0; i < g.n[0]; ++i) {
                const size_t cell = g.index(i, j, k);
                const Vec3 x = g.point(i, j, k);
                if ((x - request.target).squaredNorm() <= radius2) {
                    ++m.targetCells;
                    m.targetPeak = std::max(m.targetPeak, static_cast<double>(out.peakMap[cell]));
                    targetPeakSum += out.peakMap[cell];
                    targetExposureSum += out.exposure[cell];
                }
                if (out.peakMap[cell] <= m.peak)
                    continue;
                bool ranked = !request.observationHalfSpace || (x - request.observationOrigin).dot(request.observationNormal) >= 0.0;
                for (const Vec3& s : request.sources)
                    ranked = ranked && (x - s).squaredNorm() > exclusion2;
                if (ranked) {
                    m.peak = out.peakMap[cell];
                    peakCell = {i, j, k};
                }
            }
    if (m.targetCells == 0) {
        m.problem = "the target region contains no cell of the simulated region";
        return m;
    }
    m.peakPoint = g.point(peakCell[0], peakCell[1], peakCell[2]);
    m.peakToTarget = (m.peakPoint - request.target).norm();
    m.targetMeanPeak = targetPeakSum / static_cast<double>(m.targetCells);
    m.targetMeanExposure = targetExposureSum / static_cast<double>(m.targetCells);
    m.targetFluence = rho > 0.0 && c > 0.0 ? m.targetMeanExposure / (rho * c) : 0.0;

    // --- width of the spot through the peak ----------------------------------------
    const double half = 0.5 * m.peak;
    for (int a = 0; a < 3; ++a) {
        if (g.n[a] < 3)
            continue;
        const auto value = [&](int s) {
            std::array<int, 3> q = peakCell;
            q[static_cast<size_t>(a)] = s;
            return static_cast<double>(out.peakMap[g.index(q[0], q[1], q[2])]);
        };
        // Walk outwards to the first cell below half the peak; interpolate the crossing.
        const auto crossing = [&](int direction) -> double {
            double previous = m.peak;
            for (int s = peakCell[static_cast<size_t>(a)] + direction; s >= 0 && s < g.n[a]; s += direction) {
                const double v = value(s);
                if (v < half)
                    return (std::abs(s - peakCell[static_cast<size_t>(a)]) - 1 + (previous - half) / (previous - v)) * g.dx;
                previous = v;
            }
            return -1.0;
        };
        const double lower = crossing(-1), upper = crossing(+1);
        if (lower >= 0.0 && upper >= 0.0)
            m.focalWidth[static_cast<size_t>(a)] = lower + upper;
    }

    // --- the plane through the target, normal to the source-target line ----------------
    Vec3 line = Vec3::Zero();
    if (!request.sources.empty())
        line = request.target - request.sources.front();
    int axis = 0;
    for (int a = 1; a < 3; ++a)
        if (g.n[a] > 1 && std::abs(line.dot(g.e[a])) > std::abs(line.dot(g.e[axis])))
            axis = a;
    m.planeAxis = axis;
    const int a1 = (axis + 1) % 3, a2 = (axis + 2) % 3;
    const double area = g.n[2] > 1 ? g.dx * g.dx : g.dx;  // per cell: m^2 (3D) or m per metre of depth (2D)
    const auto planeCell = [&](int s, int p, int q) {
        std::array<int, 3> cell{0, 0, 0};
        cell[static_cast<size_t>(axis)] = s;
        cell[static_cast<size_t>(a1)] = p;
        cell[static_cast<size_t>(a2)] = q;
        return cell;
    };
    {
        const std::array<int, 3> t = g.cellOf(request.target);
        double inside = 0.0;
        size_t insideCells = 0, planeCells = 0;
        for (int q = 0; q < g.n[a2]; ++q)
            for (int p = 0; p < g.n[a1]; ++p) {
                const std::array<int, 3> cell = planeCell(t[static_cast<size_t>(axis)], p, q);
                const double e = out.exposure[g.index(cell[0], cell[1], cell[2])];
                m.planeExposure += e * area;
                ++planeCells;
                const double d1 = (p - t[static_cast<size_t>(a1)]) * g.dx, d2 = (q - t[static_cast<size_t>(a2)]) * g.dx;
                if (d1 * d1 + d2 * d2 <= radius2) {
                    inside += e * area;
                    ++insideCells;
                }
            }
        m.concentration = m.planeExposure > 0.0 ? inside / m.planeExposure : 0.0;
        m.targetAreaShare = planeCells ? static_cast<double>(insideCells) / static_cast<double>(planeCells) : 0.0;
        m.planeEnergy = rho > 0.0 && c > 0.0 ? m.planeExposure / (rho * c) : 0.0;
    }

    // --- sidelobes around the peak, ring averages in the plane through it ----------------
    if (g.n[a1] > 2 && g.n[a2] > 2) {
        const int reach = std::max({peakCell[static_cast<size_t>(a1)], g.n[a1] - 1 - peakCell[static_cast<size_t>(a1)],
                                    peakCell[static_cast<size_t>(a2)], g.n[a2] - 1 - peakCell[static_cast<size_t>(a2)]});
        std::vector<double> sum(static_cast<size_t>(reach) + 2, 0.0);
        std::vector<size_t> count(sum.size(), 0);
        for (int q = 0; q < g.n[a2]; ++q)
            for (int p = 0; p < g.n[a1]; ++p) {
                const double r = std::hypot(p - peakCell[static_cast<size_t>(a1)], q - peakCell[static_cast<size_t>(a2)]);
                const size_t ring = static_cast<size_t>(std::lround(r));
                if (ring >= sum.size())
                    continue;
                const std::array<int, 3> cell = planeCell(peakCell[static_cast<size_t>(axis)], p, q);
                sum[ring] += out.peakMap[g.index(cell[0], cell[1], cell[2])];
                ++count[ring];
            }
        // Only complete rings (those that fit in the plane) are ranked.
        const int complete = std::min({peakCell[static_cast<size_t>(a1)], g.n[a1] - 1 - peakCell[static_cast<size_t>(a1)],
                                       peakCell[static_cast<size_t>(a2)], g.n[a2] - 1 - peakCell[static_cast<size_t>(a2)]});
        std::vector<double> profile;
        for (int r = 0; r <= complete; ++r)
            profile.push_back(count[static_cast<size_t>(r)] ? sum[static_cast<size_t>(r)] / static_cast<double>(count[static_cast<size_t>(r)]) : 0.0);
        size_t minimum = 0;
        for (size_t r = 1; r + 1 < profile.size(); ++r)
            if (profile[r] < profile[r - 1] && profile[r] <= profile[r + 1]) {
                minimum = r;
                break;
            }
        if (minimum > 0 && profile.front() > 0.0) {
            // A sidelobe is a maximum of its own: higher than both neighbours (the plane's edge is not one).
            size_t best = 0;
            for (size_t r = minimum + 1; r + 1 < profile.size(); ++r)
                if (profile[r] > profile[r - 1] && profile[r] >= profile[r + 1] && (best == 0 || profile[r] > profile[best]))
                    best = r;
            if (best > minimum) {
                m.hasSidelobe = true;
                m.sidelobeLevel = 20.0 * std::log10(profile[best] / profile.front());
                m.sidelobeRadius = static_cast<double>(best) * g.dx;
            }
        }
    }

    // --- energy ---------------------------------------------------------------------
    size_t top = 0;
    for (size_t s = 0; s < out.energy.size(); ++s)
        if (out.energy[s] > out.energy[top])
            top = s;
    if (!out.energy.empty()) {
        m.energyPeak = out.energy[top];
        m.energyFinal = out.energy.back();
        m.energyFinalFraction = m.energyPeak > 0.0 ? m.energyFinal / m.energyPeak : 0.0;
        m.sourceEnd = request.sourceEnd > 0.0 ? request.sourceEnd : request.sourceDelay + result.settings.waveform.length();
        if (std::isfinite(m.sourceEnd)) {
            m.energyGrowthEvaluated = true;
            double lowest = -1.0;
            for (size_t s = 0; s < out.energy.size(); ++s) {
                if (out.energyTimes[s] < m.sourceEnd)
                    continue;
                lowest = lowest < 0.0 ? out.energy[s] : std::min(lowest, out.energy[s]);
                m.energyGrowth = std::max(m.energyGrowth, m.energyPeak > 0.0 ? (out.energy[s] - lowest) / m.energyPeak : 0.0);
            }
        }
    }
    m.valid = true;
    return m;
}

nlohmann::json toJson(const TransientMetrics& m)
{
    if (!m.valid)
        return {{"valid", false}, {"problem", m.problem}};
    nlohmann::json j = {{"valid", true},
                        {"peakPa", m.peak},
                        {"peakPointM", {m.peakPoint.x(), m.peakPoint.y(), m.peakPoint.z()}},
                        {"peakToTargetM", m.peakToTarget},
                        {"targetCells", m.targetCells},
                        {"targetPeakPa", m.targetPeak},
                        {"targetMeanPeakPa", m.targetMeanPeak},
                        {"targetMeanExposurePa2S", m.targetMeanExposure},
                        {"targetFluenceEstimateJPerM2", m.targetFluence},
                        {"focalWidthM", {m.focalWidth[0], m.focalWidth[1], m.focalWidth[2]}},
                        {"planeAxis", m.planeAxis},
                        {"planeExposurePa2SM2", m.planeExposure},
                        {"planeEnergyEstimateJ", m.planeEnergy},
                        {"concentration", m.concentration},
                        {"targetAreaShare", m.targetAreaShare},
                        {"hasSidelobe", m.hasSidelobe},
                        {"energyPeakJ", m.energyPeak},
                        {"energyFinalJ", m.energyFinal},
                        {"energyFinalFraction", m.energyFinalFraction},
                        {"energyGrowthEvaluated", m.energyGrowthEvaluated},
                        {"energyGrowthAfterS", m.sourceEnd},
                        {"energyGrowth", m.energyGrowth}};
    if (m.hasSidelobe) {
        j["sidelobeLevelDb"] = m.sidelobeLevel;
        j["sidelobeRadiusM"] = m.sidelobeRadius;
    }
    return j;
}

nlohmann::json compareMetrics(const TransientMetrics& a, const TransientMetrics& b)
{
    nlohmann::json j = {{"reference", toJson(a)}, {"engineered", toJson(b)}};
    if (!a.valid || !b.valid)
        return j;
    const auto ratio = [](double engineered, double reference) -> nlohmann::json {
        return reference > 0.0 ? nlohmann::json(engineered / reference) : nlohmann::json(nullptr);
    };
    j["ratios"] = {{"peak", ratio(b.peak, a.peak)},
                   {"targetPeak", ratio(b.targetPeak, a.targetPeak)},
                   {"targetMeanPeak", ratio(b.targetMeanPeak, a.targetMeanPeak)},
                   {"targetMeanExposure", ratio(b.targetMeanExposure, a.targetMeanExposure)},
                   {"concentration", ratio(b.concentration, a.concentration)},
                   {"planeEnergyEstimate", ratio(b.planeEnergy, a.planeEnergy)}};
    j["peakSeparationM"] = (b.peakPoint - a.peakPoint).norm();
    j["note"] = "Ratios are engineered / reference. Fluence and plane energy are plane-wave estimates from the integral of p^2 dt; "
                "reflected and transmitted energy are not separated by this solver, and the materials are lossless, so no energy "
                "is dissipated in them: energy leaves only through the absorbing boundaries.";
    return j;
}

std::string comparability(const FdtdResult& a, const FdtdResult& b)
{
    const FdtdPlan& p = a.plan;
    const FdtdPlan& q = b.plan;
    if (p.nx != q.nx || p.ny != q.ny || p.nz != q.nz || p.dx != q.dx)
        return "the grids differ";
    if (p.dt != q.dt || p.steps != q.steps)
        return "the time steps or durations differ";
    if (!(a.settings.waveform == b.settings.waveform))
        return "the source signals differ";
    if (a.settings.boundary != b.settings.boundary || a.settings.absorbingCells != b.settings.absorbingCells)
        return "the boundaries differ";
    if (p.sourceCount != q.sourceCount)
        return "the numbers of sources differ";
    if (a.medium.density != b.medium.density || a.medium.soundSpeed != b.medium.soundSpeed)
        return "the surrounding media differ";
    if ((p.frame.origin - q.frame.origin).norm() > 1e-12)
        return "the regions lie at different places";
    return {};
}

}  // namespace resonant::fdtd
