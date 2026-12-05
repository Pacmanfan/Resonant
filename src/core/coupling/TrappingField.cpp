#include "coupling/TrappingField.h"

#include "acoustics/Propagation.h"
#include "coupling/ParticleDynamics.h"
#include "foundation/Units.h"
#include "simulation/JobPart.h"

#include <Eigen/Eigenvalues>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <sstream>

namespace resonant::coupling {
namespace {

constexpr double kPi = units::pi;
constexpr double kBoltzmann = 1.380649e-23;  // J/K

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

// Two unit vectors completing `n` to a right-handed frame; for n = +-z they are x and +-y.
void planeBasis(const Vec3& n, Vec3& u, Vec3& v)
{
    const Vec3 reference = std::abs(n.x()) < 0.9 ? Vec3::UnitX() : Vec3::UnitY();
    u = (reference - reference.dot(n) * n).normalized();
    v = n.cross(u);
}

}  // namespace

// --- arrays and walls ----------------------------------------------------------------------------

Status PhasedArray::validate() const
{
    if (rows < 1 || columns < 1)
        return Status::failure("the array '" + name + "' needs at least one row and one column");
    if (!(pitch > 0.0) || !std::isfinite(pitch))
        return Status::failure("the array '" + name + "' needs a positive pitch");
    if (!(amplitudePa >= 0.0) || !std::isfinite(amplitudePa))
        return Status::failure("the array '" + name + "' needs a finite, non-negative element amplitude");
    if (!(elementRadius > 0.0))
        return Status::failure("the array '" + name + "' needs a positive element radius (its near-source limit)");
    if (!finiteVec(centre) || !finiteVec(facing) || facing.norm() < 1e-12)
        return Status::failure("the array '" + name + "' needs a finite centre and a facing direction");
    return Status::success();
}

std::vector<Vec3> PhasedArray::elementPositions() const
{
    Vec3 u, v;
    planeBasis(facing.normalized(), u, v);
    std::vector<Vec3> p;
    p.reserve(static_cast<size_t>(rows * columns));
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < columns; ++c)
            p.push_back(centre + (c - 0.5 * (columns - 1)) * pitch * u + (r - 0.5 * (rows - 1)) * pitch * v);
    return p;
}

Status RigidPlane::validate() const
{
    if (!finiteVec(point) || !finiteVec(normal) || normal.norm() < 1e-12)
        return Status::failure("the rigid plane '" + name + "' needs a finite point and a normal");
    return Status::success();
}

double RigidPlane::distance(const Vec3& x) const
{
    return (x - point).dot(normal.normalized());
}

Vec3 RigidPlane::mirror(const Vec3& x) const
{
    return x - 2.0 * distance(x) * normal.normalized();
}

std::string toString(TrapSignature signature)
{
    return signature == TrapSignature::Focus ? "focus" : "node";
}

Status TrappingSetup::validate() const
{
    if (arrays.empty())
        return Status::failure("the trapping setup has no array");
    for (const PhasedArray& a : arrays)
        if (Status s = a.validate(); !s)
            return s;
    if (!(frequencyHz > 0.0) || !std::isfinite(frequencyHz))
        return Status::failure("the trapping setup needs a positive frequency");
    if (Status s = medium.validate(); !s)
        return s;
    if (wall) {
        if (Status s = wall->validate(); !s)
            return s;
        for (const PhasedArray& a : arrays)
            for (const Vec3& p : a.elementPositions())
                if (wall->distance(p) <= a.elementRadius)
                    return Status::failure("an element of '" + a.name + "' is not in the fluid in front of the wall '" + wall->name +
                                           "' (its images would be wrong)");
    }
    return Status::success();
}

double TrappingSetup::wavenumber() const
{
    return 2.0 * kPi * frequencyHz / medium.soundSpeed;
}

size_t TrappingSetup::elementCount() const
{
    size_t n = 0;
    for (const PhasedArray& a : arrays)
        n += static_cast<size_t>(a.rows * a.columns);
    return n;
}

