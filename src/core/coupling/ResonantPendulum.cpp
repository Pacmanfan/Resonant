#include "coupling/ResonantPendulum.h"

#include "oscillators/NonlinearResponse.h"
#include "project/Project.h"
#include "simulation/Job.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <numbers>

namespace resonant::coupling {

using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

bool cancelled(JobContext* context) { return context && context->cancelRequested(); }

void progress(JobContext* context, double fraction, const char* message)
{
    if (context)
        context->reportProgress(fraction, message);
}

double propertyOf(const Material& material, PhysicsDomain domain, const char* key, std::string& error)
{
    const PropertyValue* p = material.property(domain, key);
    if (!p) {
        error = "the material '" + material.name() + "' has no " + std::string(toString(domain)) + " property '" + key + "'";
        return 0.0;
    }
    return p->value;
}

// The ledger of a run at its last sample.
void closeLedger(PendulumRun& run)
{
    const auto& r = run.record;
    if (r.time.empty())
        return;
    run.energy1 = r.energy[0].back();
    run.energy2 = r.energy[1].back();
    run.rodEnergy = r.couplingEnergy.back();
    run.supplied = r.supplied.back();
    run.dissipated = r.dissipated.back();
}

}  // namespace

Status PendulumApparatus::validate() const
{
    const auto positive = [](double v) { return std::isfinite(v) && v > 0.0; };
    if (!positive(length) || !positive(bobRadius) || !positive(spacing) || !positive(rodDiameter) || !positive(pivotHeight))
        return Status::failure("the apparatus' lengths (length, bobRadius, spacing, rodDiameter, pivotHeight) are positive");
    if (bobRadius >= 0.5 * length)
        return Status::failure("the bob's radius is less than half the pendulum's length");
    if (bobRadius >= 0.5 * spacing)
        return Status::failure("the bobs must not touch: their radius is less than half the spacing of the clamps");
    if (length + bobRadius >= pivotHeight)
        return Status::failure("the pivot height leaves room for the hanging pendulum (length + bob radius)");
    if (rodDiameter >= bobRadius)
        return Status::failure("the torsion rod is thinner than the bobs");
    if (!positive(gravity) || !positive(dragCoefficient) || dragCoefficient > 2.0)
        return Status::failure("gravity is positive and the drag coefficient lies in (0, 2]");
    if (!(releaseAngle > 0.0 && releaseAngle <= kPi / 2.0))
        return Status::failure("the release angle lies in (0, pi/2] rad");
    if (!(pivotDamping > 0.0) || !std::isfinite(pivotDamping))
        return Status::failure("the pivot damping of the damped scenes is positive");
    if (!(driveTorque > 0.0) || !std::isfinite(driveTorque))
        return Status::failure("the drive torque of the resonance scenes is positive");
    for (double d : {freeDuration, drivenDuration, dampedDuration})
        if (!(d >= 5.0 && d <= 600.0))
            return Status::failure("each run lasts between 5 and 600 s");
    if (!(sweepFromHz > 0.0 && sweepToHz > sweepFromHz))
        return Status::failure("the resonance sweep runs over positive, rising frequencies");
    if (sweepPoints < 11 || sweepPoints > 1001)
        return Status::failure("the resonance sweep has between 11 and 1001 points");
    if (samplesPerSecond < 10 || samplesPerSecond > 1000)
        return Status::failure("between 10 and 1000 samples per second are stored");
    if (bobMaterial.empty() || rodMaterial.empty() || airMaterial.empty())
        return Status::failure("the bob's, the rod's and the air's materials are named");
    return Status::success();
}

