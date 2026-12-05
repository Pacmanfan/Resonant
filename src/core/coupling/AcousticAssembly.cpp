#include "coupling/AcousticAssembly.h"

#include "foundation/Units.h"
#include "simulation/JobPart.h"

#include <Eigen/Geometry>
#include <Eigen/SVD>

#include <algorithm>
#include <cmath>
#include <limits>
#include <random>
#include <sstream>

namespace resonant::coupling {
namespace {

constexpr double kPi = units::pi;
using json = nlohmann::json;

std::string number(double x, int precision = 4)
{
    std::ostringstream o;
    o.precision(precision);
    o << x;
    return o.str();
}

bool finiteVec(const Vec3& v)
{
    return std::isfinite(v.x()) && std::isfinite(v.y()) && std::isfinite(v.z());
}

void planeBasis(const Vec3& n, Vec3& u, Vec3& v)
{
    const Vec3 reference = std::abs(n.x()) < 0.9 ? Vec3::UnitX() : Vec3::UnitY();
    u = (reference - reference.dot(n) * n).normalized();
    v = n.cross(u);
}

json vec(const Vec3& v)
{
    return json::array({v.x(), v.y(), v.z()});
}

json vecs(const std::vector<Vec3>& p)
{
    json a = json::array();
    for (const Vec3& v : p)
        a.push_back(vec(v));
    return a;
}

}  // namespace

// --- targets -------------------------------------------------------------------------------------

Status AssemblyTarget::validate(double particleRadius) const
{
    if (positions.empty())
        return Status::failure("the target '" + name + "' has no position");
    if (!(tolerance > 0.0) || !std::isfinite(tolerance))
        return Status::failure("the target '" + name + "' needs a positive tolerance");
    for (const Vec3& p : positions)
        if (!finiteVec(p))
            return Status::failure("the target '" + name + "' has a position that is not finite");
    if (particleRadius > 0.0)
        for (size_t i = 0; i < positions.size(); ++i)
            for (size_t j = 0; j < i; ++j)
                if ((positions[i] - positions[j]).norm() < 2.0 * particleRadius)
                    return Status::failure("positions " + std::to_string(j + 1) + " and " + std::to_string(i + 1) + " of the target '" + name +
                                           "' are closer than a particle's diameter");
    return Status::success();
}

Vec3 AssemblyTarget::centroid() const
{
    Vec3 c = Vec3::Zero();
    for (const Vec3& p : positions)
        c += p;
    return positions.empty() ? c : Vec3(c / static_cast<double>(positions.size()));
}

json AssemblyTarget::toJson() const
{
    return {{"format", "resonant.assembly-target"}, {"version", 1}, {"name", name}, {"kind", kind}, {"tolerance", tolerance},
            {"positions", vecs(positions)}};
}

Result<AssemblyTarget> AssemblyTarget::fromJson(const json& j)
{
    using R = Result<AssemblyTarget>;
    if (!j.is_object() || j.value("format", "") != "resonant.assembly-target")
        return R::failure("not a resonant.assembly-target document");
    if (j.value("version", 0) != 1)
        return R::failure("unsupported resonant.assembly-target version");
    AssemblyTarget t;
    t.name = j.value("name", "");
    t.kind = j.value("kind", "object");
    t.tolerance = j.value("tolerance", 0.0);
    if (!j.contains("positions") || !j["positions"].is_array())
        return R::failure("the target has no positions");
    for (const json& p : j["positions"]) {
        if (!p.is_array() || p.size() != 3 || !p[0].is_number() || !p[1].is_number() || !p[2].is_number())
            return R::failure("a target position must be three numbers");
        t.positions.emplace_back(p[0].get<double>(), p[1].get<double>(), p[2].get<double>());
    }
    if (Status s = t.validate(); !s)
        return R::failure(s.message());
    return t;
}

AssemblyTarget lineTarget(const Vec3& from, const Vec3& to, int count, double tolerance)
{
    AssemblyTarget t{"line", "line", {}, tolerance};
    for (int i = 0; i < count; ++i)
        t.positions.push_back(count == 1 ? from : Vec3(from + (to - from) * (static_cast<double>(i) / (count - 1))));
    return t;
}

AssemblyTarget ringTarget(const Vec3& centre, double radius, const Vec3& normal, int count, double tolerance)
{
    AssemblyTarget t{"ring", "ring", {}, tolerance};
    Vec3 u, v;
    planeBasis(normal.normalized(), u, v);
    for (int i = 0; i < count; ++i) {
        const double a = 2.0 * kPi * i / count;
        t.positions.push_back(centre + radius * (std::cos(a) * u + std::sin(a) * v));
    }
    return t;
}

AssemblyTarget squareLatticeTarget(const Vec3& centre, double spacing, int columns, int rows, const Vec3& normal, double tolerance)
{
    AssemblyTarget t{"square lattice", "square-lattice", {}, tolerance};
    Vec3 u, v;
    planeBasis(normal.normalized(), u, v);
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < columns; ++c)
            t.positions.push_back(centre + (c - 0.5 * (columns - 1)) * spacing * u + (r - 0.5 * (rows - 1)) * spacing * v);
    return t;
}

AssemblyTarget gridTarget(const Vec3& centre, const Vec3& spacing, int nx, int ny, int nz, double tolerance)
{
    AssemblyTarget t{"grid", "grid", {}, tolerance};
    for (int k = 0; k < nz; ++k)
        for (int j = 0; j < ny; ++j)
            for (int i = 0; i < nx; ++i)
                t.positions.push_back(centre + Vec3((i - 0.5 * (nx - 1)) * spacing.x(), (j - 0.5 * (ny - 1)) * spacing.y(),
                                                    (k - 0.5 * (nz - 1)) * spacing.z()));
    return t;
}

AssemblyTarget objectTarget(std::string name, std::vector<Vec3> positions, double tolerance)
{
    return AssemblyTarget{std::move(name), "object", std::move(positions), tolerance};
}

AssemblyTarget transformedTarget(const AssemblyTarget& target, const Vec3& axis, double angle, double scale, const Vec3& shift)
{
    AssemblyTarget t = target;
    const Vec3 c = target.centroid();
    const Eigen::Matrix3d R = axis.norm() > 0.0 ? Eigen::AngleAxisd(angle, axis.normalized()).toRotationMatrix() : Eigen::Matrix3d::Identity();
    for (Vec3& p : t.positions)
        p = c + scale * (R * (p - c)) + shift;
    return t;
}