std::vector<Vec3> TrappingSetup::elementPositions() const
{
    std::vector<Vec3> all;
    for (const PhasedArray& a : arrays) {
        const auto p = a.elementPositions();
        all.insert(all.end(), p.begin(), p.end());
    }
    return all;
}

TrappingSetup opposedArrays(double frequencyHz, const acoustics::Medium& medium, double separation, int elementsPerSide, double pitch,
                            double amplitudePa)
{
    TrappingSetup s;
    s.frequencyHz = frequencyHz;
    s.medium = medium;
    PhasedArray bottom;
    bottom.name = "bottom array";
    bottom.centre = Vec3(0.0, 0.0, -0.5 * separation);
    bottom.facing = Vec3::UnitZ();
    bottom.rows = bottom.columns = elementsPerSide;
    bottom.pitch = pitch;
    bottom.amplitudePa = amplitudePa;
    PhasedArray top = bottom;
    top.name = "top array";
    top.centre = Vec3(0.0, 0.0, 0.5 * separation);
    top.facing = -Vec3::UnitZ();
    s.arrays = {bottom, top};
    return s;
}

TrappingSetup airLevitatorSetup()
{
    return opposedArrays(40e3, airCarrier().medium, 0.06, 6, 0.0105, 1.5);
}

Result<std::vector<Complex>> programDrive(const TrappingSetup& setup, const std::vector<TrapSpec>& traps, double amplitudeScale)
{
    using R = Result<std::vector<Complex>>;
    if (Status s = setup.validate(); !s)
        return R::failure(s.message());
    if (traps.empty())
        return R::failure("a drive needs at least one trap");
    if (!(amplitudeScale >= 0.0) || !std::isfinite(amplitudeScale))
        return R::failure("the amplitude scale must be finite and non-negative");
    for (const TrapSpec& t : traps)
        if (!finiteVec(t.point) || !(t.weight > 0.0) || (t.signature == TrapSignature::Node && t.nodeNormal.norm() < 1e-12))
            return R::failure("a trap needs a finite point, a positive weight and, for a node, the normal of its plane");
    const double k = setup.wavenumber();
    std::vector<Complex> drive;
    drive.reserve(setup.elementCount());
    for (const PhasedArray& a : setup.arrays)
        for (const Vec3& p : a.elementPositions()) {
            // P = A exp(-j k r) / r: an element of phase k r + sigma arrives with phase sigma.
            Complex sum(0.0, 0.0);
            for (const TrapSpec& t : traps) {
                const double r = (p - t.point).norm();
                const double sigma = t.signature == TrapSignature::Node && (p - t.point).dot(t.nodeNormal) > 0.0 ? kPi : 0.0;
                sum += t.weight * std::polar(1.0, k * r + sigma);
            }
            const double phase = std::abs(sum) > 1e-12 ? std::arg(sum) : 0.0;
            drive.push_back(std::polar(a.amplitudePa * amplitudeScale, phase));
        }
    return drive;
}

Result<std::shared_ptr<const acoustics::FieldEvaluator>> trappingField(const TrappingSetup& setup, const std::vector<Complex>& drive)
{
    using R = Result<std::shared_ptr<const acoustics::FieldEvaluator>>;
    if (Status s = setup.validate(); !s)
        return R::failure(s.message());
    if (drive.size() != setup.elementCount())
        return R::failure("the drive has " + std::to_string(drive.size()) + " values for " + std::to_string(setup.elementCount()) +
                          " elements");
    std::vector<acoustics::PointSource> sources;
    size_t e = 0;
    for (const PhasedArray& a : setup.arrays) {
        const auto positions = a.elementPositions();
        for (size_t i = 0; i < positions.size(); ++i, ++e) {
            acoustics::PointSource s;
            s.elementIndex = static_cast<int>(i);
            s.label = a.name + " / element " + std::to_string(i);
            s.position = positions[i];
            s.forward = a.facing.normalized();
            s.frequencyHz = setup.frequencyHz;
            s.amplitude = drive[e];
            s.amplitudePa = std::abs(drive[e]);
            s.phaseRad = std::arg(drive[e]);
            s.radius = a.elementRadius;
            sources.push_back(s);
            if (setup.wall) {
                acoustics::PointSource image = s;
                image.label += " (image in " + setup.wall->name + ")";
                image.position = setup.wall->mirror(s.position);
                const Vec3 n = setup.wall->normal.normalized();
                image.forward = s.forward - 2.0 * s.forward.dot(n) * n;
                sources.push_back(image);
            }
        }
    }
    acoustics::PropagationOptions options;
    options.includeAttenuation = setup.attenuation;
    return std::shared_ptr<const acoustics::FieldEvaluator>(std::make_shared<acoustics::FieldEvaluator>(
        sources, setup.frequencyHz, setup.medium, std::make_shared<acoustics::FreeFieldModel>(options)));
}