json toJson(const PendulumApparatus& a)
{
    return {{"name", a.name},
            {"length", a.length},
            {"bobRadius", a.bobRadius},
            {"spacing", a.spacing},
            {"rodDiameter", a.rodDiameter},
            {"pivotHeight", a.pivotHeight},
            {"bobMaterial", a.bobMaterial},
            {"rodMaterial", a.rodMaterial},
            {"airMaterial", a.airMaterial},
            {"dragCoefficient", a.dragCoefficient},
            {"gravity", a.gravity},
            {"releaseAngle", a.releaseAngle},
            {"pivotDamping", a.pivotDamping},
            {"driveTorque", a.driveTorque},
            {"freeDuration", a.freeDuration},
            {"drivenDuration", a.drivenDuration},
            {"dampedDuration", a.dampedDuration},
            {"sweepFromHz", a.sweepFromHz},
            {"sweepToHz", a.sweepToHz},
            {"sweepPoints", a.sweepPoints},
            {"samplesPerSecond", a.samplesPerSecond}};
}

Result<PendulumApparatus> pendulumApparatusFromJson(const json& j)
{
    using R = Result<PendulumApparatus>;
    if (!j.is_object())
        return R::failure("an apparatus is an object");
    PendulumApparatus a;
    const json known = toJson(a);
    for (const auto& [key, value] : j.items())
        if (!known.contains(key))
            return R::failure("unknown apparatus field '" + key + "'");
    try {
        a.name = j.value("name", a.name);
        a.length = j.value("length", a.length);
        a.bobRadius = j.value("bobRadius", a.bobRadius);
        a.spacing = j.value("spacing", a.spacing);
        a.rodDiameter = j.value("rodDiameter", a.rodDiameter);
        a.pivotHeight = j.value("pivotHeight", a.pivotHeight);
        a.bobMaterial = j.value("bobMaterial", a.bobMaterial);
        a.rodMaterial = j.value("rodMaterial", a.rodMaterial);
        a.airMaterial = j.value("airMaterial", a.airMaterial);
        a.dragCoefficient = j.value("dragCoefficient", a.dragCoefficient);
        a.gravity = j.value("gravity", a.gravity);
        a.releaseAngle = j.value("releaseAngle", a.releaseAngle);
        a.pivotDamping = j.value("pivotDamping", a.pivotDamping);
        a.driveTorque = j.value("driveTorque", a.driveTorque);
        a.freeDuration = j.value("freeDuration", a.freeDuration);
        a.drivenDuration = j.value("drivenDuration", a.drivenDuration);
        a.dampedDuration = j.value("dampedDuration", a.dampedDuration);
        a.sweepFromHz = j.value("sweepFromHz", a.sweepFromHz);
        a.sweepToHz = j.value("sweepToHz", a.sweepToHz);
        a.sweepPoints = j.value("sweepPoints", a.sweepPoints);
        a.samplesPerSecond = j.value("samplesPerSecond", a.samplesPerSecond);
    } catch (const std::exception& e) {
        return R::failure(std::string("the apparatus: ") + e.what());
    }
    if (Status s = a.validate(); !s)
        return R::failure(s.message());
    return a;
}

Result<PendulumApparatus> pendulumApparatusOf(const Project& project)
{
    using R = Result<PendulumApparatus>;
    const json& ext = project.extensions;
    if (!ext.is_object() || !ext.contains(kResonantPendulumExtension))
        return R::failure(std::string("the project holds no resonant pendulum (project extension \"") + kResonantPendulumExtension + "\")");
    const json& e = ext.at(kResonantPendulumExtension);
    if (!e.is_object() || e.value("version", 0) != 1 || !e.contains("apparatus"))
        return R::failure(std::string("the extension \"") + kResonantPendulumExtension + "\" is {\"version\": 1, \"apparatus\": {...}}");
    return pendulumApparatusFromJson(e.at("apparatus"));
}

