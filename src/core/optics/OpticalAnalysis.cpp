#include "optics/OpticalAnalysis.h"

#include "optics/ImageFile.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>

namespace resonant::optics {

using nlohmann::json;
using V2 = Eigen::Vector2d;

namespace {

constexpr double kPi = 3.14159265358979323846;

json arr2(const V2& v)
{
    return json::array({v.x(), v.y()});
}

V2 cellCentre(const IrradianceMap& m, int i, int j)
{
    return V2(-0.5 * m.width + (i + 0.5) * m.width / m.nx, -0.5 * m.height + (j + 0.5) * m.height / m.ny);
}

Vec3 readVec3(const json& j, const char* key, const Vec3& fallback)
{
    if (!j.contains(key) || !j.at(key).is_array() || j.at(key).size() != 3)
        return fallback;
    return Vec3(j.at(key)[0].get<double>(), j.at(key)[1].get<double>(), j.at(key)[2].get<double>());
}

Vec3 rotateAbout(const Vec3& v, const Vec3& axis, double angle)
{
    const Vec3 k = axis.normalized();
    return v * std::cos(angle) + k.cross(v) * std::sin(angle) + k * k.dot(v) * (1 - std::cos(angle));
}

}  // namespace

// --- spots ------------------------------------------------------------------------------------

std::vector<Spot> spotsOf(const json& d, double defaultRadius)
{
    std::vector<Spot> out;
    const std::string kind = d.value("kind", std::string());
    if (kind == "points") {
        int k = 0;
        for (const json& p : d.value("points", json::array())) {
            Spot s;
            s.id = p.value("id", "spot-" + std::to_string(++k));
            const json pos = p.value("position", json::array({0.0, 0.0}));
            if (pos.is_array() && pos.size() == 2)
                s.position = V2(pos[0].get<double>(), pos[1].get<double>());
            s.radius = p.value("radius", defaultRadius);
            s.power = p.value("power", 1.0);
            out.push_back(s);
        }
    } else if (kind == "grid") {
        const int rows = d.value("rows", 3), columns = d.value("columns", 3);
        const json c = d.value("center", json::array({0.0, 0.0})), pitch = d.value("pitch", json());
        const V2 center(c[0].get<double>(), c[1].get<double>());
        if (!pitch.is_array() || pitch.size() != 2)
            return out;  // the generator's default pitch depends on the target's size: give one
        const V2 pp(pitch[0].get<double>(), pitch[1].get<double>());
        for (int r = 0; r < rows; ++r)
            for (int col = 0; col < columns; ++col) {
                Spot s;
                s.id = "spot-" + std::to_string(r + 1) + "-" + std::to_string(col + 1);
                s.position = center + V2((col - 0.5 * (columns - 1)) * pp.x(), (r - 0.5 * (rows - 1)) * pp.y());
                s.radius = d.value("radius", defaultRadius);
                s.power = d.value("power", 1.0);
                out.push_back(s);
            }
    }
    return out;
}

json SpotMetrics::toJson() const
{
    return {{"id", id},       {"position", arr2(position)}, {"radius", radius}, {"share", share},         {"power", power},
            {"fraction", fraction}, {"centroid", arr2(centroid)}, {"error", error}, {"rmsRadius", rmsRadius}, {"peak", peak}};
}

std::vector<SpotMetrics> analyseSpots(const IrradianceMap& map, const std::vector<Spot>& spots)
{
    std::vector<SpotMetrics> out;
    double shareSum = 0;
    for (const Spot& s : spots)
        shareSum += s.power;
    const double onTarget = map.total();
    for (const Spot& s : spots) {
        SpotMetrics m;
        m.id = s.id;
        m.position = s.position;
        m.radius = s.radius;
        m.share = shareSum > 0 ? s.power / shareSum : 0.0;
        double w = 0;
        V2 c = V2::Zero();
        for (int j = 0; j < map.ny; ++j)
            for (int i = 0; i < map.nx; ++i) {
                const V2 x = cellCentre(map, i, j);
                const double d = (x - s.position).norm();
                const std::size_t k = map.index(i, j);
                if (d <= s.radius)
                    m.power += map.power[k];
                if (d <= 2 * s.radius) {
                    w += map.power[k];
                    c += map.power[k] * x;
                    m.peak = std::max(m.peak, map.irradiance(k));
                }
            }
        m.fraction = onTarget > 0 ? m.power / onTarget : 0.0;
        if (w > 0) {
            m.centroid = c / w;
            double r2 = 0;
            for (int j = 0; j < map.ny; ++j)
                for (int i = 0; i < map.nx; ++i) {
                    const V2 x = cellCentre(map, i, j);
                    if ((x - s.position).norm() <= 2 * s.radius)
                        r2 += map.power[map.index(i, j)] * (x - m.centroid).squaredNorm();
                }
            m.rmsRadius = std::sqrt(r2 / w);
        } else {
            m.centroid = s.position;
        }
        m.error = (m.centroid - s.position).norm();
        out.push_back(m);
    }
    return out;
}

// --- beams ------------------------------------------------------------------------------------

json BeamMetrics::toJson() const
{
    return {{"regionCells", regionCells},
            {"evaluatedCells", evaluatedCells},
            {"inset", inset},
            {"meanIrradiance", meanIrradiance},
            {"minIrradiance", minIrradiance},
            {"maxIrradiance", maxIrradiance},
            {"uniformity", uniformity},
            {"minOverMax", minOverMax},
            {"minOverMean", minOverMean},
            {"rmsDeviation", rmsDeviation},
            {"maxDeviation", maxDeviation},
            {"noise", noise},
            {"emitted", emitted},
            {"onTarget", onTarget},
            {"inRegion", inRegion},
            {"outsideRegion", outsideRegion},
            {"missedTarget", missedTarget},
            {"efficiency", efficiency}};
}

BeamMetrics analyseBeam(const IrradianceMap& map, const TargetDistribution& target0, double emitted, int inset)
{
    BeamMetrics b;
    b.inset = std::max(inset, 0);
    b.emitted = emitted;
    if (map.layout != "grid" || map.nx < 1 || map.ny < 1)
        return b;
    const TargetDistribution target = (target0.nx == map.nx && target0.ny == map.ny) ? target0 : target0.resampled(map.nx, map.ny);
    const int nx = map.nx, ny = map.ny;
    std::vector<unsigned char> region = target.mask;
    if (region.size() != map.cells())
        region.assign(map.cells(), 1);
    // The evaluated cells: region cells whose neighbours within `inset` cells (a square) are all in
    // the region.
    std::vector<unsigned char> eval(region.size(), 0);
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i) {
            if (!region[map.index(i, j)])
                continue;
            bool inside = true;
            for (int dj = -b.inset; dj <= b.inset && inside; ++dj)
                for (int di = -b.inset; di <= b.inset && inside; ++di) {
                    const int a = i + di, c = j + dj;
                    inside = a >= 0 && c >= 0 && a < nx && c < ny && region[map.index(a, c)];
                }
            eval[map.index(i, j)] = inside ? 1 : 0;
        }
    b.onTarget = map.total();
    double sumE = 0, sumT = 0, noise2 = 0;
    b.minIrradiance = std::numeric_limits<double>::infinity();
    for (std::size_t k = 0; k < map.cells(); ++k) {
        if (region[k]) {
            ++b.regionCells;
            b.inRegion += map.power[k];
        }
        if (!eval[k])
            continue;
        const double e = map.irradiance(k);
        ++b.evaluatedCells;
        sumE += e;
        sumT += target.values[k];
        b.minIrradiance = std::min(b.minIrradiance, e);
        b.maxIrradiance = std::max(b.maxIrradiance, e);
        const double rel = map.relativeError(k);
        noise2 += rel * rel;
    }
    b.outsideRegion = b.onTarget - b.inRegion;
    b.missedTarget = std::max(0.0, emitted - b.onTarget);
    b.efficiency = emitted > 0 ? b.inRegion / emitted : 0.0;
    if (b.evaluatedCells == 0) {
        b.minIrradiance = 0;
        return b;
    }
    const double n = b.evaluatedCells;
    b.meanIrradiance = sumE / n;
    double spread = 0;  // two passes: E[e^2] - mu^2 cancels for an even field
    for (std::size_t k = 0; k < map.cells(); ++k)
        if (eval[k])
            spread += (map.irradiance(k) - b.meanIrradiance) * (map.irradiance(k) - b.meanIrradiance);
    const double sigma = std::sqrt(spread / n);
    b.uniformity = b.meanIrradiance > 0 ? std::max(0.0, 1.0 - sigma / b.meanIrradiance) : 0.0;
    b.minOverMax = b.maxIrradiance > 0 ? b.minIrradiance / b.maxIrradiance : 0.0;
    b.minOverMean = b.meanIrradiance > 0 ? b.minIrradiance / b.meanIrradiance : 0.0;
    b.noise = std::sqrt(noise2 / n);
    // The wanted shape scaled to the evaluated cells' irradiance: T' = T sumE / sumT.
    if (sumT > 0) {
        const double scale = sumE / sumT, meanT = sumE / n;
        double dev2 = 0;
        for (std::size_t k = 0; k < map.cells(); ++k) {
            if (!eval[k])
                continue;
            const double d = (map.irradiance(k) - scale * target.values[k]) / meanT;
            dev2 += d * d;
            b.maxDeviation = std::max(b.maxDeviation, std::abs(d));
        }
        b.rmsDeviation = std::sqrt(dev2 / n);
    }
    return b;
}