// --- programs --------------------------------------------------------------------------------------

Status TrappingProgram::validate() const
{
    if (steps.empty())
        return Status::failure("the program has no step");
    if (!(updateRate > 0.0) || !std::isfinite(updateRate))
        return Status::failure("the program needs a positive update rate");
    for (size_t i = 0; i < steps.size(); ++i) {
        const ProgramStep& s = steps[i];
        if (!(s.duration > 0.0) || !std::isfinite(s.duration))
            return Status::failure("step " + std::to_string(i + 1) + " of the program needs a positive duration");
        if (s.from.empty())
            return Status::failure("step " + std::to_string(i + 1) + " of the program has no trap");
        if (!s.to.empty() && s.to.size() != s.from.size())
            return Status::failure("step " + std::to_string(i + 1) + " moves " + std::to_string(s.from.size()) + " traps to " +
                                   std::to_string(s.to.size()) + " places");
        if (!(s.amplitudeFrom >= 0.0) || !(s.amplitudeTo >= 0.0))
            return Status::failure("step " + std::to_string(i + 1) + " needs non-negative amplitudes");
    }
    return Status::success();
}

double TrappingProgram::duration() const
{
    double d = 0.0;
    for (const ProgramStep& s : steps)
        d += s.duration;
    return d;
}

Status FieldSchedule::validate() const
{
    if (fields.empty() || fields.size() != times.size())
        return Status::failure("the field schedule needs one start time per field");
    if (times.front() != 0.0)
        return Status::failure("the field schedule must start at t = 0");
    for (size_t i = 0; i < fields.size(); ++i) {
        if (!fields[i])
            return Status::failure("the field schedule has an empty field");
        if (i > 0 && !(times[i] > times[i - 1]))
            return Status::failure("the field schedule's times must increase");
        if (std::abs(fields[i]->frequencyHz() - fields.front()->frequencyHz()) > 1e-9 * fields.front()->frequencyHz())
            return Status::failure("every field of a schedule must have the same frequency");
    }
    return Status::success();
}

size_t FieldSchedule::indexAt(double t) const
{
    const auto it = std::upper_bound(times.begin(), times.end(), t);
    return it == times.begin() ? 0 : static_cast<size_t>(it - times.begin() - 1);
}

FieldSchedule constantField(std::shared_ptr<const acoustics::FieldEvaluator> field, std::string description)
{
    FieldSchedule s;
    s.times = {0.0};
    s.fields = {std::move(field)};
    s.description = std::move(description);
    return s;
}