Result<PendulumModel> pendulumModel(const PendulumApparatus& a, const MaterialLibrary& materials)
{
    using R = Result<PendulumModel>;
    if (Status s = a.validate(); !s)
        return R::failure(s.message());
    const Material* bob = materials.find(Id(a.bobMaterial));
    const Material* rod = materials.find(Id(a.rodMaterial));
    const Material* air = materials.find(Id(a.airMaterial));
    if (!bob || !rod || !air)
        return R::failure("the project's material library has no '" + (!bob ? a.bobMaterial : !rod ? a.rodMaterial : a.airMaterial) + "'");
    std::string error;
    const double rhoBob = propertyOf(*bob, PhysicsDomain::Mechanical, "density", error);
    const double youngs = propertyOf(*rod, PhysicsDomain::Mechanical, "youngsModulus", error);
    const double poisson = propertyOf(*rod, PhysicsDomain::Mechanical, "poissonsRatio", error);
    const double rhoAir = propertyOf(*air, PhysicsDomain::Acoustic, "density", error);
    if (!error.empty())
        return R::failure(error);
    PendulumModel m;
    const double r = a.bobRadius, L = a.length;
    m.mass = rhoBob * 4.0 / 3.0 * kPi * r * r * r;
    m.inertia = m.mass * L * L;
    m.shearModulus = youngs / (2.0 * (1.0 + poisson));
    const double polar = kPi * std::pow(a.rodDiameter, 4) / 32.0;
    m.coupling = m.shearModulus * polar / a.spacing;
    m.gravityStiffness = m.mass * a.gravity * L;
    m.airDensity = rhoAir;
    m.drag = 0.5 * rhoAir * a.dragCoefficient * kPi * r * r * L * L * L;
    m.damping = a.pivotDamping;
    m.sources = {
        {"mass", "the bob's volume (a sphere of the apparatus' radius) times the density of '" + bob->name() + "' in the project's library"},
        {"inertia", "m L^2: a point mass on a rigid massless rod (the sphere's own inertia 2/5 m r^2 and the rod's mass are neglected)"},
        {"shearModulus", "E / (2 (1 + nu)) of '" + rod->name() + "' in the project's library (an isotropic material)"},
        {"coupling", "G J / s, J = pi d^4 / 32: the elastic twist of the rod's free piece between the clamps (its inertia neglected)"},
        {"gravityStiffness", "m g L: the gravity torque's slope at rest (the model keeps the full torque m g L sin theta)"},
        {"airDensity", "the density of '" + air->name() + "' in the project's library"},
        {"drag", "rho C_d (pi r^2) L^3 / 2: the air's quadratic drag on the bob, C_d of a sphere (handbook); the rods' drag neglected"},
        {"damping", "the apparatus' damper at each pivot (viscous), switched on in the damped and driven scenes"}};
    return m;
}

oscillators::NonlinearNetwork pendulumNetwork(const PendulumModel& m, double length, double gravity, bool losses)
{
    oscillators::NonlinearNetwork net;
    net.coordinateUnit = "rad";
    net.forceUnit = "N m";
    net.linear.names = {"pendulum 1", "pendulum 2"};
    net.linear.masses = {m.inertia, m.inertia};
    net.linear.unitsNote = "angles (rad), torques (N m), inertias (kg m^2)";
    net.linear.springs = {{"torsion rod", 0, 1, m.coupling}};
    net.elements = {{"pendulum", "gravity 1", 0, -1, {{"mass", m.mass}, {"length", length}, {"gravity", gravity}}},
                    {"pendulum", "gravity 2", 1, -1, {{"mass", m.mass}, {"length", length}, {"gravity", gravity}}}};
    if (losses) {
        net.linear.dampers = {{"pivot damper 1", 0, -1, m.damping}, {"pivot damper 2", 1, -1, m.damping}};
        net.elements.push_back({"quadratic-drag", "air drag 1", 0, -1, {{"coefficient", m.drag}}});
        net.elements.push_back({"quadratic-drag", "air drag 2", 1, -1, {{"coefficient", m.drag}}});
    }
    return net;
}

const PendulumRun* ResonantPendulumResult::run(const std::string& id) const
{
    for (const PendulumRun& r : runs)
        if (r.id == id)
            return &r;
    return nullptr;
}