std::vector<int> assignTargets(const std::vector<Vec3>& from, const std::vector<Vec3>& to)
{
    // The Hungarian method (Kuhn-Munkres with potentials) for n rows (particles) <= m columns (targets).
    const int n = static_cast<int>(from.size()), m = static_cast<int>(to.size());
    if (n == 0 || n > m)
        return {};
    const double inf = std::numeric_limits<double>::infinity();
    std::vector<double> u(n + 1, 0.0), v(m + 1, 0.0);
    std::vector<int> p(m + 1, 0), way(m + 1, 0);
    for (int i = 1; i <= n; ++i) {
        p[0] = i;
        int j0 = 0;
        std::vector<double> minv(m + 1, inf);
        std::vector<char> used(m + 1, 0);
        do {
            used[j0] = 1;
            const int i0 = p[j0];
            double delta = inf;
            int j1 = 0;
            for (int j = 1; j <= m; ++j)
                if (!used[j]) {
                    const double cost = (from[i0 - 1] - to[j - 1]).squaredNorm() - u[i0] - v[j];
                    if (cost < minv[j]) {
                        minv[j] = cost;
                        way[j] = j0;
                    }
                    if (minv[j] < delta) {
                        delta = minv[j];
                        j1 = j;
                    }
                }
            for (int j = 0; j <= m; ++j)
                if (used[j]) {
                    u[p[j]] += delta;
                    v[j] -= delta;
                } else {
                    minv[j] -= delta;
                }
            j0 = j1;
        } while (p[j0] != 0);
        do {
            const int j1 = way[j0];
            p[j0] = p[j1];
            j0 = j1;
        } while (j0);
    }
    std::vector<int> result(n, -1);
    for (int j = 1; j <= m; ++j)
        if (p[j] > 0)
            result[p[j] - 1] = j - 1;
    return result;
}

double radiatedPower(const std::vector<Vec3>& positions, const std::vector<Complex>& drive, double frequencyHz, const acoustics::Medium& medium)
{
    const double k = 2.0 * kPi * frequencyHz / medium.soundSpeed;
    double sum = 0.0;
    for (size_t i = 0; i < positions.size(); ++i)
        for (size_t j = 0; j < positions.size(); ++j) {
            const double x = k * (positions[i] - positions[j]).norm();
            const double sinc = x > 1e-12 ? std::sin(x) / x : 1.0;
            sum += (drive[i] * std::conj(drive[j])).real() * sinc;
        }
    return 2.0 * kPi / medium.impedance() * sum;
}

double TrapPlacement::worst() const
{
    double w = 0.0;
    for (double e : errors)
        w = e < 0.0 ? std::numeric_limits<double>::infinity() : std::max(w, e);
    return w;
}

json TrapPlacement::toJson() const
{
    json j = {{"targets", vecs(targets)}, {"errors", errors}};
    if (design)
        j["design"] = design->toJson();
    return j;
}

Result<TrapPlacement> findTrapsNear(const RadiationForceModel& model, const acoustics::FieldEvaluator& field, const std::vector<Vec3>& targets,
                                    const Vec3& gravity)
{
    using R = Result<TrapPlacement>;
    const double wavelength = 2.0 * kPi / model.wavenumber();
    TrapPlacement p;
    p.targets = targets;
    for (const Vec3& x : targets) {
        TrapSearchRegion region;
        region.lower = x - Vec3::Constant(wavelength / 6.0);
        region.upper = x + Vec3::Constant(wavelength / 6.0);
        region.spacing = wavelength / 20.0;
        auto search = findTraps(model, field, region, gravity);
        if (!search)
            return R::failure("finding the traps: " + search.message());
        double best = -1.0;
        for (const Trap& t : search.value().traps)
            if (best < 0.0 || (t.position - x).norm() < best)
                best = (t.position - x).norm();
        p.errors.push_back(best);
    }
    return p;
}

// --- the assembly run ------------------------------------------------------------------------------

Status AssemblySettings::validate() const
{
    if (Status s = setup.validate(); !s)
        return s;
    if (!(particle.radius > 0.0))
        return Status::failure("the assembly needs a particle radius");
    if (Status s = material.validate(); !s)
        return s;
    if (Status s = target.validate(particle.radius); !s)
        return s;
    if (reconfigured) {
        if (Status s = reconfigured->validate(particle.radius); !s)
            return s;
        if (reconfigured->positions.size() != target.positions.size())
            return Status::failure("the reconfigured arrangement must have as many positions as the target");
    }
    const size_t count = !initialPositions.empty() ? initialPositions.size() : static_cast<size_t>(particleCount > 0 ? particleCount : static_cast<int>(target.positions.size()));
    if (count > target.positions.size())
        return Status::failure("refused: " + std::to_string(count) + " particles for " + std::to_string(target.positions.size()) +
                               " target positions");
    if (initialPositions.empty())
        for (int a = 0; a < 3; ++a)
            if (!(cloudUpper[a] > cloudLower[a]))
                return Status::failure("the disordered start needs a cloud (its upper corner above its lower corner)");
    if (!(captureTime >= 0.0) || !(moveTime > 0.0) || !(holdTime > 0.0) || !(reconfigureTime >= 0.0) || !(rampDownTime >= 0.0) || !(offTime >= 0.0))
        return Status::failure("the program needs a positive move and hold time and non-negative other phases");
    if (!(updateRate > 0.0) || framesPerSecond < 10)
        return Status::failure("the program needs a positive update rate and at least 10 frames per second");
    if (startDraws < 1 || !(startSeparation >= 0.0) || !(captureReach >= 0.0) || !(relativeTolerance > 0.0 && relativeTolerance < 1e-2))
        return Status::failure("the start needs at least one draw and a non-negative separation and reach, and the run a relative "
                               "tolerance between 0 and 0.01");
    return Status::success();
}

json AssemblyMetrics::toJson() const
{
    return {{"particles", particles},
            {"radius", {{"mean", radiusMean}, {"spread", radiusSpread}, {"min", radiusMin}, {"max", radiusMax}}},
            {"targetErrors", targetErrors},
            {"meanError", meanError},
            {"largestError", largestError},
            {"placed", placed},
            {"assemblyTime", assemblyTime},
            {"arrivalTimes", arrivalTimes},
            {"assemblyOrder", assemblyOrder},
            {"collisions", collisions},
            {"wallCollisions", wallCollisions},
            {"lost", lost},
            {"trapping", {{"trapsFound", trapsFound}, {"weakestStiffness", weakestStiffness}, {"smallestHoldingRatio", smallestHoldingRatio},
                          {"smallestDepth", smallestDepth}}},
            {"field", {{"peakPressure", peakPressure}, {"energyDensity", energyDensity}}},
            {"largestRadiationForce", largestRadiationForce},
            {"controlEnergy", controlEnergy},
            {"peakRadiatedPower", peakRadiatedPower},
            {"dissipation", dissipation},
            {"geometricDeviation", geometricDeviation},
            {"reconfiguration", {{"done", reconfigured}, {"placed", reconfiguredPlaced}, {"largestError", reconfiguredLargestError},
                                 {"geometricDeviation", reconfiguredDeviation}}},
            {"stabilityAfterRemoval", {{"time", stabilityTime}, {"statement", stability}}}};
}