Result<FieldSchedule> programSchedule(const TrappingSetup& setup, const TrappingProgram& program)
{
    using R = Result<FieldSchedule>;
    if (Status s = setup.validate(); !s)
        return R::failure(s.message());
    if (Status s = program.validate(); !s)
        return R::failure(s.message());
    const double interval = 1.0 / program.updateRate;
    FieldSchedule schedule;
    double start = 0.0;
    for (size_t i = 0; i < program.steps.size(); ++i) {
        const ProgramStep& step = program.steps[i];
        const long updates = std::max(1L, static_cast<long>(std::ceil(step.duration / interval - 1e-9)));
        const bool moving = !step.to.empty() || step.amplitudeFrom != step.amplitudeTo;
        for (long u = 0; u < (moving ? updates : 1L); ++u) {
            const double fraction = static_cast<double>(u) / static_cast<double>(updates);
            std::vector<TrapSpec> traps = step.from;
            if (!step.to.empty())
                for (size_t t = 0; t < traps.size(); ++t) {
                    traps[t].point = (1.0 - fraction) * step.from[t].point + fraction * step.to[t].point;
                    traps[t].weight = (1.0 - fraction) * step.from[t].weight + fraction * step.to[t].weight;
                }
            const double amplitude = (1.0 - fraction) * step.amplitudeFrom + fraction * step.amplitudeTo;
            auto drive = programDrive(setup, traps, amplitude);
            if (!drive)
                return R::failure(drive.message());
            auto field = trappingField(setup, drive.value());
            if (!field)
                return R::failure(field.message());
            schedule.times.push_back(start + fraction * step.duration);
            schedule.fields.push_back(field.value());
        }
        start += step.duration;
    }
    std::ostringstream d;
    d << program.steps.size() << " program step(s) over " << number(program.duration()) << " s, the array updated at "
      << number(program.updateRate) << " Hz (" << schedule.fields.size() << " fields)";
    schedule.description = d.str();
    return schedule;
}

// --- traps ---------------------------------------------------------------------------------------

nlohmann::json TrapSearch::toJson() const
{
    nlohmann::json j;
    j["format"] = "resonant.trap-search";
    j["version"] = 1;
    j["weight"] = {weight.x(), weight.y(), weight.z()};
    j["spacing"] = spacing;
    j["points"] = points;
    j["temperatureK"] = temperatureK;
    j["notes"] = notes;
    j["traps"] = nlohmann::json::array();
    for (const Trap& t : traps)
        j["traps"].push_back({{"position", {t.position.x(), t.position.y(), t.position.z()}},
                              {"potential", t.potential},
                              {"stiffness", {t.stiffnessValues.x(), t.stiffnessValues.y(), t.stiffnessValues.z()}},
                              {"naturalFrequencies", {t.naturalFrequencies.x(), t.naturalFrequencies.y(), t.naturalFrequencies.z()}},
                              {"depth", t.depth},
                              {"escape", t.escape},
                              {"holdingForce", t.holdingForce},
                              {"holdingRatio", t.holdingRatio},
                              {"escapeFlowSpeed", t.escapeFlowSpeed},
                              {"thermalRatio", t.thermalRatio}});
    return j;
}