Result<ResonantPendulumResult> computeResonantPendulum(const PendulumApparatus& apparatus, const MaterialLibrary& materials, JobContext* context)
{
    using R = Result<ResonantPendulumResult>;
    const auto started = std::chrono::steady_clock::now();
    auto model = pendulumModel(apparatus, materials);
    if (!model)
        return R::failure(model.message());
    ResonantPendulumResult out;
    out.apparatus = apparatus;
    out.model = model.take();
    const PendulumModel& m = out.model;
    const double L = apparatus.length, g = apparatus.gravity, theta0 = apparatus.releaseAngle;
    const oscillators::NonlinearNetwork lossless = pendulumNetwork(m, L, g, false);
    const oscillators::NonlinearNetwork lossy = pendulumNetwork(m, L, g, true);

    // The small-amplitude modes about rest, and their closed forms.
    progress(context, 0.02, "the modes");
    auto linear = oscillators::linearized(lossless);
    if (!linear)
        return R::failure(linear.message());
    auto modes = oscillators::naturalModes(linear.value());
    if (!modes)
        return R::failure(modes.message());
    if (modes.value().size() != 2)
        return R::failure("the coupled pendulums have two modes");
    out.modes = modes.take();
    out.inPhaseHz = out.modes[0].frequencyHz;
    out.antiPhaseHz = out.modes[1].frequencyHz;
    out.inPhaseClosedFormHz = std::sqrt(g / L) / (2.0 * kPi);
    out.antiPhaseClosedFormHz = std::sqrt(g / L + 2.0 * m.coupling / m.inertia) / (2.0 * kPi);
    out.beatPeriod = 1.0 / (out.antiPhaseHz - out.inPhaseHz);

    const auto integrateRun = [&](PendulumRun run, const oscillators::NonlinearNetwork& net, double duration) -> Result<PendulumRun> {
        oscillators::NonlinearOptions o;
        o.duration = duration;
        o.x0 = run.initialAngle;
        o.v0 = run.initialRate;
        o.samples = static_cast<int>(std::lround(duration * apparatus.samplesPerSecond));
        // A fixed step that divides the sample interval: 1/240 of the faster mode's period at most.
        const double interval = duration / o.samples;
        const double longest = 1.0 / (240.0 * out.antiPhaseHz);
        o.solver.step = interval / std::ceil(interval / longest);
        if (run.driveHz > 0.0) {
            const double w = 2.0 * kPi * run.driveHz, tau = apparatus.driveTorque;
            o.force = [w, tau](double t) { return std::vector<double>{tau * std::cos(w * t), 0.0}; };
        }
        auto r = oscillators::integrate(net, o, context);
        if (!r)
            return Result<PendulumRun>::failure(run.id + ": " + r.message());
        run.record = r.take();
        closeLedger(run);
        return run;
    };

    // The lossless runs: the release, and each mode on its own (half the release angle on each pendulum).
    struct Plan {
        const char* id;
        const char* title;
        bool losses;
        double a1, a2, duration;
        bool drivenLow, drivenHigh;
    };
    const std::vector<Plan> free = {
        {"free", "pendulum 1 released, pendulum 2 at rest: no losses", false, theta0, 0.0, apparatus.freeDuration, false, false},
        {"in-phase", "both released together: the in-phase mode", false, 0.5 * theta0, 0.5 * theta0, 0.5 * apparatus.freeDuration, false, false},
        {"anti-phase", "released opposite: the anti-phase mode", false, 0.5 * theta0, -0.5 * theta0, 0.5 * apparatus.freeDuration, false, false},
        {"damped", "pendulum 1 released with the pivot dampers and the air's drag", true, theta0, 0.0, apparatus.dampedDuration, false, false}};
    double done = 0.05;
    for (const Plan& p : free) {
        progress(context, done, p.title);
        if (cancelled(context))
            return R::failure("cancelled");
        PendulumRun run;
        run.id = p.id;
        run.title = p.title;
        run.losses = p.losses;
        run.initialAngle = {p.a1, p.a2};
        run.initialRate = {0.0, 0.0};
        auto r = integrateRun(run, p.losses ? lossy : lossless, p.duration);
        if (!r)
            return R::failure(r.message());
        out.runs.push_back(r.take());
        done += 0.08;
    }
    out.initialEnergy = out.runs.front().record.kinetic.front() + out.runs.front().record.potential.front();
    auto transfer = oscillators::energyTransfer(out.runs.front().record, 0, 1);
    if (!transfer)
        return R::failure("the energy transfer: " + transfer.message());
    out.transfer = transfer.take();
    auto damped = oscillators::energyTransfer(out.run("damped")->record, 0, 1);
    if (!damped)
        return R::failure("the damped energy transfer: " + damped.message());
    out.dampedTransfer = damped.take();

    // Resonance: a stepped sweep of the torque on pendulum 1 with the losses on, and the linear reference.
    progress(context, 0.4, "the resonance sweep");
    PendulumResonance& res = out.resonance;
    std::vector<double> omegas;
    for (int i = 0; i < apparatus.sweepPoints; ++i) {
        const double f = apparatus.sweepFromHz + (apparatus.sweepToHz - apparatus.sweepFromHz) * i / (apparatus.sweepPoints - 1);
        res.frequencyHz.push_back(f);
        omegas.push_back(2.0 * kPi * f);
    }
    oscillators::SweepOptions sweepOptions;
    sweepOptions.coordinate = 0;
    sweepOptions.steady.stepsPerPeriod = 240;
    auto sweep = oscillators::frequencySweep(lossy, apparatus.driveTorque, omegas, sweepOptions, context);
    if (!sweep)
        return R::failure("the resonance sweep: " + sweep.message());
    for (const oscillators::SweepPoint& s : sweep.value()) {
        res.amplitude1.push_back(s.amplitude[0]);
        res.amplitude2.push_back(s.amplitude[1]);
        res.converged.push_back(s.converged);
    }
    auto linearLossy = oscillators::linearized(lossy);
    if (!linearLossy)
        return R::failure(linearLossy.message());
    auto driven = oscillators::drivenResponse(linearLossy.value(), {std::complex<double>(apparatus.driveTorque, 0.0), 0.0}, res.frequencyHz);
    if (!driven)
        return R::failure(driven.message());
    for (const oscillators::DrivenPoint& d : driven.value()) {
        res.linear1.push_back(std::abs(d.displacement[0]));
        res.linear2.push_back(std::abs(d.displacement[1]));
    }
    const double middle = 0.5 * (out.inPhaseHz + out.antiPhaseHz);
    for (size_t i = 0; i < res.frequencyHz.size(); ++i) {
        const bool low = res.frequencyHz[i] < middle;
        double& peakHz = low ? res.peakLowHz : res.peakHighHz;
        double& peakAmplitude = low ? res.peakLowAmplitude : res.peakHighAmplitude;
        if (res.amplitude1[i] > peakAmplitude) {
            peakAmplitude = res.amplitude1[i];
            peakHz = res.frequencyHz[i];
        }
    }
    if (!(res.peakLowHz > apparatus.sweepFromHz && res.peakHighHz < apparatus.sweepToHz))
        return R::failure("the resonance sweep does not enclose both resonances: widen sweepFromHz .. sweepToHz");
    // The steady state at each peak: the drive's mean power against the dissipation.
    for (int k = 0; k < 2; ++k) {
        if (cancelled(context))
            return R::failure("cancelled");
        progress(context, 0.6 + 0.05 * k, "the steady state at a resonance");
        oscillators::HarmonicDrive drive{0, apparatus.driveTorque, 2.0 * kPi * (k == 0 ? res.peakLowHz : res.peakHighHz)};
        oscillators::SteadyOptions steady;
        steady.stepsPerPeriod = 240;
        auto s = oscillators::steadyState(lossy, drive, steady, context);
        if (!s)
            return R::failure("the steady state: " + s.message());
        if (!s.value().converged)
            return R::failure("the steady state at a resonance was not reached");
        (k == 0 ? res.suppliedLow : res.suppliedHigh) = s.value().suppliedPower;
        (k == 0 ? res.dissipatedLow : res.dissipatedHigh) = s.value().dissipatedPower;
        (k == 0 ? res.phaseLow : res.phaseHigh) = s.value().phase;
        (k == 0 ? res.steadyLow : res.steadyHigh) = s.value().amplitude;
    }
    // The build-up from rest at each resonance.
    const std::vector<std::tuple<const char*, const char*, double>> builds = {
        {"driven-in-phase", "driven at the lower resonance from rest", res.peakLowHz},
        {"driven-anti-phase", "driven at the upper resonance from rest", res.peakHighHz}};
    for (const auto& [id, title, hz] : builds) {
        progress(context, 0.75, title);
        if (cancelled(context))
            return R::failure("cancelled");
        PendulumRun run;
        run.id = id;
        run.title = title;
        run.losses = true;
        run.driveHz = hz;
        run.initialAngle = {0.0, 0.0};
        run.initialRate = {0.0, 0.0};
        auto r = integrateRun(run, lossy, apparatus.drivenDuration);
        if (!r)
            return R::failure(r.message());
        out.runs.push_back(r.take());
    }
    out.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    progress(context, 1.0, "done");
    return out;
}

