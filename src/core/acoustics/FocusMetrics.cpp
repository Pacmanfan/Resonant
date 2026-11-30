#include "acoustics/FocusMetrics.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace resonant::acoustics {

namespace {
constexpr double kPi = std::numbers::pi;

Status checkField(int nx, int ny, double dx, const std::vector<std::complex<double>>& pressure, const CellFluids& fluids, double f)
{
    const size_t n = static_cast<size_t>(std::max(nx, 0)) * static_cast<size_t>(std::max(ny, 0));
    if (nx < 2 || ny < 2 || !(dx > 0.0))
        return Status::failure("the field needs at least 2 x 2 cells of positive size");
    if (pressure.size() != n || fluids.density.size() != n || fluids.bulkModulus.size() != n)
        return Status::failure("the field and its fluids must hold one value per cell");
    if (!(f > 0.0))
        return Status::failure("the field needs its frequency");
    return Status::success();
}

// Pressure gradient at a cell, between fluid cells only.
std::array<std::complex<double>, 2> gradient(int nx, int ny, double dx, const std::vector<std::complex<double>>& p, const CellFluids& fluids, int i, int j)
{
    const auto at = [&](int a, int b) { return static_cast<size_t>(a) + static_cast<size_t>(nx) * static_cast<size_t>(b); };
    const auto fluid = [&](int a, int b) { return a >= 0 && a < nx && b >= 0 && b < ny && fluids.density[at(a, b)] > 0.0; };
    const auto along = [&](int di, int dj) -> std::complex<double> {
        const bool lo = fluid(i - di, j - dj), hi = fluid(i + di, j + dj);
        if (lo && hi)
            return (p[at(i + di, j + dj)] - p[at(i - di, j - dj)]) / (2.0 * dx);
        if (hi)
            return (p[at(i + di, j + dj)] - p[at(i, j)]) / dx;
        if (lo)
            return (p[at(i, j)] - p[at(i - di, j - dj)]) / dx;
        return 0.0;
    };
    return {along(1, 0), along(0, 1)};
}

// Offset (in cells) of the vertex of the parabola through three equally spaced samples.
double vertex(double lower, double middle, double upper)
{
    const double d = lower - 2.0 * middle + upper;
    return d < 0.0 ? std::clamp(0.5 * (lower - upper) / d, -0.5, 0.5) : 0.0;
}
}  // namespace

Status ScalarMap::validate() const
{
    if (nx < 1 || ny < 1 || !(dx > 0.0))
        return Status::failure("a map needs cells of positive size");
    if (values.size() != static_cast<size_t>(nx) * static_cast<size_t>(ny))
        return Status::failure("a map holds one value per cell");
    for (double v : values)
        if (!(v >= 0.0) || !std::isfinite(v))
            return Status::failure("a density map holds finite, non-negative values");
    return Status::success();
}

Result<ScalarMap> energyDensityMap(int nx, int ny, double dx, const Vec3& origin, const std::vector<std::complex<double>>& pressure,
                                   const CellFluids& fluids, double frequencyHz)
{
    using R = Result<ScalarMap>;
    if (Status s = checkField(nx, ny, dx, pressure, fluids, frequencyHz); !s.ok())
        return R::failure(s.message());
    ScalarMap map;
    map.nx = nx;
    map.ny = ny;
    map.dx = dx;
    map.origin = origin;
    map.quantity = "time-averaged acoustic energy density";
    map.unit = "J/m^3";
    map.values.assign(pressure.size(), 0.0);
    const double w = 2.0 * kPi * frequencyHz;
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i) {
            const size_t c = static_cast<size_t>(i) + static_cast<size_t>(nx) * static_cast<size_t>(j);
            const double rho = fluids.density[c];
            if (!(rho > 0.0))
                continue;
            const auto g = gradient(nx, ny, dx, pressure, fluids, i, j);
            // |v|^2 = |grad p|^2 / (w rho)^2
            const double v2 = (std::norm(g[0]) + std::norm(g[1])) / (w * w * rho * rho);
            map.values[c] = std::norm(pressure[c]) / (4.0 * fluids.bulkModulus[c]) + 0.25 * rho * v2;
        }
    return map;
}

Result<IntensityMap> intensityMap(int nx, int ny, double dx, const Vec3& origin, const std::vector<std::complex<double>>& pressure,
                                  const CellFluids& fluids, double frequencyHz)
{
    using R = Result<IntensityMap>;
    if (Status s = checkField(nx, ny, dx, pressure, fluids, frequencyHz); !s.ok())
        return R::failure(s.message());
    IntensityMap map;
    map.nx = nx;
    map.ny = ny;
    map.dx = dx;
    map.origin = origin;
    map.x.assign(pressure.size(), 0.0);
    map.y.assign(pressure.size(), 0.0);
    const double w = 2.0 * kPi * frequencyHz;
    const std::complex<double> j1(0.0, 1.0);
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i) {
            const size_t c = static_cast<size_t>(i) + static_cast<size_t>(nx) * static_cast<size_t>(j);
            const double rho = fluids.density[c];
            if (!(rho > 0.0))
                continue;
            const auto g = gradient(nx, ny, dx, pressure, fluids, i, j);
            // v = -grad p / (j w rho);  I = Re(p conj(v)) / 2
            map.x[c] = 0.5 * (pressure[c] * std::conj(-g[0] / (j1 * w * rho))).real();
            map.y[c] = 0.5 * (pressure[c] * std::conj(-g[1] / (j1 * w * rho))).real();
        }
    return map;
}