json AssemblyRun::toJson() const
{
    json j;
    j["format"] = "resonant.assembly-run";
    j["version"] = 1;
    j["label"] = "simulated";
    j["arrangement"] = label;
    j["target"] = settings.target.toJson();
    if (settings.reconfigured)
        j["reconfigured"] = settings.reconfigured->toJson();
    j["initial"] = vecs(initial);
    j["assignment"] = assignment;
    j["reassignment"] = reassignment;
    j["startDraw"] = startDraw;
    j["designs"] = designs;
    j["largestEquilibriumOffset"] = largestOffset;
    j["placement"] = {{"capture", capture.toJson()}, {"goal", goal.toJson()}, {"reconfigured", reconfiguredPlacement.toJson()}};
    j["phases"] = json::array();
    for (size_t p = 0; p < phases.size(); ++p)
        j["phases"].push_back({{"phase", phases[p].first}, {"start", phases[p].second},
                               {"energy", p < phaseEnergy.size() ? phaseEnergy[p] : 0.0}});
    j["removal"] = removal.toJson();
    j["metrics"] = metrics.toJson();
    j["assembled"] = assembled;
    j["verdict"] = verdict;
    if (run)
        j["run"] = run->toJson();
    j["assumptions"] = assumptions;
    return j;
}

Result<AssemblyRun> runAssembly(const AssemblySettings& settings, JobContext* context)
{
    using R = Result<AssemblyRun>;
    if (Status s = settings.validate(); !s)
        return R::failure(s.message());
    AssemblyRun out;
    out.settings = settings;
    const double a = settings.particle.radius;
    auto model = RadiationForceModel::create(settings.particle, settings.fluid, settings.setup.frequencyHz);
    if (!model)
        return R::failure(model.message());
    const double wavelength = 2.0 * kPi / model.value().wavenumber();
    const double tol = settings.target.tolerance;
    // The drive for traps at `at`: designed (warm-started from `warm` with the first design's reference
    // stiffness) or the balanced superposition of node traps.
    double referenceStiffness = settings.design.referenceStiffness;
    const auto driveFor = [&](const std::vector<Vec3>& at, const std::vector<Complex>* warm,
                              std::optional<DriveDesign>* summary) -> Result<std::vector<Complex>> {
        if (!settings.designDrives) {
            std::vector<TrapSpec> specs;
            for (const Vec3& x : at)
                specs.push_back(TrapSpec{x, settings.signature, settings.nodeNormal, 1.0});
            return programDrive(settings.setup, balanceTraps(settings.setup, specs));
        }
        DriveDesignOptions options = settings.design;
        options.referenceStiffness = referenceStiffness;
        if (warm)
            options.iterations = std::min(options.iterations, 60);
        auto d = designDrive(settings.setup, model.value(), at, settings.gravity, warm, options);
        if (!d)
            return Result<std::vector<Complex>>::failure(d.message());
        referenceStiffness = d.value().referenceStiffness;
        ++out.designs;
        for (size_t t = 0; t < at.size(); ++t)
            out.largestOffset = std::max(out.largestOffset, d.value().netForce[t].norm() / std::max(d.value().stiffness[t].minCoeff(), 1e-300));
        if (summary)
            *summary = d.value();
        return d.value().drive;
    };
    const auto placementOf = [&](const std::vector<Vec3>& at, const std::vector<Complex>& drive, const std::optional<DriveDesign>& summary)
        -> Result<TrapPlacement> {
        auto field = trappingField(settings.setup, drive);
        if (!field)
            return Result<TrapPlacement>::failure(field.message());
        auto p = findTrapsNear(model.value(), *field.value(), at, settings.gravity);
        if (p)
            p.value().design = summary;
        return p;
    };
    // 1. The disordered start, and 2. the traps that capture it.
    std::vector<Complex> captureDrive;
    const double reach = settings.captureReach > 0.0 ? settings.captureReach : wavelength / 8.0;
    if (!settings.initialPositions.empty()) {
        out.initial = settings.initialPositions;
        std::optional<DriveDesign> summary;
        auto d = driveFor(out.initial, nullptr, &summary);
        if (!d)
            return R::failure(d.message());
        captureDrive = d.value();
        auto p = placementOf(out.initial, captureDrive, summary);
        if (!p)
            return R::failure(p.message());
        out.capture = std::move(p.value());
    } else {
        const size_t count = static_cast<size_t>(settings.particleCount > 0 ? settings.particleCount : static_cast<int>(settings.target.positions.size()));
        const double separation = settings.startSeparation > 0.0 ? settings.startSeparation : 4.0 * a;
        std::mt19937 random(settings.seed);
        std::uniform_real_distribution<double> unit(0.0, 1.0);
        for (int draw = 1; draw <= settings.startDraws; ++draw) {
            if (isCancelled(context))
                return R::failure("cancelled");
            std::vector<Vec3> initial;
            for (int attempt = 0; initial.size() < count && attempt < 100000; ++attempt) {
                const Vec3 x = settings.cloudLower + (settings.cloudUpper - settings.cloudLower).cwiseProduct(Vec3(unit(random), unit(random), unit(random)));
                bool clear = true;
                for (const Vec3& y : initial)
                    clear = clear && (x - y).norm() >= separation;
                if (clear)
                    initial.push_back(x);
            }
            if (initial.size() < count)
                return R::failure("the cloud has no room for " + std::to_string(count) + " particles " + number(separation * 1e3) + " mm apart");
            referenceStiffness = settings.design.referenceStiffness;
            std::optional<DriveDesign> summary;
            auto d = driveFor(initial, nullptr, &summary);
            if (!d)
                return R::failure(d.message());
            auto p = placementOf(initial, d.value(), summary);
            if (!p)
                return R::failure(p.message());
            const bool captured = p.value().worst() <= reach;
            if (draw == 1 || captured || p.value().worst() < out.capture.worst()) {
                out.initial = initial;
                out.capture = std::move(p.value());
                captureDrive = d.value();
                out.startDraw = draw;
            }
            if (captured)
                break;
        }
    }
    const size_t n = out.initial.size();
    // The assignment of least travel, and of the reconfiguration from the targets reached.
    out.assignment = assignTargets(out.initial, settings.target.positions);
    std::vector<Vec3> goal(n), second(n);
    for (size_t i = 0; i < n; ++i)
        goal[i] = settings.target.positions[static_cast<size_t>(out.assignment[i])];
    if (settings.reconfigured) {
        out.reassignment = assignTargets(goal, settings.reconfigured->positions);
        for (size_t i = 0; i < n; ++i)
            second[i] = settings.reconfigured->positions[static_cast<size_t>(out.reassignment[i])];
    }
    // The schedule: one field per update while the traps move or the amplitude changes, one while they hold.
    FieldSchedule schedule;
    schedule.description = std::string(settings.designDrives ? "designed drives" : "balanced superposed traps") + " at " +
                           number(settings.updateRate) + " Hz updates";
    std::vector<Complex> drive = captureDrive;
    double clock = 0.0;
    const auto scaled = [](const std::vector<Complex>& d, double s) {
        std::vector<Complex> result(d.size());
        for (size_t e = 0; e < d.size(); ++e)
            result[e] = d[e] * s;
        return result;
    };
    const auto push = [&](double time, const std::vector<Complex>& d) -> Status {
        auto field = trappingField(settings.setup, d);
        if (!field)
            return Status::failure(field.message());
        schedule.times.push_back(time);
        schedule.fields.push_back(field.value());
        return Status::success();
    };
    // A phase: the traps from `from` to `to` (empty: held at `from`), the amplitude from a0 to a1.
    const auto add = [&](const std::string& name, double duration, const std::vector<Vec3>& from, const std::vector<Vec3>& to, double a0,
                         double a1) -> Status {
        if (!(duration > 0.0))
            return Status::success();
        out.phases.push_back({name, clock});
        const bool moving = !to.empty();
        const long updates = (moving || a0 != a1) ? std::max(1L, std::lround(duration * settings.updateRate)) : 1L;
        for (long u = 0; u < updates; ++u) {
            if (isCancelled(context))
                return Status::failure("cancelled");
            const double f = static_cast<double>(u) / static_cast<double>(updates);
            if (moving && u > 0) {
                std::vector<Vec3> at(n);
                for (size_t i = 0; i < n; ++i)
                    at[i] = (1.0 - f) * from[i] + f * to[i];
                auto d = driveFor(at, &drive, nullptr);
                if (!d)
                    return Status::failure(d.message());
                drive = d.value();
            }
            if (Status s = push(clock + f * duration, scaled(drive, a0 + f * (a1 - a0))); !s)
                return s;
        }
        clock += duration;
        return Status::success();
    };
    // Settles the traps at `at` (warm-started) and records how near they form.
    const auto settle = [&](const std::vector<Vec3>& at, TrapPlacement& placement) -> Status {
        std::optional<DriveDesign> summary;
        auto d = driveFor(at, &drive, &summary);
        if (!d)
            return Status::failure(d.message());
        drive = d.value();
        auto p = placementOf(at, drive, summary);
        if (!p)
            return Status::failure(p.message());
        placement = std::move(p.value());
        return Status::success();
    };
    Status built = add("capture", settings.captureTime, out.initial, {}, 1.0, 1.0);
    built = built ? add("move", settings.moveTime, out.initial, goal, 1.0, 1.0) : built;
    built = built ? settle(goal, out.goal) : built;
    built = built ? add("hold", settings.holdTime, goal, {}, 1.0, 1.0) : built;
    const std::vector<Vec3>& last = settings.reconfigured ? second : goal;
    if (settings.reconfigured) {
        built = built ? add("reconfigure", settings.reconfigureTime, goal, second, 1.0, 1.0) : built;
        built = built ? settle(second, out.reconfiguredPlacement) : built;
        built = built ? add("hold reconfigured", settings.holdTime, second, {}, 1.0, 1.0) : built;
    }
    built = built ? add("ramp down", settings.rampDownTime, last, {}, 1.0, 0.0) : built;
    built = built ? add("field off", settings.offTime, last, {}, 0.0, 0.0) : built;
    if (!built)
        return R::failure(built.message());
    const auto phaseStart = [&](const std::string& name) {
        for (const auto& [p, t] : out.phases)
            if (p == name)
                return t;
        return -1.0;
    };
    const double moveStart = phaseStart("move"), holdStart = phaseStart("hold");
    const double holdEnd = holdStart + settings.holdTime;
    const double finalHoldStart = settings.reconfigured ? phaseStart("hold reconfigured") : holdStart;
    const double finalHoldEnd = finalHoldStart + settings.holdTime;
    const double offStart = settings.offTime > 0.0 ? phaseStart("field off") : -1.0;

    // 3. The traps of the first field, near each particle.
    const auto trapNear = [&](const acoustics::FieldEvaluator& field, const Vec3& point, double halfWidth, Trap& found) {
        TrapSearchRegion region;
        region.lower = point - Vec3::Constant(halfWidth);
        region.upper = point + Vec3::Constant(halfWidth);
        region.spacing = wavelength / 40.0;
        auto search = findTraps(model.value(), field, region, settings.gravity);
        if (!search)
            return -1.0;
        double best = -1.0;
        for (const Trap& t : search.value().traps) {
            const double d = (t.position - point).norm();
            if (best < 0.0 || d < best) {
                best = d;
                found = t;
            }
        }
        return best;
    };
    const auto& firstField = *schedule.fields.front();
    for (size_t i = 0; i < n; ++i) {
        Trap t;
        const double d = trapNear(firstField, out.initial[i], std::max(3.0 * settings.target.tolerance, wavelength / 8.0), t);
        if (d >= 0.0)
            out.initialTraps.traps.push_back(t);
    }
    out.initialTraps.notes.push_back(std::to_string(out.initialTraps.traps.size()) + " of " + std::to_string(n) +
                                     " particles have a stable trap of the first field near them");

    // 4.-8. The particles through the whole program.
    ParticleRunSettings run;
    for (const Vec3& p : out.initial) {
        DynamicParticle d;
        d.particle = settings.particle;
        d.material = settings.material;
        d.position = p;
        run.particles.push_back(d);
    }
    run.fluid = settings.fluid;
    run.gravity = settings.gravity;
    run.regionLower = settings.regionLower;
    run.regionUpper = settings.regionUpper;
    run.duration = clock;
    run.relativeTolerance = settings.relativeTolerance;
    run.frames = std::max(2, static_cast<int>(std::lround(clock * settings.framesPerSecond)) + 1);
    if (settings.setup.wall)
        run.walls.push_back(ContactWall{*settings.setup.wall, acrylicWall()});
    auto result = runParticles(schedule, run, context);
    if (!result)
        return R::failure(result.message());
    out.run = std::make_shared<const ParticleRun>(std::move(result.value()));
    out.schedule = std::make_shared<const FieldSchedule>(schedule);  // the fields are shared, not copied
    const ParticleRun& r = *out.run;
    const auto frameAt = [&](double t) {
        size_t best = 0;
        for (size_t f = 0; f < r.times.size(); ++f)
            if (std::abs(r.times[f] - t) < std::abs(r.times[best] - t))
                best = f;
        return best;
    };
    const auto lostBy = [&](size_t i, size_t frame) { return r.lostAtFrame[i] >= 0 && static_cast<size_t>(r.lostAtFrame[i]) <= frame; };

    // The metrics.
    AssemblyMetrics& m = out.metrics;
    m.particles = static_cast<int>(n);
    m.radiusMean = m.radiusMin = m.radiusMax = a;  // one particle species
    m.radiusSpread = 0.0;
    const size_t holdFrame = frameAt(holdEnd);
    std::vector<Vec3> heldAt, heldGoal;
    for (size_t i = 0; i < n; ++i) {
        const double e = (r.positions[holdFrame][i] - goal[i]).norm();
        m.targetErrors.push_back(e);
        m.meanError += e / static_cast<double>(n);
        m.largestError = std::max(m.largestError, e);
        if (e <= tol && !lostBy(i, holdFrame))
            ++m.placed;
        if (!lostBy(i, holdFrame)) {
            heldAt.push_back(r.positions[holdFrame][i]);
            heldGoal.push_back(goal[i]);
        }
        // Arrival: from when the particle stays within the tolerance until the end of the hold.
        double arrival = -1.0;
        for (size_t f = holdFrame + 1; f-- > 0;) {
            if (r.times[f] < moveStart || (r.positions[f][i] - goal[i]).norm() > tol || lostBy(i, f))
                break;
            arrival = r.times[f] - moveStart;
        }
        m.arrivalTimes.push_back(arrival);
    }
    {
        std::vector<int> order;
        for (size_t i = 0; i < n; ++i)
            if (m.arrivalTimes[i] >= 0.0)
                order.push_back(static_cast<int>(i));
        std::sort(order.begin(), order.end(), [&](int x, int y) { return m.arrivalTimes[static_cast<size_t>(x)] < m.arrivalTimes[static_cast<size_t>(y)]; });
        for (int i : order)
            m.assemblyOrder.push_back(out.assignment[static_cast<size_t>(i)]);
    }
    m.collisions = r.collisions;
    m.wallCollisions = r.wallCollisions;
    const size_t rampFrame = frameAt(settings.reconfigured ? finalHoldEnd : holdEnd);
    for (size_t i = 0; i < n; ++i)
        m.lost += lostBy(i, rampFrame) ? 1 : 0;
    m.geometricDeviation = alignedDeviation(heldAt, heldGoal);
    if (m.placed == m.particles && m.lost == 0) {
        m.assemblyTime = 0.0;
        for (double t : m.arrivalTimes)
            m.assemblyTime = std::max(m.assemblyTime, t);
    }
    // Trapping stability and the field at the targets, from the holding field.
    const auto& holdField = *schedule.fields[schedule.indexAt(holdStart + 0.5 * settings.holdTime)];
    m.weakestStiffness = std::numeric_limits<double>::infinity();
    m.smallestHoldingRatio = std::numeric_limits<double>::infinity();
    m.smallestDepth = std::numeric_limits<double>::infinity();
    const double rho = settings.fluid.medium.density, c = settings.fluid.medium.soundSpeed;
    for (size_t i = 0; i < n; ++i) {
        Trap t;
        const double d = trapNear(holdField, goal[i], std::max(2.0 * tol, wavelength / 16.0), t);
        if (d >= 0.0 && d <= tol) {
            ++m.trapsFound;
            m.weakestStiffness = std::min(m.weakestStiffness, t.stiffnessValues.x());
            m.smallestHoldingRatio = std::min(m.smallestHoldingRatio, t.holdingRatio);
            m.smallestDepth = std::min(m.smallestDepth, t.depth);
        }
        const acoustics::FieldDerivatives fd = holdField.derivatives(goal[i]);
        const Eigen::Vector3cd v = acoustics::velocityFromGradient(fd.gradient, settings.setup.frequencyHz, settings.fluid.medium);
        m.peakPressure = std::max(m.peakPressure, std::abs(fd.pressure));
        m.energyDensity = std::max(m.energyDensity, std::norm(fd.pressure) / (4.0 * rho * c * c) + 0.25 * rho * v.squaredNorm());
    }
    if (m.trapsFound == 0)
        m.weakestStiffness = m.smallestHoldingRatio = m.smallestDepth = 0.0;
    for (size_t f = 0; f <= rampFrame && f < r.radiationForce.size(); ++f)
        for (double F : r.radiationForce[f])
            m.largestRadiationForce = std::max(m.largestRadiationForce, F);
    // Control energy: the radiated power of each field over the time it acts, and in each phase.
    const auto& sch = schedule;
    out.phaseEnergy.assign(out.phases.size(), 0.0);
    for (size_t k = 0; k < sch.fields.size(); ++k) {
        const double end = k + 1 < sch.times.size() ? sch.times[k + 1] : clock;
        std::vector<Vec3> positions;
        std::vector<Complex> amplitudes;
        for (const auto& s : sch.fields[k]->sources()) {
            positions.push_back(s.position);
            amplitudes.push_back(s.amplitude);
        }
        // With a rigid wall the sources and their images radiate into the half space: half the free power.
        const double power = radiatedPower(positions, amplitudes, settings.setup.frequencyHz, settings.setup.medium) * (settings.setup.wall ? 0.5 : 1.0);
        m.peakRadiatedPower = std::max(m.peakRadiatedPower, power);
        m.controlEnergy += power * (end - sch.times[k]);
        size_t phase = 0;
        while (phase + 1 < out.phases.size() && out.phases[phase + 1].second <= sch.times[k] + 1e-12)
            ++phase;
        if (!out.phases.empty())
            out.phaseEnergy[phase] += power * (end - sch.times[k]);
    }
    m.dissipation = r.ledger.dragDissipation + r.ledger.contactDissipation;
    // Reconfiguration.
    if (settings.reconfigured) {
        m.reconfigured = true;
        const size_t f = frameAt(finalHoldEnd);
        std::vector<Vec3> at, ref;
        for (size_t i = 0; i < n; ++i) {
            const double e = (r.positions[f][i] - second[i]).norm();
            m.reconfiguredLargestError = std::max(m.reconfiguredLargestError, e);
            if (e <= tol && !lostBy(i, f))
                ++m.reconfiguredPlaced;
            if (!lostBy(i, f)) {
                at.push_back(r.positions[f][i]);
                ref.push_back(second[i]);
            }
        }
        m.reconfiguredDeviation = alignedDeviation(at, ref);
    }
    // After the field is removed: when the arrangement leaves its tolerance (coupling/FieldRemoval).
    if (offStart >= 0.0) {
        out.removal = arrangementDecay(r, offStart, last, tol, std::vector<SmallParticle>(n, settings.particle), settings.fluid, settings.gravity);
        m.stabilityTime = out.removal.time;
        m.stability = out.removal.statement;
    } else {
        m.stability = "not computed: the program does not switch the field off";
        out.removal.label = "temporary (held by the field)";
        out.removal.statement = m.stability;
    }
    out.assembled = m.placed == m.particles && m.lost == 0;
    out.label = out.removal.label;
    out.verdict = out.assembled ? "assembled: " + std::to_string(m.placed) + " of " + std::to_string(m.particles) + " particles within " +
                                      number(tol * 1e3) + " mm of their targets after " + number(m.assemblyTime * 1e3) + " ms"
                                : "not assembled: " + std::to_string(m.placed) + " of " + std::to_string(m.particles) + " particles within " +
                                      number(tol * 1e3) + " mm of their targets at the end of the hold, " + std::to_string(m.lost) + " lost";
    out.assumptions = r.assumptions;
    out.assumptions.push_back(
        settings.designDrives
            ? "The program traps each particle where it is and moves the traps along straight lines to the targets of least total "
              "squared travel; at every update of the array the phase-only drive is designed for the traps' positions then (Gor'kov "
              "force balance with the buoyant weight and stiffness in every direction, limited-memory BFGS warm-started from the update "
              "before; " + std::to_string(out.designs) + " designs, the largest equilibrium offset |F + W| / k_min " +
              number(out.largestOffset * 1e3) + " mm)."
            : "The program traps each particle where it is and moves the traps along straight lines to the targets of least total "
              "squared travel; at every update the drive is the balanced phase-only superposition of node traps at the traps' "
              "positions (iterative backpropagation), not corrected.");
    if (out.startDraw > 0)
        out.assumptions.push_back("The disordered start was drawn " + std::to_string(out.startDraw) + " time(s) (seed " +
                                  std::to_string(settings.seed) + ") until every capture trap formed within " +
                                  number((settings.captureReach > 0.0 ? settings.captureReach : wavelength / 8.0) * 1e3) +
                                  " mm of its particle" +
                                  (out.capture.worst() <= (settings.captureReach > 0.0 ? settings.captureReach : wavelength / 8.0)
                                       ? ""
                                       : " - it never did; the draw whose worst capture trap was nearest was used") +
                                  ".");
    out.assumptions.push_back("Control energy: the acoustic power the ideal point sources radiate (mutual radiation included); the electrical "
                              "input and the transducers' losses are not modelled.");
    out.assumptions.push_back("Consolidation: none; no consolidation mechanism has a validated model (research-only in the frame of Prompt 41).");
    return out;
}