size_t pendulumSampleAt(const PendulumRun& run, double time)
{
    const auto& t = run.record.time;
    if (t.empty())
        return 0;
    const auto it = std::upper_bound(t.begin(), t.end(), time);
    return it == t.begin() ? 0 : static_cast<size_t>(it - t.begin() - 1);
}

PendulumState pendulumStateAt(const PendulumRun& run, double time)
{
    PendulumState s;
    const auto& r = run.record;
    if (r.time.empty())
        return s;
    time = std::clamp(time, r.time.front(), r.time.back());
    s.time = time;
    const size_t i = pendulumSampleAt(run, time);
    const size_t j = std::min(i + 1, r.time.size() - 1);
    const double h = r.time[j] - r.time[i];
    for (int k = 0; k < 2; ++k) {
        const auto& x = r.displacement[static_cast<size_t>(k)];
        const auto& v = r.velocity[static_cast<size_t>(k)];
        if (!(h > 0.0)) {
            s.angle[k] = x[i];
            s.rate[k] = v[i];
            continue;
        }
        const double u = (time - r.time[i]) / h, u2 = u * u, u3 = u2 * u;
        // Cubic Hermite on position and its derivative; the rate is the derivative of the same cubic.
        s.angle[k] = (2 * u3 - 3 * u2 + 1) * x[i] + (u3 - 2 * u2 + u) * h * v[i] + (-2 * u3 + 3 * u2) * x[j] + (u3 - u2) * h * v[j];
        s.rate[k] = ((6 * u2 - 6 * u) * x[i] + (3 * u2 - 4 * u + 1) * h * v[i] + (-6 * u2 + 6 * u) * x[j] + (3 * u2 - 2 * u) * h * v[j]) / h;
    }
    return s;
}