bool MeasureRegion::contains(const Vec3& point) const
{
    const Vec3 d = point - centre;
    if (shape == "rectangle")
        return std::abs(d.x()) <= halfSize.x() && std::abs(d.y()) <= halfSize.y();
    return d.x() * d.x() + d.y() * d.y() <= radius * radius;
}

double MeasureRegion::area() const
{
    return shape == "rectangle" ? 4.0 * halfSize.x() * halfSize.y() : kPi * radius * radius;
}

Status MeasureRegion::validate() const
{
    if (shape == "circle")
        return radius > 0.0 ? Status::success() : Status::failure("the region '" + label + "' needs a positive radius");
    if (shape == "rectangle")
        return halfSize.x() > 0.0 && halfSize.y() > 0.0 ? Status::success() : Status::failure("the region '" + label + "' needs positive half sizes");
    return Status::failure("the region '" + label + "': shape must be circle or rectangle");
}

nlohmann::json MeasureRegion::toJson() const
{
    nlohmann::json j{{"label", label}, {"shape", shape}, {"centre", {centre.x(), centre.y(), centre.z()}}, {"area", area()}};
    if (shape == "rectangle")
        j["halfSize"] = {halfSize.x(), halfSize.y(), halfSize.z()};
    else
        j["radius"] = radius;
    return j;
}

Result<MeasureRegion> MeasureRegion::fromJson(const nlohmann::json& value)
{
    using R = Result<MeasureRegion>;
    if (!value.is_object())
        return R::failure("a region is an object with shape, centre and radius or halfSize");
    MeasureRegion r;
    r.label = value.value("label", std::string());
    r.shape = value.value("shape", std::string("circle"));
    const auto vec = [](const nlohmann::json& v, Vec3& out) {
        if (!v.is_array() || v.size() < 2 || v.size() > 3)
            return false;
        out = Vec3(v[0].get<double>(), v[1].get<double>(), v.size() > 2 ? v[2].get<double>() : 0.0);
        return true;
    };
    if (!value.contains("centre") || !vec(value["centre"], r.centre))
        return R::failure("a region needs its centre (two or three numbers)");
    r.radius = value.value("radius", 0.0);
    if (value.contains("halfSize") && !vec(value["halfSize"], r.halfSize))
        return R::failure("halfSize: two or three numbers");
    if (Status s = r.validate(); !s.ok())
        return R::failure(s.message());
    return r;
}

nlohmann::json FocusMetrics::toJson() const
{
    return {{"peak", peak}, {"peakPosition", {peakPosition.x(), peakPosition.y(), peakPosition.z()}},
            {"targetIntegral", targetIntegral}, {"targetMean", targetMean}, {"targetArea", targetArea}, {"targetCells", targetCells},
            {"referenceMean", referenceMean}, {"referenceCells", referenceCells}, {"concentrationRatio", concentrationRatio},
            {"peakRatio", peakRatio}, {"spotWidthX", spotWidthX}, {"spotWidthY", spotWidthY}, {"spotBoundedX", spotBoundedX},
            {"spotBoundedY", spotBoundedY}, {"focalOffset", {focalOffset.x(), focalOffset.y(), focalOffset.z()}}};
}