// --- VMA-1 ---------------------------------------------------------------------------------------

namespace {

// One attempt of the study: its target, turned an eighth of a turn about the vertical.
AssemblySettings vma1Attempt(const Vma1Settings& s, const TrappingSetup& setup, const std::string& name, const std::vector<Vec3>& positions)
{
    const double lambda = setup.medium.soundSpeed / setup.frequencyHz;
    AssemblySettings a;
    a.setup = setup;
    a.particle = expandedPolystyreneBead(0.5e-3);
    a.material = expandedPolystyreneContact();
    a.fluid = airCarrier();
    a.target = objectTarget(name, positions, s.tolerance);
    a.reconfigured = transformedTarget(a.target, Vec3::UnitZ(), 0.25 * kPi);
    a.reconfigured->name = name + ", turned an eighth of a turn about the vertical";
    a.particleCount = static_cast<int>(positions.size());
    // A disordered start the field can capture: beads three quarters of a wavelength apart (closer traps
    // merge) in a cloud around the cube, between its node planes.
    a.cloudLower = Vec3(-0.009, -0.009, -0.5 * lambda);
    a.cloudUpper = Vec3(0.009, 0.009, 0.5 * lambda);
    a.startSeparation = 0.75 * lambda;
    a.startDraws = 6;
    a.seed = s.seed;
    a.regionLower = Vec3(-0.016, -0.016, -0.015);
    a.regionUpper = Vec3(0.016, 0.016, 0.015);
    return a;
}

TrappingSetup vma1Setup(const Vma1Settings& s)
{
    return opposedArrays(40e3, airCarrier().medium, 0.06, s.elementsPerSide, 0.0105, s.amplitudePa);
}

std::vector<Vec3> vma1Corners(double side)
{
    std::vector<Vec3> corners;
    for (int k : {-1, 1})
        for (int j : {-1, 1})
            for (int i : {-1, 1})
                corners.emplace_back(0.5 * side * i, 0.5 * side * j, 0.5 * side * k);
    return corners;
}

}  // namespace

