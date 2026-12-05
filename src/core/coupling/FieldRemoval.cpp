#include "coupling/FieldRemoval.h"

#include "acoustics/FieldEvaluator.h"
#include "acoustics/Propagation.h"
#include "foundation/Units.h"

#include <Eigen/SVD>

#include <algorithm>
#include <cmath>
#include <limits>
#include <sstream>

namespace resonant::coupling {
namespace {

constexpr double kPi = units::pi;

std::string number(double x, int precision = 4)
{
    std::ostringstream s;
    s.precision(precision);
    s << x;
    return s.str();
}

// The buoyant weight's magnitude along the direction of settling, and that direction's sign (+1 along
// gravity, -1 against it, 0 neutrally buoyant).
double buoyantWeight(const SmallParticle& particle, const CarrierFluid& fluid, double gravity, int* sign)
{
    const double excess = particle.mass() - fluid.medium.density * particle.volume();
    const bool neutral = std::abs(excess) <= 1e-12 * particle.mass();
    if (sign)
        *sign = neutral ? 0 : (excess > 0.0 ? 1 : -1);
    return neutral ? 0.0 : std::abs(excess) * gravity;
}

// The drag on a particle moving at speed v (signed) with the drag law of the dynamics.
double drag(const SmallParticle& particle, const CarrierFluid& fluid, double v)
{
    return stokesDragCoefficient(fluid, particle.radius) * dragCorrection(particleReynolds(fluid, particle.radius, std::abs(v))) * v;
}

// The distance along `u` from `x` to the sphere of radius `tolerance` about `target` (0 when outside).
double exitDistance(const Vec3& x, const Vec3& target, double tolerance, const Vec3& u)
{
    const Vec3 d = x - target;
    if (d.norm() >= tolerance)
        return 0.0;
    const double b = d.dot(u);
    return -b + std::sqrt(std::max(0.0, b * b - d.squaredNorm() + tolerance * tolerance));
}

}  // namespace

double alignedDeviation(const std::vector<Vec3>& points, const std::vector<Vec3>& reference, double* rotationAngle)
{
    const size_t n = std::min(points.size(), reference.size());
    if (n == 0)
        return 0.0;
    Vec3 cp = Vec3::Zero(), cr = Vec3::Zero();
    for (size_t i = 0; i < n; ++i) {
        cp += points[i];
        cr += reference[i];
    }
    cp /= static_cast<double>(n);
    cr /= static_cast<double>(n);
    Eigen::Matrix3d H = Eigen::Matrix3d::Zero();
    for (size_t i = 0; i < n; ++i)
        H += (points[i] - cp) * (reference[i] - cr).transpose();
    Eigen::JacobiSVD<Eigen::Matrix3d> svd(H, Eigen::ComputeFullU | Eigen::ComputeFullV);
    const double d = (svd.matrixV() * svd.matrixU().transpose()).determinant() < 0.0 ? -1.0 : 1.0;
    const Eigen::Matrix3d R = svd.matrixV() * Eigen::Vector3d(1.0, 1.0, d).asDiagonal() * svd.matrixU().transpose();
    double sum = 0.0;
    for (size_t i = 0; i < n; ++i)
        sum += (R * (points[i] - cp) - (reference[i] - cr)).squaredNorm();
    if (rotationAngle)
        *rotationAngle = std::acos(std::clamp((R.trace() - 1.0) / 2.0, -1.0, 1.0));
    return std::sqrt(sum / static_cast<double>(n));
}

double stokesSettlingSpeed(const SmallParticle& particle, const CarrierFluid& fluid, double gravity)
{
    return 2.0 * (particle.density - fluid.medium.density) * gravity * particle.radius * particle.radius / (9.0 * fluid.dynamicViscosity);
}

double terminalSettlingSpeed(const SmallParticle& particle, const CarrierFluid& fluid, double gravity)
{
    int sign = 0;
    const double W = buoyantWeight(particle, fluid, gravity, &sign);
    if (sign == 0)
        return 0.0;
    // drag(v) = W on [0, W / (6 pi mu a)]: the correction is at least 1, so the speed is at most Stokes's.
    double lo = 0.0, hi = W / stokesDragCoefficient(fluid, particle.radius);
    for (int i = 0; i < 200 && hi - lo > 1e-15 * hi; ++i) {
        const double mid = 0.5 * (lo + hi);
        (drag(particle, fluid, mid) < W ? lo : hi) = mid;
    }
    return sign * 0.5 * (lo + hi);
}

double oneDimensionalFallTime(const SmallParticle& particle, const CarrierFluid& fluid, double gravity, double distance, double v0, bool inertial,
                              double limit)
{
    if (!(distance > 0.0))
        return 0.0;
    int sign = 0;
    const double W = buoyantWeight(particle, fluid, gravity, &sign);
    const double vt = std::abs(terminalSettlingSpeed(particle, fluid, gravity));
    if (sign == 0 || !(vt > 0.0))
        return -1.0;
    if (!inertial) {
        const double t = distance / vt;
        return t <= limit ? t : -1.0;
    }
    // m_eff dv/dt = W - drag(v), fourth-order Runge-Kutta in steps of a fiftieth of the response time; once
    // at the terminal speed the rest is travelled at it.
    const double meff = particle.mass() + 0.5 * fluid.medium.density * particle.volume();
    const double tau = meff / stokesDragCoefficient(fluid, particle.radius);
    const double h = std::min(tau / 50.0, distance / vt / 200.0);
    const auto acc = [&](double v) { return (W - drag(particle, fluid, v)) / meff; };
    double z = 0.0, v = v0, t = 0.0;
    while (t < limit) {
        if (std::abs(v - vt) <= 1e-12 * vt && t > 5.0 * tau) {
            const double rest = t + (distance - z) / vt;
            return rest <= limit ? rest : -1.0;
        }
        const double k1 = acc(v), k2 = acc(v + 0.5 * h * k1), k3 = acc(v + 0.5 * h * k2), k4 = acc(v + h * k3);
        const double dz = h * (v + h / 6.0 * (k1 + k2 + k3));
        if (z + dz >= distance)
            return t + h * (distance - z) / dz;  // linear within the step
        z += dz;
        v += h / 6.0 * (k1 + 2.0 * k2 + 2.0 * k3 + k4);
        t += h;
    }
    return -1.0;
}

RemovalDecay arrangementDecay(const ParticleRun& run, double offTime, const std::vector<Vec3>& targets, double tolerance,
                              const std::vector<SmallParticle>& particles, const CarrierFluid& fluid, const Vec3& gravity)
{
    RemovalDecay d;
    d.regime = run.regime;
    const size_t n = std::min(targets.size(), run.radii.size());
    d.particleTimes.assign(n, -1.0);
    size_t f0 = 0;
    while (f0 < run.times.size() && run.times[f0] < offTime - 1e-12)
        ++f0;
    const double g = gravity.norm();
    const Vec3 down = g > 0.0 ? Vec3(gravity / g) : Vec3(-Vec3::UnitZ());
    const SmallParticle& first = particles.empty() ? SmallParticle{} : particles.front();
    int sign = 0;
    if (!particles.empty())
        buoyantWeight(first, fluid, g, &sign);
    d.mode = sign == 0 ? "neutrally buoyant" : sign < 0 ? "a rise (lighter than the carrier)"
                                             : (fluid.medium.density < 100.0 ? "a fall in air" : "sedimentation in a liquid");
    if (!particles.empty()) {
        d.settlingSpeed = stokesSettlingSpeed(first, fluid, g);
        d.terminalSpeed = terminalSettlingSpeed(first, fluid, g);
    }
    if (f0 >= run.times.size()) {
        d.statement = "not computed: the run does not continue after the field is off";
        d.label = "temporary (held by the field)";
        return d;
    }
    d.computedTime = run.times.back() - offTime;
    const auto lostBy = [&](size_t i, size_t f) { return run.lostAtFrame[i] >= 0 && static_cast<size_t>(run.lostAtFrame[i]) <= f; };
    size_t leaveFrame = run.times.size() - 1;
    bool left = false;
    for (size_t f = f0; f < run.times.size(); ++f) {
        for (size_t i = 0; i < n; ++i)
            if (d.particleTimes[i] < 0.0 && (lostBy(i, f) || (run.positions[f][i] - targets[i]).norm() > tolerance))
                d.particleTimes[i] = run.times[f] - offTime;
        if (!left)
            for (double t : d.particleTimes)
                if (t >= 0.0) {
                    left = true;
                    leaveFrame = f;
                    d.time = t;
                    break;
                }
    }
    // The one-dimensional reference for each particle, from where and how fast it was when the field went off.
    for (size_t i = 0; i < n && i < particles.size(); ++i) {
        int s = 0;
        buoyantWeight(particles[i], fluid, g, &s);
        if (s == 0)
            continue;
        const Vec3 u = s * down;
        const double t = oneDimensionalFallTime(particles[i], fluid, g, exitDistance(run.positions[f0][i], targets[i], tolerance, u),
                                                run.velocities[f0][i].dot(u), run.regime != "overdamped", std::max(1.0, 10.0 * d.computedTime));
        if (t >= 0.0 && (d.referenceTime < 0.0 || t < d.referenceTime))
            d.referenceTime = t;
    }
    std::vector<Vec3> at, ref;
    for (size_t i = 0; i < n; ++i)
        if (!lostBy(i, leaveFrame)) {
            at.push_back(run.positions[leaveFrame][i]);
            ref.push_back(targets[i]);
        }
    d.shapeDeviation = alignedDeviation(at, ref);
    const std::string reference = d.referenceTime >= 0.0 ? "; the one-dimensional reference " + number(d.referenceTime * 1e3) + " ms" : "";
    if (left) {
        d.label = "temporary (held by the field)";
        d.statement = "not stable without the field: the arrangement leaves its tolerance " + number(d.time * 1e3) +
                      " ms after the field is switched off (" + d.mode + reference + "), its shape then deviating by " +
                      number(d.shapeDeviation * 1e3) + " mm after the best rigid alignment: it was held by the field";
    } else {
        d.label = "stable for the computed time after the field is off (not bonded: no consolidation is modelled)";
        d.statement = "stays within its tolerance for the " + number(d.computedTime * 1e3) + " ms computed after the field is off" +
                      (d.referenceTime >= 0.0 ? ", although free it would leave after " + number(d.referenceTime * 1e3) +
                                                    " ms (" + d.mode + ", the one-dimensional reference): it rests on a support or another particle"
                                              : " (" + d.mode + ")") +
                      "; it is not bonded: no consolidation is modelled";
    }
    return d;
}

Status RemovalDecaySettings::validate() const
{
    if (particles.empty())
        return Status::failure("there are no particles");
    if (!targets.empty() && targets.size() != particles.size())
        return Status::failure("there are " + std::to_string(targets.size()) + " targets for " + std::to_string(particles.size()) + " particles");
    if (!(tolerance > 0.0))
        return Status::failure("the tolerance must be greater than zero");
    if (!(duration >= 0.0) || frames < 2)
        return Status::failure("the duration must not be negative and at least two frames are recorded");
    return Status::success();
}

Result<RemovalDecay> fieldRemovalDecay(const RemovalDecaySettings& settings, JobContext* context)
{
    using R = Result<RemovalDecay>;
    if (Status s = settings.validate(); !s)
        return R::failure(s.message());
    std::vector<Vec3> targets = settings.targets;
    std::vector<SmallParticle> particles;
    for (const DynamicParticle& p : settings.particles) {
        particles.push_back(p.particle);
        if (settings.targets.empty())
            targets.push_back(p.position);
    }
    const double g = settings.gravity.norm();
    const Vec3 down = g > 0.0 ? Vec3(settings.gravity / g) : Vec3(-Vec3::UnitZ());
    double duration = settings.duration;
    if (duration == 0.0) {
        double slowest = -1.0;
        for (size_t i = 0; i < particles.size(); ++i) {
            int s = 0;
            buoyantWeight(particles[i], settings.fluid, g, &s);
            if (s == 0)
                continue;
            const Vec3 u = s * down;
            const double t = oneDimensionalFallTime(particles[i], settings.fluid, g,
                                                    exitDistance(settings.particles[i].position, targets[i], settings.tolerance, u),
                                                    settings.particles[i].velocity.dot(u));
            slowest = std::max(slowest, t);
        }
        duration = slowest > 0.0 ? 2.0 * slowest : 1.0;
    }
    // No field: a field without sources (the radiation model needs a frequency; it exerts nothing).
    auto silent = std::make_shared<const acoustics::FieldEvaluator>(std::vector<acoustics::PointSource>{}, 40000.0, settings.fluid.medium,
                                                                   std::make_shared<acoustics::FreeFieldModel>());
    ParticleRunSettings run;
    run.particles = settings.particles;
    run.fluid = settings.fluid;
    run.gravity = settings.gravity;
    run.walls = settings.walls;
    run.regionLower = settings.regionLower;
    run.regionUpper = settings.regionUpper;
    run.duration = duration;
    run.frames = settings.frames;
    run.relativeTolerance = settings.relativeTolerance;
    run.checkFields = false;
    auto result = runParticles(constantField(silent, "the field removed"), run, context);
    if (!result)
        return R::failure(result.message());
    return arrangementDecay(result.value(), 0.0, targets, settings.tolerance, particles, settings.fluid, settings.gravity);
}

}  // namespace resonant::coupling