Result<TrapSearch> findTraps(const RadiationForceModel& model, const acoustics::FieldEvaluator& field, const TrapSearchRegion& region,
                             const Vec3& gravity, double temperatureK, JobContext* context)
{
    using R = Result<TrapSearch>;
    if (Status s = model.accepts(field); !s)
        return R::failure(s.message());
    if (!finiteVec(region.lower) || !finiteVec(region.upper) || !finiteVec(gravity))
        return R::failure("the region and gravity must be finite");
    const double wavelength = 2.0 * kPi / model.wavenumber();
    const double h = region.spacing > 0.0 ? region.spacing : wavelength / 16.0;
    std::array<int, 3> n{};
    std::array<bool, 3> active{};
    int axes = 0;
    for (int a = 0; a < 3; ++a) {
        const double span = region.upper[a] - region.lower[a];
        if (span < 0.0)
            return R::failure("the region's upper corner must not lie below its lower corner");
        active[a] = span > 0.0;
        n[a] = active[a] ? std::max(3, static_cast<int>(std::lround(span / h)) + 1) : 1;
        axes += active[a] ? 1 : 0;
    }
    if (axes == 0)
        return R::failure("the region is a point: at least one axis must be searched");
    const long total = static_cast<long>(n[0]) * n[1] * n[2];
    if (total > region.maximumPoints)
        return R::failure("the region needs " + std::to_string(total) + " grid points (limit " + std::to_string(region.maximumPoints) +
                          "): use a smaller region or a coarser spacing");
    const SmallParticle& p = model.particle();
    const double fluidMass = model.fluid().medium.density * p.volume();
    const Vec3 weight = (p.mass() - fluidMass) * gravity;
    const double effectiveMass = p.mass() + 0.5 * fluidMass;
    const double gamma = stokesDragCoefficient(model.fluid(), p.radius);
    const auto totalPotential = [&](const RadiationSample& s) { return s.potential - weight.dot(s.point); };

    std::array<double, 3> step{};
    for (int a = 0; a < 3; ++a)
        step[a] = active[a] ? (region.upper[a] - region.lower[a]) / (n[a] - 1) : 0.0;
    const auto index = [&](int i, int j, int k) { return (static_cast<long>(k) * n[1] + j) * n[0] + i; };
    const auto pointOf = [&](int i, int j, int k) {
        return Vec3(region.lower.x() + i * step[0], region.lower.y() + j * step[1], region.lower.z() + k * step[2]);
    };
    std::vector<double> u(static_cast<size_t>(total));
    long invalid = 0;
    for (int k = 0; k < n[2]; ++k) {
        if (isCancelled(context))
            return R::failure("cancelled");
        for (int j = 0; j < n[1]; ++j)
            for (int i = 0; i < n[0]; ++i) {
                const RadiationSample s = model.sample(field, pointOf(i, j, k));
                const bool bad = s.nearSource || !s.exact;
                invalid += bad ? 1 : 0;
                u[static_cast<size_t>(index(i, j, k))] = bad ? std::numeric_limits<double>::infinity() : totalPotential(s);
            }
    }
    const auto onBoundary = [&](int i, int j, int k) {
        const std::array<int, 3> c{i, j, k};
        for (int a = 0; a < 3; ++a)
            if (active[a] && (c[a] == 0 || c[a] == n[a] - 1))
                return true;
        return false;
    };
    const auto forNeighbours = [&](int i, int j, int k, auto&& visit) {
        for (int dk = -1; dk <= 1; ++dk)
            for (int dj = -1; dj <= 1; ++dj)
                for (int di = -1; di <= 1; ++di) {
                    if (di == 0 && dj == 0 && dk == 0)
                        continue;
                    const int a = i + di, b = j + dj, c = k + dk;
                    if (a < 0 || b < 0 || c < 0 || a >= n[0] || b >= n[1] || c >= n[2])
                        continue;
                    visit(a, b, c);
                }
    };

    // The watershed: points in increasing order of the potential; each basin's depth is the level at
    // which it joins a deeper basin or the region's boundary (the outside, a basin of infinite depth).
    std::vector<long> order(static_cast<size_t>(total));
    std::iota(order.begin(), order.end(), 0L);
    std::sort(order.begin(), order.end(), [&](long a, long b) { return u[static_cast<size_t>(a)] < u[static_cast<size_t>(b)]; });
    std::vector<long> parent(static_cast<size_t>(total), -1);  // -1: not yet added
    std::vector<double> basinMinimum(static_cast<size_t>(total), 0.0), basinDepth(static_cast<size_t>(total), -1.0);
    std::vector<long> basinOf(static_cast<size_t>(total), -1);  // the basin founded at a point
    std::vector<int> basinEscape(static_cast<size_t>(total), 0);   // 1: another basin, 2: the region's boundary
    const long outside = total;  // a virtual root
    parent.push_back(outside);
    basinMinimum.push_back(-std::numeric_limits<double>::infinity());
    const auto find = [&](long x) {
        while (parent[static_cast<size_t>(x)] != x) {
            parent[static_cast<size_t>(x)] = parent[static_cast<size_t>(parent[static_cast<size_t>(x)])];
            x = parent[static_cast<size_t>(x)];
        }
        return x;
    };
    std::vector<long> founder(static_cast<size_t>(total) + 1, -1);  // root -> the grid point that founded the basin
    founder[static_cast<size_t>(outside)] = -1;
    const auto join = [&](long a, long b, double level, int how) {
        a = find(a);
        b = find(b);
        if (a == b)
            return;
        // The shallower basin (higher minimum) ends at this level.
        if (basinMinimum[static_cast<size_t>(a)] < basinMinimum[static_cast<size_t>(b)])
            std::swap(a, b);
        const long f = founder[static_cast<size_t>(a)];
        if (f >= 0 && basinDepth[static_cast<size_t>(f)] < 0.0) {
            basinDepth[static_cast<size_t>(f)] = level - basinMinimum[static_cast<size_t>(a)];
            basinEscape[static_cast<size_t>(f)] = how;
        }
        parent[static_cast<size_t>(a)] = b;
    };
    for (long o : order) {
        const double level = u[static_cast<size_t>(o)];
        if (!std::isfinite(level))
            break;
        const int i = static_cast<int>(o % n[0]), j = static_cast<int>((o / n[0]) % n[1]), k = static_cast<int>(o / (static_cast<long>(n[0]) * n[1]));
        parent[static_cast<size_t>(o)] = o;
        basinMinimum[static_cast<size_t>(o)] = level;
        founder[static_cast<size_t>(o)] = o;
        // The barrier is the point that joins two basins: inside the region, or on its edge.
        const int how = onBoundary(i, j, k) ? 2 : 1;
        forNeighbours(i, j, k, [&](int a, int b, int c) {
            const long q = index(a, b, c);
            if (parent[static_cast<size_t>(q)] >= 0)
                join(o, q, level, how);
        });
        if (how == 2)
            join(o, outside, level, 2);
    }

    // Grid minima away from the boundary, refined by Newton's method on the searched axes.
    TrapSearch out;
    out.weight = weight;
    out.spacing = h;
    out.points = total;
    out.searchedAxes = axes;
    out.temperatureK = temperatureK;
    if (invalid > 0)
        out.notes.push_back(std::to_string(invalid) + " grid point(s) inside a source's near-source limit were left out");
    Eigen::Matrix3d projector = Eigen::Matrix3d::Zero();
    for (int a = 0; a < 3; ++a)
        projector(a, a) = active[a] ? 1.0 : 0.0;
    long rejected = 0;
    for (int k = 0; k < n[2]; ++k)
        for (int j = 0; j < n[1]; ++j)
            for (int i = 0; i < n[0]; ++i) {
                if (onBoundary(i, j, k))
                    continue;
                const long o = index(i, j, k);
                const double value = u[static_cast<size_t>(o)];
                if (!std::isfinite(value))
                    continue;
                bool minimum = true;
                forNeighbours(i, j, k, [&](int a, int b, int c) {
                    if (u[static_cast<size_t>(index(a, b, c))] < value)
                        minimum = false;
                });
                if (!minimum)
                    continue;
                Vec3 x = pointOf(i, j, k);
                bool converged = false;
                Eigen::Matrix3d K;
                for (int iteration = 0; iteration < 40; ++iteration) {
                    const RadiationSample s = model.sample(field, x);
                    const Vec3 force = projector * (s.force + weight);
                    K = model.stiffness(field, x);
                    const Eigen::Matrix3d Kp = projector * K * projector + (Eigen::Matrix3d::Identity() - projector);
                    Vec3 dx = Kp.ldlt().solve(force);
                    const double limit = 0.5 * h;
                    if (dx.norm() > limit)
                        dx *= limit / dx.norm();
                    x += dx;
                    if (dx.norm() < 1e-10 * wavelength) {
                        converged = true;
                        break;
                    }
                }
                bool inside = true;
                for (int a = 0; a < 3; ++a)
                    if (active[a] && (x[a] <= region.lower[a] || x[a] >= region.upper[a]))
                        inside = false;
                K = model.stiffness(field, x);
                Eigen::SelfAdjointEigenSolver<Eigen::Matrix3d> eig(projector * K * projector);
                // The eigenvalues on the searched axes (the others are zero by the projection).
                std::vector<std::pair<double, Vec3>> modes;
                for (int m = 0; m < 3; ++m) {
                    const Vec3 v = eig.eigenvectors().col(m);
                    if ((projector * v).norm() > 0.5)
                        modes.push_back({eig.eigenvalues()(m), v});
                }
                std::sort(modes.begin(), modes.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
                const bool stable = !modes.empty() && modes.front().first > 0.0;
                if (!converged || !inside || !stable || static_cast<int>(modes.size()) != axes) {
                    ++rejected;
                    continue;
                }
                bool duplicate = false;
                for (const Trap& t : out.traps)
                    if ((t.position - x).norm() < 0.5 * h)
                        duplicate = true;
                if (duplicate)
                    continue;
                Trap t;
                t.position = x;
                const RadiationSample s = model.sample(field, x);
                t.radiationPotential = s.potential;
                t.potential = totalPotential(s);
                t.stiffness = K;
                for (size_t m = 0; m < modes.size(); ++m) {
                    t.stiffnessValues[static_cast<int>(m)] = modes[m].first;
                    t.axes.col(static_cast<int>(m)) = modes[m].second;
                    t.naturalFrequencies[static_cast<int>(m)] = std::sqrt(modes[m].first / effectiveMass) / (2.0 * kPi);
                    t.dampingRatios[static_cast<int>(m)] = gamma / (2.0 * std::sqrt(modes[m].first * effectiveMass));
                }
                t.gridIndex = static_cast<int>(o);
                // The basin's depth from the refined minimum.
                const double merge = basinDepth[static_cast<size_t>(o)] >= 0.0 ? basinMinimum[static_cast<size_t>(o)] + basinDepth[static_cast<size_t>(o)]
                                                                               : std::numeric_limits<double>::quiet_NaN();
                t.depth = std::isfinite(merge) ? merge - t.potential : 0.0;
                t.escape = basinEscape[static_cast<size_t>(o)] == 1 ? "over a saddle inside the region" : "through the region's edge";
                // Holding: the largest upward radiation force within half a wavelength below.
                if (weight.norm() > 0.0) {
                    const Vec3 up = -gravity.normalized();
                    double best = 0.0;
                    for (int q = 0; q <= 200; ++q) {
                        const Vec3 y = x - (0.5 * wavelength * q / 200.0) * up;
                        best = std::max(best, model.sample(field, y).force.dot(up));
                    }
                    t.holdingForce = best;
                    t.holdingRatio = best / weight.norm();
                }
                // Escape against a uniform flow along the weakest axis, either way.
                const Vec3 axis = t.axes.col(0);
                double escape = std::numeric_limits<double>::infinity();
                for (double sign : {1.0, -1.0}) {
                    double best = 0.0;
                    for (int q = 1; q <= 200; ++q) {
                        const Vec3 y = x + sign * (0.5 * wavelength * q / 200.0) * axis;
                        const double restoring = -(model.sample(field, y).force + weight).dot(sign * axis);
                        if (restoring < 0.0)
                            break;
                        best = std::max(best, restoring);
                    }
                    escape = std::min(escape, best);
                }
                t.escapeForce = escape;
                t.escapeFlowSpeed = terminalSpeed(model.fluid(), p.radius, escape);
                t.thermalRatio = t.depth / (kBoltzmann * temperatureK);
                t.thermalSpread = std::sqrt(kBoltzmann * temperatureK / t.stiffnessValues.x());
                out.traps.push_back(t);
            }
    if (rejected > 0)
        out.notes.push_back(std::to_string(rejected) +
                            " grid minimum(s) did not refine to a stable trap inside the region (a flat direction, an edge, or no convergence)");
    std::sort(out.traps.begin(), out.traps.end(), [](const Trap& a, const Trap& b) { return a.depth > b.depth; });
    out.notes.push_back("depth: the lowest barrier on a grid of " + number(h * 1e3) + " mm, to its resolution");
    return out;
}

}  // namespace resonant::coupling