// --- sensitivity ------------------------------------------------------------------------------

json SensitivityPoint::toJson() const
{
    return {{"value", value}, {"metrics", metrics.toJson()}, {"beam", beam.toJson()}, {"efficiency", efficiency}};
}

json SensitivitySweep::toJson() const
{
    json p = json::array();
    for (const SensitivityPoint& s : points)
        p.push_back(s.toJson());
    return {{"parameter", parameter}, {"unit", unit}, {"meaning", meaning}, {"points", p}};
}

std::vector<std::pair<std::string, std::string>> sensitivityParameters()
{
    return {{"direction", "deg"}, {"angular-extent", "rad"}, {"position", "m"}, {"distance", "m"},
            {"relief", "factor"}, {"index", "n"},            {"wavelength", "m"}, {"rays", "rays"}};
}

Result<SensitivitySweep> sweepSensitivity(const DesignResult& design, const std::string& parameter, const std::vector<double>& values,
                                          std::uint64_t rays, const TraceControl& control)
{
    using R = Result<SensitivitySweep>;
    SensitivitySweep sweep;
    sweep.parameter = parameter;
    for (const auto& [name, unit] : sensitivityParameters())
        if (name == parameter)
            sweep.unit = unit;
    if (sweep.unit.empty())
        return R::failure("unknown sensitivity parameter '" + parameter +
                          "' (direction, angular-extent, position, distance, relief, index, wavelength, rays)");
    if (values.empty())
        return R::failure("a sensitivity sweep needs at least one value");
    if (parameter == "index" && design.spec.reflective)
        return R::failure("a mirror has no refractive index to sweep");
    const json& element = design.spec.element;
    const Vec3 up = readVec3(element, "up", Vec3::UnitY()).normalized();
    const Vec3 elementCentre = readVec3(element, "center", Vec3::Zero());
    const Raster T = design.target.raster();
    static const std::map<std::string, std::string> meanings = {
        {"direction", "the source turned about the element's up axis"},
        {"angular-extent", "the source's angular radius (a sun's, a laser's divergence)"},
        {"position", "the source moved along the element's up axis"},
        {"distance", "the target's distance from the element"},
        {"relief", "the designed heights scaled"},
        {"index", "the element's refractive index"},
        {"wavelength", "monochromatic light of this wavelength"},
        {"rays", "the number of rays traced"}};
    sweep.meaning = meanings.at(parameter);
    for (std::size_t vi = 0; vi < values.size(); ++vi) {
        const double v = values[vi];
        DesignSpec spec = design.spec;
        HeightField field = design.surface.field;
        TraceSettings ts = design.finalScene.settings;
        if (rays > 0)
            ts.rays = rays;
        if (parameter == "direction") {
            spec.source.direction = rotateAbout(spec.source.direction, up, v * kPi / 180.0).normalized();
        } else if (parameter == "angular-extent") {
            if (!(v >= 0))
                return R::failure("an angular extent is not negative");
            if (spec.source.kind == SourceKind::Laser) {
                spec.source.divergence = v;
            } else if (spec.source.kind == SourceKind::Sun || spec.source.kind == SourceKind::Directional) {
                spec.source.kind = SourceKind::Sun;
                spec.source.angularRadius = v;
            } else {
                return R::failure("the angular extent is swept for directional, sun and laser sources");
            }
        } else if (parameter == "position") {
            spec.source.position += v * up;
        } else if (parameter == "distance") {
            if (!(v > 0))
                return R::failure("a projection distance is positive");
            const OpticalSurface& t = spec.target.surface;
            if (t.shape() != SurfaceShape::Plane)
                return R::failure("the projection distance is swept for a plane target");
            const Vec3 along = (t.center() - elementCentre).normalized();
            spec.target.surface = OpticalSurface::plane(elementCentre + v * along, t.normal(), t.up(), t.width(), t.height());
        } else if (parameter == "relief") {
            for (double& z : field.z)
                z *= v;
        } else if (parameter == "index") {
            if (!(v >= 1.0) || !std::isfinite(v))
                return R::failure("a refractive index of at least 1");
            spec.media.push_back({{"id", "swept-index"}, {"n", v}, {"k", 0.0}});
            spec.element["medium"] = "swept-index";
        } else if (parameter == "wavelength") {
            if (!(v > 100e-9 && v < 20e-6))
                return R::failure("a wavelength in metres between 100 nm and 20 um");
            spec.source.spectrum = Spectrum::monochromatic(v);
        } else if (parameter == "rays") {
            if (!(v >= 1))
                return R::failure("at least one ray");
            ts.rays = std::uint64_t(v);
        }
        OpticalScene sc = spec.scene(&field);
        sc.settings = ts;
        auto compiled = compile(sc);
        if (!compiled)
            return R::failure(parameter + " = " + std::to_string(v) + ": " + compiled.message());
        TraceControl tc;
        tc.cancelled = control.cancelled;
        if (control.progress)
            tc.progress = [&, vi](double f) { control.progress((double(vi) + f) / double(values.size())); };
        const TraceResult tr = trace(compiled.value(), tc);
        if (tr.cancelled)
            return R::failure("cancelled");
        const IrradianceMap* map = tr.map(spec.target.id);
        if (!map)
            return R::failure("the target is missing from the trace");
        SensitivityPoint p;
        p.value = v;
        p.metrics = compareImages(irradianceRaster(tr, spec.target.id), T, design.target.mask);
        p.beam = analyseBeam(*map, design.target, tr.ledger.incident);
        p.efficiency = tr.ledger.incident > 0 ? map->total() / tr.ledger.incident : 0.0;
        sweep.points.push_back(p);
    }
    return sweep;
}