AssemblySettings vma1CubeSettings(const Vma1Settings& s)
{
    const TrappingSetup setup = vma1Setup(s);
    return vma1Attempt(s, setup, "cube (8 corners)", vma1Corners(setup.medium.soundSpeed / setup.frequencyHz));
}

Result<json> runVma1Study(const Vma1Settings& s, JobContext* context)
{
    using R = Result<json>;
    if (s.elementsPerSide < 2 || !(s.amplitudePa > 0.0) || !(s.tolerance > 0.0))
        return R::failure("VMA-1 needs at least 2 x 2 elements, a positive amplitude and a positive tolerance");
    const TrappingSetup setup = vma1Setup(s);
    const double lambda = setup.medium.soundSpeed / setup.frequencyHz;
    const std::vector<Vec3> corners = vma1Corners(lambda);  // two node planes a wavelength apart
    const auto pick = [&](std::initializer_list<int> which) {
        std::vector<Vec3> p;
        for (int w : which)
            p.push_back(corners[static_cast<size_t>(w)]);
        return p;
    };
    struct Attempt {
        std::string name;
        std::vector<Vec3> positions;
    };
    // The cube; the regular tetrahedron of alternate corners; a diagonal pair; one.
    const std::vector<Attempt> attempts = {{"cube (8 corners)", corners},
                                           {"tetrahedron (4 alternate corners)", pick({0, 3, 5, 6})},
                                           {"pair (2 opposite corners)", pick({0, 7})},
                                           {"single bead", pick({0})}};
    json study;
    study["study"] = "VMA-1";
    study["title"] = "Vibrational Matter Assembly: a small open lattice from expanded polystyrene beads in air";
    study["label"] = "simulated";
    study["fidelity"] = "Level 2 reduced-order (Prompt 40 stage 5)";
    const std::string n = std::to_string(s.elementsPerSide);
    study["setup"] = {{"arrays", "two " + n + " x " + n + " arrays of omnidirectional elements, 10.5 mm pitch, 60 mm apart, facing each other"},
                      {"frequencyHz", setup.frequencyHz},
                      {"amplitudePa", s.amplitudePa},
                      {"medium", setup.medium.name},
                      {"wavelength", lambda}};
    const SmallParticle bead = expandedPolystyreneBead(0.5e-3);
    study["particle"] = {{"name", bead.name}, {"radius", bead.radius}, {"density", bead.density}};
    study["attempts"] = json::array();
    std::optional<AssemblyRun> chosen;
    for (const Attempt& at : attempts) {
        if (isCancelled(context))
            return R::failure("cancelled");
        AssemblySettings a = vma1Attempt(s, setup, at.name, at.positions);
        auto run = runAssembly(a, context);
        if (!run)
            return R::failure(at.name + ": " + run.message());
        study["attempts"].push_back({{"target", at.name},
                                     {"particles", at.positions.size()},
                                     {"assembled", run.value().assembled},
                                     {"verdict", run.value().verdict},
                                     {"metrics", run.value().metrics.toJson()}});
        if (run.value().assembled) {
            chosen = std::move(run.value());
            break;
        }
    }
    if (!chosen) {
        study["result"] = {{"assembled", false}, {"statement", "no arrangement, down to a single bead, could be assembled under the model"}};
        return study;
    }
    const AssemblyRun& run = *chosen;
    const AssemblyMetrics& m = run.metrics;
    const int reduced = static_cast<int>(corners.size()) - m.particles;
    study["result"] = {{"assembled", true},
                       {"target", run.settings.target.name},
                       {"particles", m.particles},
                       {"reducedBy", reduced},
                       {"statement", reduced == 0 ? "the full lattice was assembled"
                                                  : "the full lattice could not be assembled under the model; the particle count was reduced to " +
                                                        std::to_string(m.particles) + " (" + run.settings.target.name + ")"}};
    // The ten steps of the request, every value from the run.
    const ParticleRun& r = *run.run;
    // The largest speed while the traps move to the targets.
    double moveStart = 0.0;
    for (const auto& [name, t] : run.phases)
        if (name == "move")
            moveStart = t;
    double fastest = 0.0;
    for (size_t f = 0; f < r.speed.size(); ++f)
        if (r.times[f] >= moveStart - 1e-12 && r.times[f] <= moveStart + run.settings.moveTime + 1e-12)
            for (double v : r.speed[f])
                fastest = std::max(fastest, v);
    json traps = json::array();
    for (const Trap& t : run.initialTraps.traps)
        traps.push_back({{"position", vec(t.position)}, {"stiffness", vec(t.stiffnessValues)}, {"holdingRatio", t.holdingRatio}, {"depth", t.depth}});
    std::vector<Vec3> finalPositions;
    const size_t last = r.positions.size() - 1;
    for (size_t i = 0; i < r.positions[last].size(); ++i)
        finalPositions.push_back(r.positions[last][i]);
    json steps = json::array();
    steps.push_back({{"step", 1}, {"name", "initial disordered particle distribution"}, {"positions", vecs(run.initial)}, {"seed", s.seed}});
    steps.push_back({{"step", 2}, {"name", "acoustic field generation"},
                     {"statement", "a trap at each particle: the phase-only drive designed for the traps' positions at every update "
                                   "(Gor'kov force balance with the buoyant weight, stiffness in every direction), " +
                                       std::to_string(setup.elementCount()) + " elements at " + number(setup.frequencyHz / 1e3) + " kHz"},
                     {"designs", run.designs}, {"largestEquilibriumOffset", run.largestOffset}});
    steps.push_back({{"step", 3}, {"name", "formation of stable trapping locations"}, {"traps", traps}});
    steps.push_back({{"step", 4}, {"name", "particle movement toward the intended positions"}, {"duration", run.settings.moveTime}, {"largestSpeed", fastest}});
    steps.push_back({{"step", 5}, {"name", "progressive assembly"}, {"arrivalTimes", m.arrivalTimes}, {"assemblyOrder", m.assemblyOrder},
                     {"assemblyTime", m.assemblyTime}});
    steps.push_back({{"step", 6}, {"name", "reconfiguration of the acoustic field"}, {"to", run.settings.reconfigured->name},
                     {"placed", m.reconfiguredPlaced}, {"largestError", m.reconfiguredLargestError}});
    steps.push_back({{"step", 7}, {"name", "final assembled geometry"}, {"geometricDeviation", m.reconfiguredDeviation}});
    steps.push_back({{"step", 8}, {"name", "removal of the acoustic field"}, {"rampDown", run.settings.rampDownTime}, {"off", run.settings.offTime}});
    const FabricationRecord record = fabricationRecord(run);
    steps.push_back({{"step", 9}, {"name", "stability assessment"}, {"statement", m.stability}, {"arrangement", run.label},
                     {"removal", run.removal.toJson()}});
    steps.push_back({{"step", 10}, {"name", "consolidation"}, {"mechanism", record.consolidation.mechanism},
                     {"statement", "not performed: " + record.consolidation.statement}});
    study["steps"] = steps;
    study["final"] = {{"positions at the end", vecs(finalPositions)}};
    study["metrics"] = m.toJson();
    study["answer"] = "The beads were assembled into a " + run.settings.target.name + " held by the field: a visually assembled pattern. "
                      "It is not a stable material structure: " + m.stability + ".";
    study["run"] = run.toJson();
    study["record"] = record.toJson();
    return study;
}