Result<FocusMetrics> focusMetrics(const ScalarMap& map, const MeasureRegion& target, const MeasureRegion& reference, const MeasureRegion* search)
{
    using R = Result<FocusMetrics>;
    if (Status s = map.validate(); !s.ok())
        return R::failure(s.message());
    for (const MeasureRegion* r : {&target, &reference, search})
        if (r)
            if (Status s = r->validate(); !s.ok())
                return R::failure(s.message());
    FocusMetrics m;
    double targetSum = 0.0, referenceSum = 0.0;
    int pi = -1, pj = -1;
    for (int j = 0; j < map.ny; ++j)
        for (int i = 0; i < map.nx; ++i) {
            const Vec3 c = map.centre(i, j);
            const double w = map.at(i, j);
            if (target.contains(c)) {
                targetSum += w;
                ++m.targetCells;
            }
            if (reference.contains(c)) {
                referenceSum += w;
                ++m.referenceCells;
            }
            if ((!search || search->contains(c)) && (pi < 0 || w > m.peak)) {
                m.peak = w;
                pi = i;
                pj = j;
            }
        }
    if (m.targetCells == 0)
        return R::failure("the target region '" + target.label + "' holds no cell of the field");
    if (m.referenceCells == 0)
        return R::failure("the reference region '" + reference.label + "' holds no cell of the field");
    if (pi < 0)
        return R::failure("the search region holds no cell of the field");
    const double cellArea = map.dx * map.dx;
    m.targetArea = static_cast<double>(m.targetCells) * cellArea;
    m.targetIntegral = targetSum * cellArea;
    m.targetMean = targetSum / static_cast<double>(m.targetCells);
    m.referenceMean = referenceSum / static_cast<double>(m.referenceCells);
    if (!(m.referenceMean > 0.0))
        return R::failure("the reference region '" + reference.label + "' holds no energy: a concentration ratio is not defined");
    m.concentrationRatio = m.targetMean / m.referenceMean;
    m.peakRatio = m.peak / m.referenceMean;
    m.peakCellCentre = map.centre(pi, pj);
    const double ox = pi > 0 && pi + 1 < map.nx ? vertex(map.at(pi - 1, pj), m.peak, map.at(pi + 1, pj)) : 0.0;
    const double oy = pj > 0 && pj + 1 < map.ny ? vertex(map.at(pi, pj - 1), m.peak, map.at(pi, pj + 1)) : 0.0;
    m.peakPosition = m.peakCellCentre + Vec3(ox * map.dx, oy * map.dx, 0.0);
    m.focalOffset = m.peakPosition - target.centre;
    // Full width at half maximum along the two lines through the peak cell.
    const auto width = [&](bool alongX, bool& bounded) {
        const int n = alongX ? map.nx : map.ny, at = alongX ? pi : pj;
        const auto value = [&](int k) { return alongX ? map.at(k, pj) : map.at(pi, k); };
        const double half = 0.5 * m.peak;
        double lower = 0.0, upper = 0.0;
        bool lowerFound = false, upperFound = false;
        for (int k = at; k > 0; --k)
            if (value(k - 1) < half) {
                lower = (k - 1) + (half - value(k - 1)) / (value(k) - value(k - 1));
                lowerFound = true;
                break;
            }
        for (int k = at; k + 1 < n; ++k)
            if (value(k + 1) < half) {
                upper = k + (value(k) - half) / (value(k) - value(k + 1));
                upperFound = true;
                break;
            }
        bounded = lowerFound && upperFound;
        return ((upperFound ? upper : n - 1) - (lowerFound ? lower : 0.0)) * map.dx;
    };
    m.spotWidthX = width(true, m.spotBoundedX);
    m.spotWidthY = width(false, m.spotBoundedY);
    return m;
}

Result<OperatingRange> operatingRange(const std::vector<double>& f, const std::vector<double>& v, double fraction)
{
    using R = Result<OperatingRange>;
    if (f.size() != v.size() || f.size() < 2)
        return R::failure("an operating range needs at least two frequencies with their values");
    if (!(fraction > 0.0) || !(fraction < 1.0))
        return R::failure("the fraction lies between 0 and 1");
    for (size_t n = 1; n < f.size(); ++n)
        if (!(f[n] > f[n - 1]))
            return R::failure("the frequencies must ascend");
    OperatingRange r;
    size_t best = 0;
    for (size_t n = 1; n < v.size(); ++n)
        if (v[n] > v[best])
            best = n;
    r.bestFrequencyHz = f[best];
    r.bestValue = v[best];
    if (!(r.bestValue > 0.0))
        return R::failure("the measure is not positive at any frequency");
    const double level = fraction * r.bestValue;
    r.lowHz = f.front();
    r.highHz = f.back();
    for (size_t n = best; n > 0; --n)
        if (v[n - 1] < level) {
            r.lowHz = f[n - 1] + (level - v[n - 1]) / (v[n] - v[n - 1]) * (f[n] - f[n - 1]);
            r.boundedLow = true;
            break;
        }
    for (size_t n = best; n + 1 < v.size(); ++n)
        if (v[n + 1] < level) {
            r.highHz = f[n] + (v[n] - level) / (v[n] - v[n + 1]) * (f[n + 1] - f[n]);
            r.boundedHigh = true;
            break;
        }
    return r;
}

std::vector<std::string> focusMetricDefinitions()
{
    return {"w: time-averaged acoustic energy density, |p|^2 / (4 K) + rho |v|^2 / 4 with v = -grad p / (j w rho) (J/m^3)",
            "peak: the largest w over the search region",
            "focal position: the peak's position, refined by a parabola through the peak cell and its neighbours along x and y",
            "target integral: the sum of w over the cells whose centres lie in the target region, times the cell area (J/m in two dimensions)",
            "target mean: the target integral over the area of those cells",
            "reference mean: the same mean over the reference region",
            "concentration ratio: target mean / reference mean",
            "peak ratio: peak / reference mean",
            "spot width: full width at half maximum of w along the lines through the peak cell parallel to x and to y",
            "gain over the reference structure: target mean with the structure / target mean of the run without it, same source and regions"};
}

}  // namespace resonant::acoustics