namespace {

double dissipatedBy(const PendulumRun& run, const std::string& prefix)
{
    double sum = 0.0;
    for (const auto& [name, value] : run.record.dissipatedByMechanism)
        if (name.rfind(prefix, 0) == 0)
            sum += value;
    return sum;
}

double balance(double supplied, double dissipated)
{
    return supplied > 0.0 ? std::abs(supplied - dissipated) / supplied : 1.0;
}

}  // namespace

std::vector<std::string> pendulumQuantityKeys()
{
    return {"model.mass", "model.inertia", "model.coupling", "model.gravity-stiffness", "model.drag", "model.damping",
            "mode.in-phase.frequency", "mode.anti-phase.frequency", "mode.in-phase.closed-form", "mode.anti-phase.closed-form", "mode.beat-period",
            "initial.energy", "initial.rod-energy",
            "free.transfer.fraction", "free.transfer.time", "free.transfer.remaining", "free.transfer.predicted-time", "free.transfer.period",
            "free.rod.maximum", "free.residual", "free.element-residual",
            "in-phase.rod.maximum", "anti-phase.rod.maximum",
            "damped.initial", "damped.remaining", "damped.dissipated", "damped.dissipated.dampers", "damped.dissipated.drag", "damped.residual",
            "damped.transfer.fraction",
            "resonance.low.frequency", "resonance.high.frequency", "resonance.low.amplitude", "resonance.high.amplitude",
            "resonance.low.balance", "resonance.high.balance", "resonance.low.supplied", "resonance.high.supplied",
            "resonance.low.phase-difference", "resonance.high.phase-difference",
            "driven-in-phase.supplied", "driven-in-phase.residual", "driven-anti-phase.supplied", "driven-anti-phase.residual",
            "residual.largest"};
}

