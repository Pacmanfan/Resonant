#include "coupling/ParticleDynamics.h"

#include "foundation/Units.h"
#include "simulation/JobPart.h"

#include <Eigen/Eigenvalues>

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <mutex>
#include <sstream>

namespace resonant::coupling {
namespace {

constexpr double kPi = units::pi;
constexpr double kInfinity = std::numeric_limits<double>::infinity();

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

// The particle's constants for the run.
struct Body {
    double radius = 0.0, mass = 0.0, fluidMass = 0.0, effectiveMass = 0.0;
    double gamma = 0.0;          // 6 pi mu a
    double reynoldsPerSpeed = 0.0;
    Vec3 weight = Vec3::Zero();  // (m - m_f) g
    std::shared_ptr<RadiationForceModel> model;
};

double correctedDrag(const Body& b, double speed)
{
    return b.gamma * dragCorrection(b.reynoldsPerSpeed * speed);
}

// The overdamped velocity of a force: |F| = gamma s (1 + 0.15 (c s)^0.687), solved for s.
Vec3 overdampedVelocity(const Body& b, const Vec3& force)
{
    const double f = force.norm();
    if (!(f > 0.0))
        return Vec3::Zero();
    double s = f / b.gamma;  // Stokes: the root lies below
    for (int i = 0; i < 60; ++i) {
        const double re = b.reynoldsPerSpeed * s;
        const double g = b.gamma * s * dragCorrection(re) - f;
        const double dg = b.gamma * (1.0 + 0.15 * 1.687 * std::pow(re, 0.687));
        const double next = s - g / dg;
        if (std::abs(next - s) <= 1e-14 * s) {
            s = next;
            break;
        }
        s = std::max(next, 0.5 * s);
    }
    return force * (s / f);
}

}  // namespace

// --- drag ----------------------------------------------------------------------------------------

double particleReynolds(const CarrierFluid& fluid, double radius, double speed)
{
    return 2.0 * fluid.medium.density * std::abs(speed) * radius / fluid.dynamicViscosity;
}

double dragCorrection(double reynolds)
{
    return 1.0 + 0.15 * std::pow(std::max(reynolds, 0.0), 0.687);
}

double stokesDragCoefficient(const CarrierFluid& fluid, double radius)
{
    return 6.0 * kPi * fluid.dynamicViscosity * radius;
}

double terminalSpeed(const CarrierFluid& fluid, double radius, double force)
{
    Body b;
    b.radius = radius;
    b.gamma = stokesDragCoefficient(fluid, radius);
    b.reynoldsPerSpeed = particleReynolds(fluid, radius, 1.0);
    return overdampedVelocity(b, Vec3(force, 0.0, 0.0)).x();
}

// --- contact -------------------------------------------------------------------------------------

Status ContactMaterial::validate() const
{
    if (!(youngsModulus > 0.0) || !std::isfinite(youngsModulus))
        return Status::failure("the contact material '" + name + "' needs a positive Young's modulus");
    if (!(poissonRatio > -1.0 && poissonRatio < 0.5))
        return Status::failure("the contact material '" + name + "' needs a Poisson ratio in (-1, 0.5)");
    if (!(restitution > 0.0 && restitution <= 1.0))
        return Status::failure("the contact material '" + name + "' needs a coefficient of restitution in (0, 1]");
    return Status::success();
}

ContactMaterial expandedPolystyreneContact()
{
    return {"expanded polystyrene", 5e6, 0.1, 0.5,
            "nominal closed-cell foam, as the radiation model's bead; restitution 0.5 assumed (foams are lossy), not measured"};
}

ContactMaterial polystyreneContact()
{
    // E = rho c_l^2 (1 + nu) (1 - 2 nu) / (1 - nu) with rho 1050 kg/m^3, c_l 2350 m/s, nu 0.35.
    const double rho = 1050.0, cl = 2350.0, nu = 0.35;
    return {"polystyrene", rho * cl * cl * (1 + nu) * (1 - 2 * nu) / (1 - nu), nu, 0.8,
            "from the radiation model's polystyrene (c_l 2350 m/s, nu 0.35); restitution 0.8 assumed, not measured"};
}

ContactMaterial silicaContact()
{
    return {"fused silica", 73e9, 0.17, 0.9, "typical handbook values; restitution 0.9 assumed, not measured"};
}

ContactMaterial acrylicWall()
{
    return {"acrylic (PMMA)", 3.2e9, 0.35, 0.8, "typical handbook values; restitution 0.8 assumed, not measured"};
}

double tsujiRestitution(double alpha)
{
    // x'' = -max(0, x^1.5 + alpha x^0.25 x'), from x = 0 at x' = 1 until x returns to zero.
    const auto acceleration = [alpha](double x, double v) {
        if (x <= 0.0)
            return 0.0;
        return -std::max(0.0, std::pow(x, 1.5) + alpha * std::pow(x, 0.25) * v);
    };
    double x = 0.0, v = 1.0;
    const double h = 1e-4;
    for (long i = 0; i < 20000000; ++i) {
        const double k1x = v, k1v = acceleration(x, v);
        const double k2x = v + 0.5 * h * k1v, k2v = acceleration(x + 0.5 * h * k1x, v + 0.5 * h * k1v);
        const double k3x = v + 0.5 * h * k2v, k3v = acceleration(x + 0.5 * h * k2x, v + 0.5 * h * k2v);
        const double k4x = v + h * k3v, k4v = acceleration(x + h * k3x, v + h * k3v);
        const double xn = x + h / 6 * (k1x + 2 * k2x + 2 * k3x + k4x);
        const double vn = v + h / 6 * (k1v + 2 * k2v + 2 * k3v + k4v);
        if (i > 0 && xn <= 0.0 && vn < 0.0)
            return -vn;  // the force is zero at x = 0: the speed there is the exit speed
        x = xn;
        v = vn;
        if (v > -1e-12 && x <= 0.0)
            break;
    }
    return -v;
}

double tsujiAlpha(double restitution)
{
    if (restitution >= 1.0)
        return 0.0;
    static std::mutex mutex;
    static std::map<double, double> cache;
    {
        std::lock_guard<std::mutex> lock(mutex);
        if (auto it = cache.find(restitution); it != cache.end())
            return it->second;
    }
    double lo = 0.0, hi = 1.0;
    while (tsujiRestitution(hi) > restitution && hi < 1e3)
        hi *= 2.0;
    for (int i = 0; i < 60 && hi - lo > 1e-12 * hi; ++i) {
        const double mid = 0.5 * (lo + hi);
        (tsujiRestitution(mid) > restitution ? lo : hi) = mid;
    }
    const double alpha = 0.5 * (lo + hi);
    std::lock_guard<std::mutex> lock(mutex);
    cache[restitution] = alpha;
    return alpha;
}

HertzContact hertzContact(double radius1, double mass1, const ContactMaterial& material1, double radius2, double mass2,
                          const ContactMaterial& material2)
{
    HertzContact c;
    c.effectiveModulus = 1.0 / ((1 - material1.poissonRatio * material1.poissonRatio) / material1.youngsModulus +
                                (1 - material2.poissonRatio * material2.poissonRatio) / material2.youngsModulus);
    c.effectiveRadius = radius2 > 0.0 ? radius1 * radius2 / (radius1 + radius2) : radius1;
    c.reducedMass = mass2 > 0.0 ? mass1 * mass2 / (mass1 + mass2) : mass1;
    c.stiffness = 4.0 / 3.0 * c.effectiveModulus * std::sqrt(c.effectiveRadius);
    c.restitution = std::min(material1.restitution, material2.restitution);
    c.alpha = tsujiAlpha(c.restitution);
    c.damping = c.alpha * std::sqrt(c.reducedMass * c.stiffness);
    return c;
}

double hertzContactTime(const HertzContact& c, double speed)
{
    return 2.8682 * std::pow(c.reducedMass * c.reducedMass /
                                 (c.effectiveRadius * c.effectiveModulus * c.effectiveModulus * std::max(std::abs(speed), 1e-300)),
                             0.2);
}

double hertzMaximumOverlap(const HertzContact& c, double speed)
{
    return std::pow(15.0 * c.reducedMass * speed * speed / (16.0 * c.effectiveModulus * std::sqrt(c.effectiveRadius)), 0.4);
}

// --- the run -------------------------------------------------------------------------------------

std::string toString(ParticleRegime regime)
{
    switch (regime) {
    case ParticleRegime::Inertial:
        return "inertial";
    case ParticleRegime::Overdamped:
        return "overdamped";
    default:
        return "automatic";
    }
}

Status ParticleRunSettings::validate() const
{
    if (particles.empty())
        return Status::failure("the run has no particle");
    if (!(fluid.dynamicViscosity > 0.0))
        return Status::failure("the carrier fluid needs a positive viscosity");
    if (!(duration > 0.0) || !std::isfinite(duration))
        return Status::failure("the run needs a positive duration");
    if (frames < 2)
        return Status::failure("the run records at least two frames");
    if (!finiteVec(gravity) || !finiteVec(regionLower) || !finiteVec(regionUpper))
        return Status::failure("gravity and the region must be finite");
    for (int a = 0; a < 3; ++a)
        if (!(regionUpper[a] > regionLower[a]))
            return Status::failure("the region's upper corner must lie above its lower corner on every axis");
    if (!(overdampedLimit > 0.0 && overdampedLimit < 1.0))
        return Status::failure("the overdamped limit must lie in (0, 1)");
    if (!(relativeTolerance > 0.0 && relativeTolerance < 1e-2))
        return Status::failure("the relative tolerance must lie in (0, 0.01)");
    for (const ContactWall& w : walls) {
        if (Status s = w.plane.validate(); !s)
            return s;
        if (Status s = w.material.validate(); !s)
            return s;
    }
    for (size_t i = 0; i < particles.size(); ++i) {
        const DynamicParticle& p = particles[i];
        if (!(p.particle.radius > 0.0) || !(p.particle.density > 0.0))
            return Status::failure("particle " + std::to_string(i + 1) + " needs a positive radius and density");
        if (Status s = p.material.validate(); !s)
            return s;
        if (!finiteVec(p.position) || !finiteVec(p.velocity))
            return Status::failure("particle " + std::to_string(i + 1) + " needs a finite position and velocity");
        for (int a = 0; a < 3; ++a)
            if (p.position[a] <= regionLower[a] || p.position[a] >= regionUpper[a])
                return Status::failure("particle " + std::to_string(i + 1) + " starts outside the region");
        for (const ContactWall& w : walls)
            if (w.plane.distance(p.position) < p.particle.radius * (1 - 1e-9))
                return Status::failure("particle " + std::to_string(i + 1) + " starts inside the wall '" + w.plane.name + "'");
        for (size_t j = 0; j < i; ++j)
            if ((p.position - particles[j].position).norm() < (p.particle.radius + particles[j].particle.radius) * (1 - 1e-9))
                return Status::failure("particles " + std::to_string(j + 1) + " and " + std::to_string(i + 1) + " overlap at the start");
    }
    return Status::success();
}

nlohmann::json EnergyLedger::toJson() const
{
    return {{"kinetic", {kineticStart, kineticEnd}},
            {"radiationPotential", {radiationStart, radiationEnd}},
            {"gravitational", {gravityStart, gravityEnd}},
            {"contactElastic", {contactStart, contactEnd}},
            {"fieldWork", fieldWork},
            {"dragDissipation", dragDissipation},
            {"contactDissipation", contactDissipation},
            {"residual", residual},
            {"relativeResidual", relativeResidual}};
}

nlohmann::json ParticleRun::toJson() const
{
    nlohmann::json j;
    j["format"] = "resonant.particle-run";
    j["version"] = 1;
    j["label"] = "simulated";
    j["fidelity"] = fidelity;
    j["regime"] = regime;
    j["regimeReason"] = regimeReason;
    j["responseTime"] = responseTime;
    j["forceTimeScale"] = forceTimeScale;
    j["particles"] = radii.size();
    j["frames"] = times.size();
    j["duration"] = times.empty() ? 0.0 : times.back();
    j["collisions"] = collisions;
    j["wallCollisions"] = wallCollisions;
    j["largestReynolds"] = largestReynolds;
    j["largestOverlapRatio"] = largestOverlapRatio;
    j["fieldUpdates"] = fieldUpdates;
    j["lost"] = nlohmann::json::array();
    for (size_t i = 0; i < lostAtFrame.size(); ++i)
        if (lostAtFrame[i] >= 0)
            j["lost"].push_back({{"particle", i}, {"frame", lostAtFrame[i]}, {"reason", lostReason[i]}});
    j["ledger"] = ledger.toJson();
    j["integration"] = {{"method", diagnostics.method}, {"steps", diagnostics.steps}, {"rejected", diagnostics.rejected},
                        {"evaluations", diagnostics.evaluations}, {"warnings", diagnostics.warnings}};
    j["assumptions"] = assumptions;
    return j;
}

namespace {

struct Pair {
    size_t i = 0, j = 0;  // j == npos: a wall, index w
    size_t wall = 0;
    bool isWall = false;
    HertzContact contact;
};

}  // namespace

Result<ParticleRun> runParticles(const FieldSchedule& schedule, const ParticleRunSettings& settings, JobContext* context)
{
    using R = Result<ParticleRun>;
    if (Status s = schedule.validate(); !s)
        return R::failure(s.message());
    if (Status s = settings.validate(); !s)
        return R::failure(s.message());
    const size_t n = settings.particles.size();
    const double frequency = schedule.fields.front()->frequencyHz();

    // Each particle's constants and radiation model (refused outside its validity, RES-VMF-032).
    std::vector<Body> bodies(n);
    double minimumRadius = kInfinity;
    for (size_t i = 0; i < n; ++i) {
        const DynamicParticle& p = settings.particles[i];
        auto model = RadiationForceModel::create(p.particle, settings.fluid, frequency, settings.limits);
        if (!model)
            return R::failure("particle " + std::to_string(i + 1) + ": " + model.message());
        Body& b = bodies[i];
        b.model = std::make_shared<RadiationForceModel>(model.value());
        b.radius = p.particle.radius;
        b.mass = p.particle.mass();
        b.fluidMass = settings.fluid.medium.density * p.particle.volume();
        b.effectiveMass = b.mass + 0.5 * b.fluidMass;
        b.gamma = stokesDragCoefficient(settings.fluid, b.radius);
        b.reynoldsPerSpeed = particleReynolds(settings.fluid, b.radius, 1.0);
        b.weight = (b.mass - b.fluidMass) * settings.gravity;
        minimumRadius = std::min(minimumRadius, b.radius);
    }
    for (const auto& field : schedule.fields)
        if (Status s = bodies.front().model->accepts(*field); !s)
            return R::failure(s.message());
    if (settings.checkFields) {
        std::vector<Vec3> region;
        for (int a = 0; a <= 4; ++a)
            for (int b = 0; b <= 4; ++b)
                for (int c = 0; c <= 4; ++c)
                    region.push_back(settings.regionLower + (settings.regionUpper - settings.regionLower).cwiseProduct(Vec3(a, b, c) / 4.0));
        for (const DynamicParticle& p : settings.particles)
            region.push_back(p.position);
        // One check per distinct particle (the scattering estimate depends on it), on every field.
        std::vector<size_t> distinct;
        for (size_t i = 0; i < n; ++i) {
            bool seen = false;
            for (size_t j : distinct)
                seen = seen || (settings.particles[j].particle.radius == settings.particles[i].particle.radius &&
                                settings.particles[j].particle.density == settings.particles[i].particle.density &&
                                settings.particles[j].particle.compressibility == settings.particles[i].particle.compressibility);
            if (!seen)
                distinct.push_back(i);
        }
        for (size_t f = 0; f < schedule.fields.size(); ++f) {
            if (isCancelled(context))
                return R::failure("cancelled");
            // A field switched off exerts no force: there is nothing to check.
            bool silent = true;
            for (size_t q = 0; q < region.size() && silent; ++q) {
                const acoustics::FieldDerivatives d = schedule.fields[f]->derivatives(region[q]);
                silent = std::abs(d.pressure) == 0.0 && d.gradient.norm() == 0.0;
            }
            if (silent)
                continue;
            for (size_t i : distinct)
                if (Status s = bodies[i].model->checkRegion(*schedule.fields[f], region); !s)
                    return R::failure("field " + std::to_string(f + 1) + " of " + std::to_string(schedule.fields.size()) + ", particle " +
                                      std::to_string(i + 1) + ": " + s.message());
        }
    }

    // Contacts: every pair of particles and every particle with every wall.
    std::vector<Pair> pairs;
    for (size_t i = 0; i < n; ++i) {
        for (size_t j = i + 1; j < n; ++j) {
            Pair q;
            q.i = i;
            q.j = j;
            q.contact = hertzContact(bodies[i].radius, bodies[i].effectiveMass, settings.particles[i].material, bodies[j].radius,
                                     bodies[j].effectiveMass, settings.particles[j].material);
            pairs.push_back(q);
        }
        for (size_t w = 0; w < settings.walls.size(); ++w) {
            Pair q;
            q.i = i;
            q.wall = w;
            q.isWall = true;
            q.contact = hertzContact(bodies[i].radius, bodies[i].effectiveMass, settings.particles[i].material, 0.0, 0.0,
                                     settings.walls[w].material);
            pairs.push_back(q);
        }
    }
    const auto overlapOf = [&](const Pair& q, const std::vector<Vec3>& x, Vec3& normal) {
        if (q.isWall) {
            const RigidPlane& plane = settings.walls[q.wall].plane;
            normal = plane.normal.normalized();
            return bodies[q.i].radius - plane.distance(x[q.i]);
        }
        const Vec3 d = x[q.i] - x[q.j];
        const double distance = d.norm();
        normal = distance > 0.0 ? Vec3(d / distance) : Vec3(Vec3::UnitZ());
        return bodies[q.i].radius + bodies[q.j].radius - distance;
    };

    // The regime (section 4.5): the response time against the time over which the force changes.
    const auto& first = *schedule.fields.front();
    double responseTime = 0.0, ratio = 0.0, forceTime = kInfinity, oscillationTime = kInfinity;
    for (size_t i = 0; i < n; ++i) {
        const Body& b = bodies[i];
        const double tau = b.effectiveMass / b.gamma;
        const RadiationSample s = b.model->sample(first, settings.particles[i].position);
        const Eigen::Matrix3d K = b.model->stiffness(first, settings.particles[i].position);
        const double stiffness = std::max(K.cwiseAbs().rowwise().sum().maxCoeff(), 2.0 * b.model->wavenumber() * s.force.norm());
        double ti = stiffness > 0.0 ? b.gamma / stiffness : kInfinity;
        if (schedule.fields.size() > 1)
            for (size_t f = 1; f < schedule.times.size(); ++f)
                ti = std::min(ti, schedule.times[f] - schedule.times[f - 1]);
        ti = std::min(ti, settings.duration);
        responseTime = std::max(responseTime, tau);
        forceTime = std::min(forceTime, ti);
        ratio = std::max(ratio, tau / ti);
        if (stiffness > 0.0)
            oscillationTime = std::min(oscillationTime, 2.0 * kPi * std::sqrt(b.effectiveMass / stiffness));
    }
    const bool overdampedValid = ratio <= settings.overdampedLimit;
    if (settings.regime == ParticleRegime::Overdamped && !overdampedValid)
        return R::failure("refused: the overdamped limit is not valid here: the response time " + number(responseTime) +
                          " s is " + number(ratio) + " of the time over which the force changes (limit " + number(settings.overdampedLimit) + ")");
    const bool overdamped = settings.regime == ParticleRegime::Overdamped ||
                            (settings.regime == ParticleRegime::Automatic && overdampedValid);
    ParticleRun run;
    run.regime = overdamped ? "overdamped" : "inertial";
    run.responseTime = responseTime;
    run.forceTimeScale = forceTime;
    run.regimeReason = "the response time (m + m_a) / (6 pi mu a) is " + number(responseTime) + " s; the force changes over " +
                       number(forceTime) + " s; their ratio " + number(ratio) + (overdampedValid ? " is within" : " exceeds") +
                       " the overdamped limit " + number(settings.overdampedLimit) +
                       (settings.regime == ParticleRegime::Automatic ? "" : " (the regime was set: " + toString(settings.regime) + ")");

    // Scaled state: positions / L, velocities / V, energies / E.
    const double L = minimumRadius;
    double forceScale = 0.0;
    for (size_t i = 0; i < n; ++i)
        forceScale = std::max({forceScale, bodies[i].weight.norm(), bodies[i].model->sample(first, settings.particles[i].position).force.norm()});
    const double timeScale = std::min({settings.duration, std::isfinite(oscillationTime) ? oscillationTime : kInfinity, overdamped ? forceTime : kInfinity});
    const double V = L / timeScale;
    if (!(forceScale > 0.0))
        forceScale = bodies.front().effectiveMass * V / timeScale;
    const double E = forceScale * L;
    const size_t positionStates = 3 * n, velocityStates = overdamped ? 0 : 3 * n;
    // One drag accumulator per particle (the overdamped contact step replaces a moved particle's).
    const size_t dragState = positionStates + velocityStates, contactState = dragState + n;
    dynamics::Vector state(contactState + 1, 0.0);
    for (size_t i = 0; i < n; ++i)
        for (int a = 0; a < 3; ++a) {
            state[3 * i + a] = settings.particles[i].position[a] / L;
            if (!overdamped)
                state[positionStates + 3 * i + a] = settings.particles[i].velocity[a] / V;
        }
    std::vector<char> active(n, 1);
    run.lostAtFrame.assign(n, -1);
    run.lostReason.assign(n, "");
    run.radii.resize(n);
    for (size_t i = 0; i < n; ++i)
        run.radii[i] = bodies[i].radius;

    size_t fieldIndex = 0;
    const auto positionsOf = [&](const dynamics::Vector& x) {
        std::vector<Vec3> p(n);
        for (size_t i = 0; i < n; ++i)
            p[i] = L * Vec3(x[3 * i], x[3 * i + 1], x[3 * i + 2]);
        return p;
    };
    const auto velocitiesOf = [&](const dynamics::Vector& x) {
        std::vector<Vec3> v(n, Vec3::Zero());
        if (!overdamped)
            for (size_t i = 0; i < n; ++i)
                v[i] = V * Vec3(x[positionStates + 3 * i], x[positionStates + 3 * i + 1], x[positionStates + 3 * i + 2]);
        return v;
    };
    std::vector<Vec3> radiation(n);
    const auto rhs = [&](double, const dynamics::Vector& x, dynamics::Vector& dx) {
        std::fill(dx.begin(), dx.end(), 0.0);
        const std::vector<Vec3> p = positionsOf(x);
        const std::vector<Vec3> v = velocitiesOf(x);
        const auto& field = *schedule.fields[fieldIndex];
        std::vector<Vec3> force(n, Vec3::Zero());
        for (size_t i = 0; i < n; ++i)
            if (active[i]) {
                radiation[i] = bodies[i].model->sample(field, p[i]).force;
                force[i] = radiation[i] + bodies[i].weight;
            }
        double contact = 0.0;
        if (overdamped) {
            for (size_t i = 0; i < n; ++i) {
                if (!active[i])
                    continue;
                const Vec3 u = overdampedVelocity(bodies[i], force[i]);
                for (int a = 0; a < 3; ++a)
                    dx[3 * i + a] = u[a] / L;
                dx[dragState + i] = force[i].dot(u) / E;
            }
        } else {
            for (const Pair& q : pairs) {
                if (!active[q.i] || (!q.isWall && !active[q.j]))
                    continue;
                Vec3 normal;
                const double delta = overlapOf(q, p, normal);
                if (delta <= 0.0)
                    continue;
                const Vec3 relative = q.isWall ? v[q.i] : Vec3(v[q.i] - v[q.j]);
                const double rate = -relative.dot(normal);
                const double elastic = q.contact.stiffness * std::pow(delta, 1.5);
                const double f = std::max(0.0, elastic + q.contact.damping * std::pow(delta, 0.25) * rate);
                force[q.i] += f * normal;
                if (!q.isWall)
                    force[q.j] -= f * normal;
                contact += (f - elastic) * rate;
            }
            for (size_t i = 0; i < n; ++i) {
                if (!active[i])
                    continue;
                const double g = correctedDrag(bodies[i], v[i].norm());
                const Vec3 a = (force[i] - g * v[i]) / bodies[i].effectiveMass;
                for (int k = 0; k < 3; ++k) {
                    dx[3 * i + k] = v[i][k] / L;
                    dx[positionStates + 3 * i + k] = a[k] / V;
                }
                dx[dragState + i] = g * v[i].squaredNorm() / E;
            }
        }
        dx[contactState] = contact / E;
    };

    // Energies of the particles in a field at a state.
    const auto energies = [&](const dynamics::Vector& x, const acoustics::FieldEvaluator& field, double& kinetic, double& rad, double& grav,
                              double& elastic) {
        const std::vector<Vec3> p = positionsOf(x);
        const std::vector<Vec3> v = velocitiesOf(x);
        kinetic = rad = grav = elastic = 0.0;
        for (size_t i = 0; i < n; ++i) {
            if (!active[i])
                continue;
            kinetic += 0.5 * bodies[i].effectiveMass * v[i].squaredNorm();
            rad += bodies[i].model->sample(field, p[i]).potential;
            grav -= bodies[i].weight.dot(p[i]);
        }
        for (const Pair& q : pairs) {
            if (!active[q.i] || (!q.isWall && !active[q.j]))
                continue;
            Vec3 normal;
            const double delta = overlapOf(q, p, normal);
            if (delta > 0.0)
                elastic += 0.4 * q.contact.stiffness * std::pow(delta, 2.5);
        }
    };
    EnergyLedger& ledger = run.ledger;
    energies(state, first, ledger.kineticStart, ledger.radiationStart, ledger.gravityStart, ledger.contactStart);
    double lostKinetic = 0.0, lostRadiation = 0.0, lostGravity = 0.0;

    std::vector<char> touching(pairs.size(), 0);
    const auto countContacts = [&](const std::vector<Vec3>& p, bool count) {
        for (size_t c = 0; c < pairs.size(); ++c) {
            const Pair& q = pairs[c];
            Vec3 normal;
            const bool now = active[q.i] && (q.isWall || active[q.j]) && overlapOf(q, p, normal) > 0.0;
            if (now) {
                const double smaller = q.isWall ? bodies[q.i].radius : std::min(bodies[q.i].radius, bodies[q.j].radius);
                run.largestOverlapRatio = std::max(run.largestOverlapRatio, overlapOf(q, p, normal) / smaller);
            }
            if (count && now && !touching[c])
                ++(q.isWall ? run.wallCollisions : run.collisions);
            touching[c] = now;
        }
    };
    countContacts(positionsOf(state), false);

    // The overdamped contacts: an implicit (backward Euler) step of the elastic contact forces over dt,
    // the normals fixed, by nonlinear Gauss-Seidel on the contact forces. `moved` marks the particles shifted.
    const auto resolveContacts = [&](dynamics::Vector& x, double dt, std::vector<char>& moved) {
        for (int outer = 0; outer < 20; ++outer) {
            std::vector<Vec3> p = positionsOf(x);
            std::vector<size_t> list;
            std::vector<Vec3> normals;
            std::vector<double> overlaps;
            for (size_t c = 0; c < pairs.size(); ++c) {
                const Pair& q = pairs[c];
                if (!active[q.i] || (!q.isWall && !active[q.j]))
                    continue;
                Vec3 normal;
                const double delta = overlapOf(q, p, normal);
                if (delta > 1e-12 * minimumRadius) {
                    list.push_back(c);
                    normals.push_back(normal);
                    overlaps.push_back(delta);
                }
            }
            if (list.empty())
                return;
            std::vector<double> mobility(n);
            for (size_t i = 0; i < n; ++i)
                mobility[i] = dt / bodies[i].gamma;
            std::vector<double> lambda(list.size(), 0.0);
            std::vector<Vec3> shift(n, Vec3::Zero());
            for (int sweep = 0; sweep < 500; ++sweep) {
                double change = 0.0, largest = 0.0;
                for (size_t c = 0; c < list.size(); ++c) {
                    const Pair& q = pairs[list[c]];
                    const Vec3& nrm = normals[c];
                    // The overlap with this contact's force removed: D, then delta = D - m lambda.
                    const double mi = mobility[q.i], mj = q.isWall ? 0.0 : mobility[q.j];
                    const Vec3 si = shift[q.i] - mi * lambda[c] * nrm;
                    const Vec3 sj = q.isWall ? Vec3(Vec3::Zero()) : Vec3(shift[q.j] + mj * lambda[c] * nrm);
                    const double D = overlaps[c] - (si - sj).dot(nrm);
                    const double m = mi + mj;
                    double value = 0.0;
                    if (D > 0.0) {
                        double lo = 0.0, hi = D / m;
                        for (int it = 0; it < 200 && hi - lo > 1e-15 * hi; ++it) {
                            const double mid = 0.5 * (lo + hi);
                            (mid - q.contact.stiffness * std::pow(std::max(D - m * mid, 0.0), 1.5) < 0.0 ? lo : hi) = mid;
                        }
                        value = 0.5 * (lo + hi);
                    }
                    change = std::max(change, std::abs(value - lambda[c]));
                    largest = std::max(largest, value);
                    shift[q.i] = si + mi * value * nrm;
                    if (!q.isWall)
                        shift[q.j] = sj - mj * value * nrm;
                    lambda[c] = value;
                }
                if (change <= 1e-10 * largest)
                    break;
            }
            for (size_t i = 0; i < n; ++i) {
                if (!active[i] || shift[i].isZero())
                    continue;
                moved[i] = 1;
                for (int a = 0; a < 3; ++a)
                    x[3 * i + a] += shift[i][a] / L;
            }
            // Again if the shifts made new overlaps.
            bool newOverlap = false;
            p = positionsOf(x);
            for (size_t c = 0; c < pairs.size() && !newOverlap; ++c) {
                const Pair& q = pairs[c];
                if (!active[q.i] || (!q.isWall && !active[q.j]))
                    continue;
                if (std::find(list.begin(), list.end(), c) != list.end())
                    continue;
                Vec3 normal;
                newOverlap = overlapOf(q, p, normal) > 1e-6 * minimumRadius;
            }
            if (!newOverlap)
                return;
        }
    };

    dynamics::IntegrationOptions options;
    options.method = dynamics::Method::DormandPrince45;
    options.relativeTolerance = settings.relativeTolerance;
    options.absoluteTolerance = settings.relativeTolerance;
    dynamics::Integrator integrator(options);

    const auto record = [&](double t, const dynamics::Vector& x) {
        run.times.push_back(t);
        const std::vector<Vec3> p = positionsOf(x);
        std::vector<Vec3> v = velocitiesOf(x);
        if (overdamped) {
            dynamics::Vector dx(x.size());
            rhs(t, x, dx);
            for (size_t i = 0; i < n; ++i)
                v[i] = active[i] ? Vec3(L * Vec3(dx[3 * i], dx[3 * i + 1], dx[3 * i + 2])) : Vec3(Vec3::Zero());
        }
        std::vector<double> f(n), s(n);
        for (size_t i = 0; i < n; ++i) {
            f[i] = active[i] ? bodies[i].model->sample(*schedule.fields[fieldIndex], p[i]).force.norm() : 0.0;
            s[i] = v[i].norm();
            if (active[i])
                run.largestReynolds = std::max(run.largestReynolds, bodies[i].reynoldsPerSpeed * s[i]);
        }
        // Lost particles stay where they were lost.
        std::vector<Vec3> shown = p;
        for (size_t i = 0; i < n; ++i)
            if (!active[i] && run.lostAtFrame[i] >= 0 && run.lostAtFrame[i] < static_cast<int>(run.positions.size()))
                shown[i] = run.positions[static_cast<size_t>(run.lostAtFrame[i])][i];
        run.positions.push_back(shown);
        run.velocities.push_back(v);
        run.radiationForce.push_back(f);
        run.speed.push_back(s);
    };
    record(0.0, state);

    double t = 0.0;
    size_t nextFrame = 1;
    const double frameInterval = settings.duration / (settings.frames - 1);
    while (nextFrame < static_cast<size_t>(settings.frames)) {
        if (isCancelled(context))
            return R::failure("cancelled");
        const double frameTime = nextFrame * frameInterval;
        const double updateTime = fieldIndex + 1 < schedule.times.size() ? schedule.times[fieldIndex + 1] : kInfinity;
        const double eventTime = std::min(frameTime, updateTime);
        // The sub-interval: no particle moves more than a twentieth of its radius, and a collision spans
        // several sub-intervals.
        const std::vector<Vec3> p = positionsOf(state);
        std::vector<Vec3> v = velocitiesOf(state);
        if (overdamped) {
            dynamics::Vector dx(state.size());
            rhs(t, state, dx);
            for (size_t i = 0; i < n; ++i)
                v[i] = L * Vec3(dx[3 * i], dx[3 * i + 1], dx[3 * i + 2]);
        }
        double vmax = 0.0;
        for (size_t i = 0; i < n; ++i)
            if (active[i])
                vmax = std::max(vmax, v[i].norm());
        double dt = eventTime - t;
        if (vmax > 0.0)
            dt = std::min(dt, (overdamped ? 0.01 : 0.05) * minimumRadius / vmax);
        if (!overdamped && std::isfinite(oscillationTime))
            dt = std::min(dt, oscillationTime / 8.0);
        if (!overdamped)
            for (const Pair& q : pairs) {
                if (!active[q.i] || (!q.isWall && !active[q.j]))
                    continue;
                Vec3 normal;
                const double delta = overlapOf(q, p, normal);
                const Vec3 relative = q.isWall ? v[q.i] : Vec3(v[q.i] - v[q.j]);
                const double approach = std::max(0.0, -relative.dot(normal));
                const double gap = -delta;
                // An approaching pair: short enough sub-intervals that its contact begins at the end of one (it is
                // counted there); a pair in contact is left to the adaptive steps.
                if (delta <= 0.0 && approach > 0.0 && gap < 2.0 * approach * dt) {
                    const double tc = hertzContactTime(q.contact, approach);
                    dt = std::min(dt, std::max(tc / 8.0, 0.5 * gap / approach));
                }
            }
        dt = std::max(dt, 1e-12 * settings.duration);
        double tEnd = t + dt;
        if (eventTime - tEnd < 1e-9 * dt)
            tEnd = eventTime;
        const std::vector<Vec3> before = positionsOf(state);
        std::vector<double> dragBefore(n);
        for (size_t i = 0; i < n; ++i)
            dragBefore[i] = state[dragState + i];
        const double tStart = t;
        if (Status s = integrator.advance(rhs, t, state, tEnd); !s)
            return R::failure("the integration failed at t = " + number(t) + " s: " + s.message());
        dt = tEnd - tStart;  // the interval just integrated
        t = tEnd;
        if (overdamped) {
            // A particle the contact step moved dissipates the drag of its net motion over the interval: the
            // constrained motion's, not the free step's (which the contact undoes).
            std::vector<char> moved(n, 0);
            resolveContacts(state, dt, moved);
            const std::vector<Vec3> after = positionsOf(state);
            for (size_t i = 0; i < n; ++i)
                if (moved[i]) {
                    const double speed = (after[i] - before[i]).norm() / dt;
                    state[dragState + i] = dragBefore[i] + correctedDrag(bodies[i], speed) * speed * speed * dt / E;
                }
        }
        // Lost particles: out of the region, or inside a source's near-source limit.
        {
            const std::vector<Vec3> q = positionsOf(state);
            const std::vector<Vec3> u = velocitiesOf(state);
            for (size_t i = 0; i < n; ++i) {
                if (!active[i])
                    continue;
                std::string reason;
                for (int a = 0; a < 3; ++a)
                    if (q[i][a] <= settings.regionLower[a] || q[i][a] >= settings.regionUpper[a])
                        reason = "left the region";
                const RadiationSample s = bodies[i].model->sample(*schedule.fields[fieldIndex], q[i]);
                if (reason.empty() && s.nearSource)
                    reason = "entered a source's near-source limit, where the point-source model is not valid";
                if (reason.empty())
                    continue;
                lostKinetic += 0.5 * bodies[i].effectiveMass * u[i].squaredNorm();
                lostRadiation += s.potential;
                lostGravity -= bodies[i].weight.dot(q[i]);
                active[i] = 0;
                run.lostAtFrame[i] = static_cast<int>(run.positions.size()) - 1;
                run.lostReason[i] = reason + " at t = " + number(t) + " s";
            }
            countContacts(q, true);
            if (!overdamped)
                for (size_t i = 0; i < n; ++i)
                    if (active[i] && bodies[i].reynoldsPerSpeed * u[i].norm() > kMaximumReynolds)
                        return R::failure("refused: particle " + std::to_string(i + 1) + " reached a Reynolds number of " +
                                          number(bodies[i].reynoldsPerSpeed * u[i].norm()) + " at t = " + number(t) +
                                          " s, beyond the drag law's range (" + number(kMaximumReynolds) + ")");
        }
        // The field's update: its work on the particles where they are.
        if (t >= updateTime) {
            const std::vector<Vec3> q = positionsOf(state);
            for (size_t i = 0; i < n; ++i)
                if (active[i])
                    ledger.fieldWork += bodies[i].model->sample(*schedule.fields[fieldIndex + 1], q[i]).potential -
                                        bodies[i].model->sample(*schedule.fields[fieldIndex], q[i]).potential;
            ++fieldIndex;
            ++run.fieldUpdates;
        }
        if (t >= frameTime) {
            record(t, state);
            ++nextFrame;
            if (context)
                context->reportProgress(t / settings.duration);
        }
    }

    double kinetic = 0.0, rad = 0.0, grav = 0.0, elastic = 0.0;
    energies(state, *schedule.fields[fieldIndex], kinetic, rad, grav, elastic);
    if (overdamped) {
        ledger.kineticStart = 0.0;  // neglected in the overdamped limit
        kinetic = lostKinetic = 0.0;
    }
    ledger.kineticEnd = kinetic + lostKinetic;
    ledger.radiationEnd = rad + lostRadiation;
    ledger.gravityEnd = grav + lostGravity;
    ledger.contactEnd = elastic;
    ledger.dragDissipation = 0.0;
    for (size_t i = 0; i < n; ++i)
        ledger.dragDissipation += E * state[dragState + i];
    ledger.contactDissipation = E * state[contactState];
    const double change = (ledger.kineticEnd - ledger.kineticStart) + (ledger.radiationEnd - ledger.radiationStart) +
                          (ledger.gravityEnd - ledger.gravityStart) + (ledger.contactEnd - ledger.contactStart);
    ledger.residual = change - (ledger.fieldWork - ledger.dragDissipation - ledger.contactDissipation);
    const double largest = std::max({std::abs(ledger.kineticEnd - ledger.kineticStart), std::abs(ledger.radiationEnd - ledger.radiationStart),
                                     std::abs(ledger.gravityEnd - ledger.gravityStart), std::abs(ledger.contactEnd - ledger.contactStart),
                                     std::abs(ledger.fieldWork), ledger.dragDissipation, ledger.contactDissipation,
                                     // the energies themselves (not the gravitational one, whose zero is the origin's height)
                                     ledger.kineticStart, ledger.kineticEnd, std::abs(ledger.radiationStart), std::abs(ledger.radiationEnd),
                                     ledger.contactStart, ledger.contactEnd, 1e-300});
    ledger.relativeResidual = std::abs(ledger.residual) / largest;

    run.diagnostics = integrator.diagnostics();
    run.fidelity = "Level 2 reduced-order: point particles of finite radius under Gor'kov's radiation force, Stokes drag with Schiller and "
                   "Naumann's correction, buoyant weight, added mass and Hertz contact; " + run.regime + " integration";
    run.assumptions = bodies.front().model->assumptions();
    run.assumptions.insert(run.assumptions.begin(), "The field: " + schedule.description + ".");
    run.assumptions.push_back("The carrier is at rest: acoustic streaming and the particles' own flows (hydrodynamic interaction) are neglected.");
    run.assumptions.push_back("Drag: 6 pi mu a v (1 + 0.15 Re^0.687), Schiller and Naumann (within about 5 % of the standard drag curve below "
                              "Re = 800, refused beyond); the added mass rho_f V / 2; the history (Basset) force neglected.");
    run.assumptions.push_back("Particles do not scatter onto each other: no secondary (Bjerknes) radiation forces between particles.");
    run.assumptions.push_back(overdamped ? "Overdamped: the particles move at the drag-limited velocity of the force on them (" + run.regimeReason +
                                               "); their kinetic energy is neglected; contacts are elastic (Hertz) and resolved implicitly over each "
                                               "short interval, the drag dissipating."
                                         : "Inertial (" + run.regimeReason + "): contacts follow Hertz's law with Tsuji's dashpot, "
                                               "frictionless, without adhesion.");
    run.assumptions.push_back("No Brownian motion: the particles' thermal motion is neglected.");
    return run;
}

Result<visualization::ParticleDataset> particleTrajectories(std::shared_ptr<const ParticleRun> run)
{
    namespace vis = visualization;
    using R = Result<vis::ParticleDataset>;
    if (!run || run->positions.empty())
        return R::failure("no particle run");
    vis::ParticleDataset d;
    d.id = "acoustic-particles";
    d.name = "particles in the acoustic field";
    d.simulated = true;
    d.representation = "grain";
    d.persistentIdentity = true;
    vis::Metadata& m = d.metadata;
    m.sourceSolver = "coupling.particle-dynamics (Gor'kov radiation force, drag, Hertz contact; " + run->regime + ")";
    m.sourceResult = "particle run of " + std::to_string(run->radii.size()) + " particles";
    m.quantity = {"position", "particle position", "m"};
    m.time.kind = run->times.size() > 1 ? vis::TimeKind::Series : vis::TimeKind::Static;
    m.time.origin = "simulated time from the start of the run";
    m.resolution = std::to_string(run->radii.size()) + " particles, " + std::to_string(run->times.size()) + " frames";
    m.interpolation = vis::Interpolation::None;
    m.computedPrecision = "double";
    m.provenance = vis::Provenance::Computed;
    m.declareUnknown("uncertainty", "deterministic integration; the integration error is bounded by the energy ledger's residual");
    m.assumptions = run->assumptions;
    m.assumptions.insert(m.assumptions.begin(), run->fidelity);
    const auto owner = std::static_pointer_cast<const void>(run);
    vis::ParticleAttribute speed;
    speed.quantity = {"speed", "particle speed", "m/s"};
    vis::ParticleAttribute force;
    force.quantity = {"radiation_force", "acoustic radiation force (magnitude)", "N"};
    vis::ParticleAttribute radius;
    radius.quantity = {"radius", "particle radius", "m"};
    radius.frames.push_back({vis::ValueView::wrap(owner, run->radii.data(), run->radii.size())});
    for (size_t f = 0; f < run->positions.size(); ++f) {
        vis::ParticleFrame frame;
        frame.time = run->times[f];
        frame.count = run->positions[f].size();
        for (size_t k = 0; k < 3; ++k)
            frame.position[k] = vis::ValueView::wrap(owner, run->positions[f].data()->data() + k, frame.count, sizeof(Vec3));
        d.frames.push_back(std::move(frame));
        speed.frames.push_back({vis::ValueView::wrap(owner, run->speed[f].data(), run->speed[f].size())});
        force.frames.push_back({vis::ValueView::wrap(owner, run->radiationForce[f].data(), run->radiationForce[f].size())});
    }
    d.attributes = {std::move(speed), std::move(force), std::move(radius)};
    if (Status s = d.validate(); !s)
        return R::failure(s.message());
    return d;
}

}  // namespace resonant::coupling