// --- comparison -------------------------------------------------------------------------------

json Comparison::toJson() const
{
    json r = json::array();
    for (const ComparedResult& c : results) {
        json e = {{"label", c.label}, {"peak", c.peak}, {"total", c.total}, {"relativePeak", scale > 0 ? c.peak / scale : 0.0}};
        if (c.compared)
            e["metrics"] = c.metrics.toJson();
        r.push_back(e);
    }
    return {{"scale", scale}, {"note", "every picture divided by the largest cell of all of them"}, {"results", r}};
}

Result<Comparison> compareOnOneScale(const std::vector<std::pair<std::string, Raster>>& results, const Raster* target,
                                     const std::vector<unsigned char>& mask)
{
    using R = Result<Comparison>;
    if (results.empty())
        return R::failure("nothing to compare");
    const int nx = results.front().second.nx, ny = results.front().second.ny;
    Comparison c;
    for (const auto& [label, r] : results) {
        if (r.nx != nx || r.ny != ny)
            return R::failure("results compared on one scale share one grid ('" + label + "' differs)");
        for (double v : r.v)
            c.scale = std::max(c.scale, v);
    }
    if (target && (target->nx != nx || target->ny != ny))
        return R::failure("the target's grid differs from the results'");
    for (const auto& [label, r] : results) {
        ComparedResult e;
        e.label = label;
        e.raster = r;
        e.scaled = r;
        for (double& v : e.scaled.v)
            v = c.scale > 0 ? v / c.scale : 0.0;
        for (double v : r.v) {
            e.peak = std::max(e.peak, v);
            e.total += v;
        }
        if (target) {
            e.compared = true;
            e.metrics = compareImages(r, *target, mask);
        }
        c.results.push_back(std::move(e));
    }
    return c;
}

Status writeComparison(const Comparison& comparison, const std::string& folder)
{
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    if (ec)
        return Status::failure("cannot create " + folder + ": " + ec.message());
    for (const ComparedResult& r : comparison.results) {
        std::string name;
        for (char ch : r.label)
            name += std::isalnum(static_cast<unsigned char>(ch)) ? char(std::tolower(static_cast<unsigned char>(ch))) : '-';
        if (Status s = writeHeatmapPng((std::filesystem::path(folder) / (name + ".png")).string(), r.scaled, 1.0); !s)
            return s;
    }
    std::ofstream f(std::filesystem::path(folder) / "comparison.json");
    f << comparison.toJson().dump(1) << "\n";
    return f ? Status::success() : Status::failure("cannot write comparison.json in " + folder);
}

}  // namespace resonant::optics