std::optional<double> pendulumQuantity(const ResonantPendulumResult& r, const std::string& key)
{
    const auto runOf = [&](const char* id) { return r.run(id); };
    const auto maxRod = [](const PendulumRun* run) {
        double m = 0.0;
        for (double e : run->record.couplingEnergy)
            m = std::max(m, std::abs(e));
        return m;
    };
    const auto phaseDifference = [](const std::vector<double>& phase) {
        if (phase.size() < 2)
            return 0.0;
        double d = std::remainder(phase[1] - phase[0], 2.0 * kPi);
        return std::abs(d);
    };
    const PendulumRun* free = runOf("free");
    const PendulumRun* damped = runOf("damped");
    if (!free || !damped)
        return std::nullopt;
    if (key == "model.mass") return r.model.mass;
    if (key == "model.inertia") return r.model.inertia;
    if (key == "model.coupling") return r.model.coupling;
    if (key == "model.gravity-stiffness") return r.model.gravityStiffness;
    if (key == "model.drag") return r.model.drag;
    if (key == "model.damping") return r.model.damping;
    if (key == "mode.in-phase.frequency") return r.inPhaseHz;
    if (key == "mode.anti-phase.frequency") return r.antiPhaseHz;
    if (key == "mode.in-phase.closed-form") return r.inPhaseClosedFormHz;
    if (key == "mode.anti-phase.closed-form") return r.antiPhaseClosedFormHz;
    if (key == "mode.beat-period") return r.beatPeriod;
    if (key == "initial.energy") return r.initialEnergy;
    if (key == "initial.rod-energy") return free->record.couplingEnergy.front();
    if (key == "free.transfer.fraction") return r.transfer.maximumTransferFraction;
    if (key == "free.transfer.time") return r.transfer.transferTime;
    if (key == "free.transfer.remaining") return r.transfer.remainingFraction;
    if (key == "free.transfer.predicted-time") return 0.5 * r.beatPeriod;
    if (key == "free.transfer.period") return r.transfer.exchangePeriod;
    if (key == "free.rod.maximum") return maxRod(free);
    if (key == "free.residual") return free->record.residual;
    if (key == "free.element-residual") return free->record.elementResidual;
    if (key == "in-phase.rod.maximum") return runOf("in-phase") ? std::optional<double>(maxRod(runOf("in-phase"))) : std::nullopt;
    if (key == "anti-phase.rod.maximum") return runOf("anti-phase") ? std::optional<double>(maxRod(runOf("anti-phase"))) : std::nullopt;
    if (key == "damped.initial") return damped->record.kinetic.front() + damped->record.potential.front();
    if (key == "damped.remaining") return damped->energy1 + damped->energy2 + damped->rodEnergy;
    if (key == "damped.dissipated") return damped->dissipated;
    if (key == "damped.dissipated.dampers") return dissipatedBy(*damped, "pivot damper");
    if (key == "damped.dissipated.drag") return dissipatedBy(*damped, "air drag");
    if (key == "damped.residual") return damped->record.residual;
    if (key == "damped.transfer.fraction") return r.dampedTransfer.maximumTransferFraction;
    const PendulumResonance& s = r.resonance;
    if (key == "resonance.low.frequency") return s.peakLowHz;
    if (key == "resonance.high.frequency") return s.peakHighHz;
    if (key == "resonance.low.amplitude") return s.peakLowAmplitude;
    if (key == "resonance.high.amplitude") return s.peakHighAmplitude;
    if (key == "resonance.low.balance") return balance(s.suppliedLow, s.dissipatedLow);
    if (key == "resonance.high.balance") return balance(s.suppliedHigh, s.dissipatedHigh);
    if (key == "resonance.low.supplied") return s.suppliedLow;
    if (key == "resonance.high.supplied") return s.suppliedHigh;
    if (key == "resonance.low.phase-difference") return phaseDifference(s.phaseLow);
    if (key == "resonance.high.phase-difference") return phaseDifference(s.phaseHigh);
    for (const char* id : {"driven-in-phase", "driven-anti-phase"}) {
        const PendulumRun* run = runOf(id);
        if (!run)
            continue;
        if (key == std::string(id) + ".supplied") return run->supplied;
        if (key == std::string(id) + ".residual") return run->record.residual;
    }
    if (key == "residual.largest") {
        double m = 0.0;
        for (const PendulumRun& run : r.runs)
            m = std::max({m, run.record.residual, run.record.elementResidual});
        return m;
    }
    return std::nullopt;
}