FabricationRecord fabricationRecord(const AssemblyRun& run)
{
    const AssemblySettings& s = run.settings;
    const ParticleRun& r = *run.run;
    FabricationRecord record;
    record.id = "assembly-" + s.target.name;
    record.name = "acoustic assembly of " + s.target.name;
    // Feedstock: stated values, the contrast factors derived from them.
    const SmallParticle& p = s.particle;
    const ContrastFactors cf = contrastFactors(p, s.fluid);
    const std::string basis = p.basis.empty() ? "stated (" + p.name + ")" : p.basis;
    const std::string derived = "derived from the stated density and compressibility (Gor'kov): f1 = 1 - kappa_p / kappa_f, "
                                "f2 = 2 (rho_p - rho_f) / (2 rho_p + rho_f)";
    record.feedstock.particleMaterial = p.name;
    record.feedstock.shape = p.aspectRatio == 1.0 ? "sphere" : "spheroid, aspect ratio " + number(p.aspectRatio);
    record.feedstock.count = static_cast<int>(run.initial.size());
    record.feedstock.particle = {
        {"radius", "m", p.radius, -1.0, EvidenceOrigin::Stated, basis + "; every particle the same (no size distribution)"},
        {"density", "kg/m^3", p.density, -1.0, EvidenceOrigin::Stated, basis},
        {"compressibility", "1/Pa", p.compressibility, -1.0, EvidenceOrigin::Stated, basis},
        {"f1", "1", cf.f1, -1.0, EvidenceOrigin::Stated, derived},
        {"f2", "1", cf.f2, -1.0, EvidenceOrigin::Stated, derived},
        {"contrast factor", "1", cf.phi, -1.0, EvidenceOrigin::Stated, "f1 / 3 + f2 / 2"},
        {"contact restitution", "1", s.material.restitution, -1.0, EvidenceOrigin::Stated, s.material.basis}};
    record.feedstock.carrier = s.fluid.medium.name.empty() ? "carrier fluid" : s.fluid.medium.name;
    record.feedstock.carrierValues = {
        {"carrier density", "kg/m^3", s.fluid.medium.density, -1.0, EvidenceOrigin::Stated, "acoustics::Medium " + record.feedstock.carrier},
        {"carrier sound speed", "m/s", s.fluid.medium.soundSpeed, -1.0, EvidenceOrigin::Stated, "acoustics::Medium " + record.feedstock.carrier},
        {"carrier viscosity", "Pa s", s.fluid.dynamicViscosity, -1.0, EvidenceOrigin::Stated, s.fluid.viscosityBasis}};
    // The field program: one step per phase.
    record.program.family = "acoustic";
    record.program.sources = std::to_string(s.setup.elementCount()) + " phased-array elements at " + number(s.setup.frequencyHz / 1e3) +
                             " kHz, " + (s.designDrives ? "the phase-only drive designed at every update" : "balanced superposed traps") +
                             ", " + number(s.updateRate) + " Hz updates";
    record.program.adapter = "coupling::runAssembly";
    record.program.reference = {{"format", "resonant.assembly-run"}, {"verdict", run.verdict}, {"seed", s.seed},
                                {"startDraw", run.startDraw}, {"designs", run.designs}};
    const double end = r.times.empty() ? 0.0 : r.times.back();
    const auto frameAt = [&](double t) {
        size_t f = 0;
        while (f + 1 < r.times.size() && r.times[f + 1] <= t + 1e-12)
            ++f;
        return f;
    };
    // The positions each phase aims at.
    std::vector<Vec3> goal(run.initial.size()), second(run.initial.size());
    for (size_t i = 0; i < run.initial.size(); ++i) {
        goal[i] = s.target.positions[static_cast<size_t>(run.assignment[i])];
        if (s.reconfigured && i < run.reassignment.size())
            second[i] = s.reconfigured->positions[static_cast<size_t>(run.reassignment[i])];
    }
    const std::string dynamics = "Gor'kov's radiation force on small spheres (coupling::RadiationForceModel) and the particle dynamics "
                                 "(coupling::runParticles, " + r.regime + ")";
    double finalHoldEnd = end;
    bool afterReconfigure = false;
    for (size_t k = 0; k < run.phases.size(); ++k) {
        const auto& [name, start] = run.phases[k];
        const double stop = k + 1 < run.phases.size() ? run.phases[k + 1].second : end;
        FieldProgramStep step;
        step.name = name;
        step.start = start;
        step.duration = stop - start;
        step.energy = k < run.phaseEnergy.size() ? run.phaseEnergy[k] : 0.0;
        step.validity = r.fidelity;
        const bool removal = name == "ramp down" || name == "field off";
        const bool moving = name == "move" || name == "reconfigure";
        afterReconfigure = afterReconfigure || name == "reconfigure";
        step.operation = removal ? "field removal" : moving ? "O1 transport" : "O2 positioning and spatial organization";
        step.model = removal ? "the particle dynamics with the field " + std::string(name == "ramp down" ? "ramped down" : "off") +
                                   " (buoyant weight, added mass, drag, contacts; coupling::runParticles)"
                             : dynamics;
        if (removal && finalHoldEnd == end)
            finalHoldEnd = start;
        const std::vector<Vec3>& aim = name == "capture" ? run.initial : afterReconfigure ? second : goal;
        const size_t f = frameAt(stop);
        int within = 0;
        double largest = 0.0, fastest = 0.0;
        for (size_t i = 0; i < aim.size(); ++i) {
            const bool lost = r.lostAtFrame[i] >= 0 && static_cast<size_t>(r.lostAtFrame[i]) <= f;
            const double e = (r.positions[f][i] - aim[i]).norm();
            largest = std::max(largest, e);
            within += !lost && e <= s.target.tolerance ? 1 : 0;
        }
        for (size_t g = frameAt(start); g <= f && g < r.speed.size(); ++g)
            for (double v : r.speed[g])
                fastest = std::max(fastest, v);
        step.results = {{"particlesWithinTolerance", within}, {"largestError", largest}, {"largestSpeed", fastest}};
        if (name == "field off")
            step.results["removal"] = run.removal.toJson();
        record.program.steps.push_back(step);
    }
    // Consolidation: none is modelled.
    record.consolidation = consolidationFor("none").value();
    // The final structure: where the particles are at the end of the last hold.
    const size_t f = frameAt(finalHoldEnd);
    for (size_t i = 0; i < run.initial.size(); ++i) {
        record.structure.geometry.push_back(r.positions[f][i]);
        record.structure.materials.push_back(p.name);
        record.structure.radii.push_back(r.radii[i]);
    }
    record.structure.packingNote = "not computed: the particles are held apart by the field, an open arrangement rather than a packing";
    record.structure.stability = run.removal;
    record.structure.label = run.removal.time < 0.0 && run.removal.computedTime > 0.0
                                 ? "arrangement that stays for the computed time without the field (not bonded: no consolidation is modelled)"
                                 : "temporary arrangement held by the field";
    record.structure.origin = EvidenceOrigin::Simulated;
    record.structure.provenance = "simulated by coupling::runAssembly (seed " + std::to_string(s.seed) + "): " + run.verdict;
    record.assumptions = run.assumptions;
    record.assumptions.push_back("The final structure is the particles' positions at the end of the last hold, before the field is reduced.");
    record.assumptions.push_back("After the field is removed the particles move independently: hydrodynamic interaction between them "
                                 "(faster sedimentation of a cluster, hindered settling), Brownian motion and convection are not modelled.");
    return record;
}

}  // namespace resonant::coupling