json pendulumReport(const ResonantPendulumResult& r)
{
    json model = {{"mass", r.model.mass},         {"inertia", r.model.inertia},       {"shearModulus", r.model.shearModulus},
                  {"coupling", r.model.coupling}, {"gravityStiffness", r.model.gravityStiffness}, {"airDensity", r.model.airDensity},
                  {"drag", r.model.drag},         {"damping", r.model.damping}};
    json sources = json::object();
    for (const auto& [quantity, source] : r.model.sources)
        sources[quantity] = source;
    json quantities = json::object();
    for (const std::string& key : pendulumQuantityKeys())
        if (auto v = pendulumQuantity(r, key))
            quantities[key] = *v;
    json runs = json::array();
    for (const PendulumRun& run : r.runs) {
        json byMechanism = json::object();
        for (const auto& [name, value] : run.record.dissipatedByMechanism)
            byMechanism[name] = value;
        runs.push_back({{"id", run.id},
                        {"title", run.title},
                        {"losses", run.losses},
                        {"driveHz", run.driveHz},
                        {"duration", run.record.time.empty() ? 0.0 : run.record.time.back()},
                        {"samples", run.record.time.size()},
                        {"step", run.record.step},
                        {"initialAngle", run.initialAngle},
                        {"initialEnergy", run.record.time.empty() ? 0.0 : run.record.kinetic.front() + run.record.potential.front()},
                        {"final", {{"pendulum1", run.energy1}, {"pendulum2", run.energy2}, {"rod", run.rodEnergy}}},
                        {"supplied", run.supplied},
                        {"dissipated", run.dissipated},
                        {"dissipatedByMechanism", byMechanism},
                        {"residual", run.record.residual},
                        {"elementResidual", run.record.elementResidual}});
    }
    const PendulumResonance& s = r.resonance;
    json sweep = {{"frequencyHz", s.frequencyHz}, {"amplitude1", s.amplitude1}, {"amplitude2", s.amplitude2},
                  {"linear1", s.linear1},         {"linear2", s.linear2}};
    json converged = json::array();
    for (bool c : s.converged)
        converged.push_back(c);
    sweep["converged"] = converged;
    return {{"format", kResonantPendulumReportFormat},
            {"version", 1},
            {"provenance", "computed: a simulation of a lumped model of the apparatus (two point-mass pendulums with their full gravity torque, an "
                           "elastic torsion rod between them, viscous pivot dampers and the air's quadratic drag); nothing is measured"},
            {"apparatus", toJson(r.apparatus)},
            {"model", model},
            {"sources", sources},
            {"modes", {{"inPhaseHz", r.inPhaseHz}, {"antiPhaseHz", r.antiPhaseHz}, {"inPhaseClosedFormHz", r.inPhaseClosedFormHz},
                       {"antiPhaseClosedFormHz", r.antiPhaseClosedFormHz}, {"beatPeriod", r.beatPeriod}}},
            {"quantities", quantities},
            {"runs", runs},
            {"resonance", sweep},
            {"limitations", json::array({"point-mass bobs on rigid massless rods; the torsion rod's inertia neglected",
                                         "the pivot dampers are viscous (an idealization of a damper; real bearings add friction)",
                                         "a constant drag coefficient of a sphere; no added mass, no wake memory; the rods' drag neglected",
                                         "the drive is a prescribed torque on pendulum 1's pivot",
                                         "the modes are those of the network linearized about rest; at finite amplitude the pendulum's frequency falls"})},
            {"computeSeconds", r.seconds}};
}

}  // namespace resonant::coupling
