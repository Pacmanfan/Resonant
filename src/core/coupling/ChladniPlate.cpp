#include "coupling/ChladniPlate.h"

#include "mechanics/Analyses.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <sstream>

namespace resonant::coupling {
namespace {

std::string number(double x, int precision = 3)
{
    std::ostringstream s;
    s.precision(precision);
    s << x;
    return s.str();
}

std::uint64_t splitMix(std::uint64_t& x)
{
    std::uint64_t z = (x += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

std::uint64_t rotl(std::uint64_t x, int k)
{
    return (x << k) | (x >> (64 - k));
}

Vec3 onSurface(const mechanics::PlateSpec& spec, const Eigen::Vector2d& p)
{
    return spec.origin + p.x() * spec.axis1 + p.y() * spec.axis2 + 0.5 * spec.thickness * spec.axis1.cross(spec.axis2);
}

}  // namespace

GrainRandom::GrainRandom(std::uint64_t seed)
{
    std::uint64_t x = seed;
    for (std::uint64_t& s : s_)
        s = splitMix(x);
}

std::uint64_t GrainRandom::next()
{
    const std::uint64_t result = rotl(s_[1] * 5, 7) * 9;
    const std::uint64_t t = s_[1] << 17;
    s_[2] ^= s_[0];
    s_[3] ^= s_[1];
    s_[1] ^= s_[2];
    s_[0] ^= s_[3];
    s_[2] ^= t;
    s_[3] = rotl(s_[3], 45);
    return result;
}

double GrainRandom::uniform()
{
    return static_cast<double>(next() >> 11) * 0x1.0p-53;
}

std::complex<double> PlateDeflectionGrid::at(const Eigen::Vector2d& point) const
{
    const double fx = (point.x() - lower.x()) / spacing, fy = (point.y() - lower.y()) / spacing;
    const int i = std::clamp(static_cast<int>(std::floor(fx)), 0, nx - 2);
    const int j = std::clamp(static_cast<int>(std::floor(fy)), 0, ny - 2);
    const double s = std::clamp(fx - i, 0.0, 1.0), t = std::clamp(fy - j, 0.0, 1.0);
    const auto v = [&](int a, int b) { return w[static_cast<size_t>(b) * static_cast<size_t>(nx) + static_cast<size_t>(a)]; };
    return (1 - s) * (1 - t) * v(i, j) + s * (1 - t) * v(i + 1, j) + (1 - s) * t * v(i, j + 1) + s * t * v(i + 1, j + 1);
}

double GrainModel::grainMass() const
{
    return grainDensity * std::numbers::pi * grainDiameter * grainDiameter * grainDiameter / 6.0;
}

Hop hopAt(double amplitude, const GrainModel& model)
{
    Hop h;
    const double omega = 2.0 * std::numbers::pi * model.frequencyHz;
    const double gamma = omega * omega * amplitude / model.gravity;
    if (!(gamma > 1.0))
        return h;
    h.takeOffSpeed = omega * amplitude * std::sqrt(1.0 - 1.0 / (gamma * gamma));
    h.flightTime = 2.0 * h.takeOffSpeed / model.gravity;
    h.duration = std::max(h.flightTime, 1.0 / model.frequencyHz);
    h.length = 2.0 * model.horizontalRatio * h.takeOffSpeed * h.takeOffSpeed / model.gravity;
    h.energy = 0.5 * model.grainMass() * h.takeOffSpeed * h.takeOffSpeed * (1.0 + model.horizontalRatio * model.horizontalRatio);
    return h;
}

GrainStep advanceGrains(GrainPopulation& grains, double until, const GrainModel& model,
                        const std::function<double(const Eigen::Vector2d&)>& amplitude,
                        const std::function<bool(const Eigen::Vector2d&)>& inside, GrainRandom& random)
{
    GrainStep step;
    for (size_t i = 0; i < grains.position.size(); ++i) {
        if (grains.state[i] == GrainState::Lost)
            continue;
        while (grains.clock[i] < until) {
            const Hop h = hopAt(amplitude(grains.position[i]), model);
            if (h.duration == 0.0) {  // Gamma <= 1: the grain keeps contact
                grains.state[i] = GrainState::AtRest;
                grains.clock[i] = until;
                break;
            }
            grains.state[i] = GrainState::Hopping;
            const double phi = 2.0 * std::numbers::pi * random.uniform();
            const Eigen::Vector2d landing = grains.position[i] + h.length * Eigen::Vector2d(std::cos(phi), std::sin(phi));
            step.energy += h.energy;
            ++step.hops;
            grains.clock[i] += h.duration;
            if (inside(landing))
                grains.position[i] = landing;
            else if (!model.rim) {
                grains.position[i] = landing;
                grains.state[i] = GrainState::Lost;
                ++step.lost;
                break;
            }
            // with a rim the grain comes back to its take-off point
        }
    }
    return step;
}

Result<ChladniResult> runChladni(const ChladniSpec& spec, const std::vector<Eigen::Vector2d>* initialGrains)
{
    using Failure = Result<ChladniResult>;
    if (!(spec.frequencyHz > 0.0) || !std::isfinite(spec.frequencyHz))
        return Failure::failure("the drive frequency must be positive");
    if (spec.grainCount < 0 || spec.grainCount > 2000000)
        return Failure::failure("the grain count must be between 0 and 2 000 000");
    if (!(spec.duration > 0.0) || spec.frames < 1 || spec.frames > 2000)
        return Failure::failure("the run needs a positive duration and 1 to 2000 frames");
    if (spec.gridPoints < 11 || spec.gridPoints > 2001)
        return Failure::failure("the deflection grid needs 11 to 2001 points along the longer side");
    if (!(spec.grains.horizontalRatio > 0.0) || !(spec.grains.grainDiameter > 0.0) || !(spec.grains.grainDensity > 0.0)
        || !(spec.grains.gravity > 0.0))
        return Failure::failure("the grains need a positive horizontal ratio, diameter and density, and gravity a positive value");
    if (!(spec.nodalBand > 0.0 && spec.nodalBand < 1.0))
        return Failure::failure("the nodal band is a fraction of the largest deflection between 0 and 1");
    if (!(spec.lossFactor >= 0.0) || !(spec.couplingBound > 0.0) || !(spec.driveForce > 0.0) || spec.targetPeakAcceleration < 0.0)
        return Failure::failure("the loss factor, coupling bound, drive force and target acceleration must be stated and not negative");

    ChladniResult r;
    r.fidelity = "Level 1: triangular Kirchhoff plate, direct harmonic analysis; Level 2 reduced-order: time-averaged hop-diffusion "
                 "transport of grains driven by the computed deflection";
    auto plate = mechanics::buildPlate(spec.plate);
    if (!plate)
        return Failure::failure(plate.message());
    r.plate = std::move(plate.value());
    const mechanics::StructuralModel& model = r.plate.model;
    const mechanics::PlateDeflectionSampler sampler(r.plate);
    if (!sampler.inside(spec.drivePoint))
        return Failure::failure("the drive point is not on the plate");
    const size_t driveNode =
        mechanics::nearestNode(model, spec.plate.origin + spec.drivePoint.x() * spec.plate.axis1 + spec.drivePoint.y() * spec.plate.axis2);
    if (model.isFixed(driveNode, 0))
        return Failure::failure("the drive point is held by a support: a force there does no work");

    const mechanics::SystemMatrices system = mechanics::assemble(model);
    mechanics::ForceInput force;
    force.label = "drive";
    force.pattern = mechanics::forcePattern(model, driveNode, model.normal);
    force.amplitude = spec.driveForce;
    force.position = model.nodes[driveNode];
    force.direction = model.normal;
    mechanics::HarmonicSettings settings;
    settings.frequenciesHz = {spec.frequencyHz};
    settings.damping.kind = mechanics::DampingKind::LossFactor;
    settings.damping.eta = spec.lossFactor;
    settings.damping.materialLossFactors = true;
    auto harmonic = mechanics::solveHarmonic(model, system, {force}, {}, settings);
    if (!harmonic)
        return Failure::failure(harmonic.message());
    if (harmonic.value().fields.empty())
        return Failure::failure("the harmonic analysis kept no field: " + harmonic.value().fieldsNote);
    r.field = harmonic.value().fields.front();
    r.frequencyHz = spec.frequencyHz;
    const double omega = 2.0 * std::numbers::pi * spec.frequencyHz, g = spec.grains.gravity;

    // The deflection on a grid.
    PlateDeflectionGrid& grid = r.grid;
    const Eigen::Vector2d lo = sampler.lower(), hi = sampler.upper();
    grid.spacing = std::max(hi.x() - lo.x(), hi.y() - lo.y()) / (spec.gridPoints - 1);
    grid.lower = lo;
    grid.nx = static_cast<int>(std::ceil((hi.x() - lo.x()) / grid.spacing - 1e-9)) + 1;
    grid.ny = static_cast<int>(std::ceil((hi.y() - lo.y()) / grid.spacing - 1e-9)) + 1;
    grid.w.assign(static_cast<size_t>(grid.nx) * static_cast<size_t>(grid.ny), 0.0);
    grid.inside.assign(grid.w.size(), 0);
    const Eigen::Vector2d centre = mechanics::outlineCentroid(spec.plate.outline);
    const double size = std::max(hi.x() - lo.x(), hi.y() - lo.y());
    for (int j = 0; j < grid.ny; ++j)
        for (int i = 0; i < grid.nx; ++i) {
            const Eigen::Vector2d p = lo + grid.spacing * Eigen::Vector2d(i, j);
            const size_t k = static_cast<size_t>(j) * static_cast<size_t>(grid.nx) + static_cast<size_t>(i);
            grid.inside[k] = sampler.inside(p) ? 1 : 0;
            std::complex<double> w;
            if (!sampler.deflection(r.field, p, w)) {
                const Eigen::Vector2d e = sampler.nearestEdgePoint(p);
                const Eigen::Vector2d q = e + 1e-9 * size * (centre - e).normalized();
                if (!sampler.deflection(r.field, q, w))
                    w = 0.0;
            }
            grid.w[k] = w;
        }
    double maxAmplitude = 0.0;
    for (size_t k = 0; k < grid.w.size(); ++k)
        if (grid.inside[k])
            maxAmplitude = std::max(maxAmplitude, std::abs(grid.w[k]));
    if (!(maxAmplitude > 0.0))
        return Failure::failure("the plate does not respond to the drive (a node of every mode at the drive point?)");
    r.driveForce = spec.driveForce;
    if (spec.targetPeakAcceleration > 0.0) {
        const double scale = spec.targetPeakAcceleration / (omega * omega * maxAmplitude / g);
        r.field *= scale;
        for (std::complex<double>& w : grid.w)
            w *= scale;
        maxAmplitude *= scale;
        r.driveForce *= scale;
        force.amplitude = r.driveForce;
        r.notes.push_back("the drive force " + number(r.driveForce, 4) + " N (peak) gives the requested peak acceleration of " +
                          number(spec.targetPeakAcceleration) + " g at the strongest antinode (the response is linear)");
    }
    r.gammaMax = omega * omega * maxAmplitude / g;
    const double band = spec.nodalBand * maxAmplitude;
    int insideCount = 0, quiet = 0, inBand = 0;
    for (size_t k = 0; k < grid.w.size(); ++k)
        if (grid.inside[k]) {
            ++insideCount;
            quiet += omega * omega * std::abs(grid.w[k]) / g <= 1.0;
            inBand += std::abs(grid.w[k]) <= band;
        }
    r.quietAreaFraction = insideCount > 0 ? static_cast<double>(quiet) / insideCount : 0.0;
    r.bandAreaFraction = insideCount > 0 ? static_cast<double>(inBand) / insideCount : 0.0;
    auto power = mechanics::harmonicPower(model, system, r.field, {force}, omega, settings.damping);
    if (!power)
        return Failure::failure(power.message());
    r.power = power.value();

    // The grains.
    GrainModel grainModel = spec.grains;
    grainModel.frequencyHz = spec.frequencyHz;
    GrainRandom random(spec.seed);
    GrainPopulation grains;
    if (initialGrains) {
        grains.position = *initialGrains;
    } else {
        while (grains.position.size() < static_cast<size_t>(spec.grainCount)) {
            const Eigen::Vector2d p(lo.x() + random.uniform() * (hi.x() - lo.x()), lo.y() + random.uniform() * (hi.y() - lo.y()));
            if (sampler.inside(p))
                grains.position.push_back(p);
        }
    }
    grains.clock.assign(grains.position.size(), 0.0);
    grains.state.assign(grains.position.size(), GrainState::Hopping);
    for (size_t i = 0; i < grains.position.size(); ++i)
        if (!sampler.inside(grains.position[i]))
            grains.state[i] = GrainState::Lost;
    const auto amplitude = [&grid](const Eigen::Vector2d& p) { return std::abs(grid.at(p)); };
    const auto inside = [&sampler](const Eigen::Vector2d& p) { return sampler.inside(p); };
    const auto record = [&](double time, const GrainStep& step, double interval) {
        ChladniFrame f;
        f.time = time;
        f.hops = step.hops;
        f.grainPower = interval > 0.0 ? step.energy / interval : 0.0;
        int onPlate = 0, resting = 0, collected = 0;
        for (size_t i = 0; i < grains.position.size(); ++i) {
            f.position.push_back(onSurface(spec.plate, grains.position[i]));
            const double a = amplitude(grains.position[i]), gamma = omega * omega * a / g;
            f.gamma.push_back(static_cast<float>(gamma));
            GrainState s = grains.state[i];
            if (s != GrainState::Lost) {
                s = gamma <= 1.0 ? GrainState::AtRest : GrainState::Hopping;
                ++onPlate;
                resting += s == GrainState::AtRest;
                collected += a <= band;
            }
            f.state.push_back(static_cast<std::uint8_t>(s));
        }
        f.collected = onPlate > 0 ? static_cast<double>(collected) / onPlate : 0.0;
        f.atRest = onPlate > 0 ? static_cast<double>(resting) / onPlate : 0.0;
        r.frames.push_back(std::move(f));
    };
    record(0.0, GrainStep{}, 0.0);
    for (int k = 1; k <= spec.frames; ++k) {
        const double t0 = spec.duration * (k - 1) / spec.frames, t1 = spec.duration * k / spec.frames;
        const GrainStep step = advanceGrains(grains, t1, grainModel, amplitude, inside, random);
        r.lost += step.lost;
        record(t1, step, t1 - t0);
        r.grainPowerMax = std::max(r.grainPowerMax, r.frames.back().grainPower);
    }
    r.finalPositions = grains.position;

    // Energy: the plate's own balance, and the grains' take-off energy (one-way).
    multiphysics::EnergyLedger ledger(multiphysics::BalanceMode::SteadyPower);
    ledger.add({"plate", "mechanical", multiphysics::TermKind::Input, "harmonic point force at the drive point", r.power.input, "", ""});
    ledger.add({"plate", "mechanical", multiphysics::TermKind::Dissipated, "structural damping (loss factor)", r.power.dissipated, "", ""});
    ledger.add({"plate", "mechanical", multiphysics::TermKind::TransferOut, "grain take-offs (largest frame)", r.grainPowerMax, "",
                "not in the plate's response: the coupling is one-way"});
    ledger.add({"grains", "granular", multiphysics::TermKind::TransferIn, "grain take-offs (largest frame)", r.grainPowerMax, "", ""});
    ledger.add({"grains", "granular", multiphysics::TermKind::Dissipated, "inelastic landings", r.grainPowerMax, "", ""});
    multiphysics::TransferRecord transfer;
    transfer.coupling = "plate-grains";
    transfer.model = "chladni.hop-diffusion";
    transfer.sourceParticipant = "plate";
    transfer.sourceDomain = "mechanical";
    transfer.destinationParticipant = "grains";
    transfer.destinationDomain = "granular";
    transfer.mechanism = "take-off kinetic energy of hopping grains";
    transfer.amount = transfer.sourceIntegral = transfer.targetIntegral = r.grainPowerMax;
    transfer.unit = "W";
    transfer.method = "one-way";
    transfer.approximation = "the plate's response does not include the grains' load";
    ledger.add(transfer);
    ledger.setSolverResidual("plate", r.power.residual());
    r.audit = ledger.audit(spec.couplingBound);
    r.couplingError = r.power.input > 0.0 ? r.grainPowerMax / r.power.input : 0.0;
    r.audit.attribution.push_back("one-way coupling: the grains take " + number(100.0 * r.couplingError) +
                                  " % of the input power, which the plate's response does not lose");

    // Validity and assumptions.
    if (r.couplingError > spec.couplingBound) {
        r.withinValidity = false;
        r.validity.push_back("outside the model: the grains take " + number(100.0 * r.couplingError) + " % of the input power (bound " +
                             number(100.0 * spec.couplingBound) + " %): their load would change the plate's response");
    }
    if (r.gammaMax <= 1.0)
        r.validity.push_back("the peak acceleration stays below one g everywhere (" + number(r.gammaMax) + " g): no grain leaves the plate");
    if (r.gammaMax > std::sqrt(1.0 + std::numbers::pi * std::numbers::pi))
        r.validity.push_back("above " + number(std::sqrt(1.0 + std::numbers::pi * std::numbers::pi)) +
                             " g a flight spans more than one period: the hop stands for a mean hop of the take-off speed's scale; "
                             "where the grains collect does not depend on it, the time the pattern takes does");
    r.assumptions = {
        "Level 2 reduced-order grain transport: grains stay where the plate's peak acceleration is at most one g and hop elsewhere "
        "(take-off speed omega |W| sqrt(1 - 1/Gamma^2), ballistic flight, a random horizontal hop of length 2 e v^2 / g)",
        "the horizontal ratio e = " + number(spec.grains.horizontalRatio) + " is stated, not calibrated: it sets the time scale, not the pattern",
        "the hop vanishes as the peak acceleration falls to one g: grains gather along the edges of the quiet band (Gamma <= 1) and "
        "enter it only by an overshooting hop; the pattern is measured in the nodal band (|W| <= " + number(100.0 * spec.nodalBand) +
            " % of the largest deflection)",
        "neglected: grain-grain collisions and the layer's thickness, rolling and sliding below one g, drift from the local slope, air drag "
        "and air streaming (light powders gather at antinodes instead), the grains' load on the plate (one-way, its error reported)",
        std::string(spec.grains.rim ? "a rim returns a grain that would leave the plate to its take-off point"
                                    : "free edges: a grain that hops over an edge is lost and counted"),
    };
    r.notes.insert(r.notes.end(), r.plate.notes.begin(), r.plate.notes.end());
    r.notes.push_back("deflection sampled on a " + std::to_string(grid.nx) + " x " + std::to_string(grid.ny) + " grid (" +
                      number(grid.spacing * 1e3) + " mm) from the elements' interpolation; bilinear between samples");
    return r;
}

Result<visualization::ParticleDataset> chladniGrains(std::shared_ptr<const ChladniResult> result)
{
    namespace vis = visualization;
    if (!result || result->frames.empty())
        return Result<vis::ParticleDataset>::failure("no Chladni run");
    if (result->frames.front().position.empty())
        return Result<vis::ParticleDataset>::failure("the run has no grains");
    vis::ParticleDataset d;
    d.id = "chladni-grains";
    d.name = "grains on the plate";
    d.simulated = true;
    d.representation = "grain";
    d.persistentIdentity = true;
    vis::Metadata& m = d.metadata;
    m.sourceSolver = "coupling.chladni (triangular Kirchhoff plate, direct harmonic response; hop-diffusion grain transport)";
    m.sourceResult = "Chladni run at " + number(result->frequencyHz, 5) + " Hz";
    m.quantity = {"position", "grain position", "m"};
    m.time.kind = result->frames.size() > 1 ? vis::TimeKind::Series : vis::TimeKind::Static;
    m.time.origin = "simulated time from the start of the drive";
    m.resolution = std::to_string(result->frames.front().position.size()) + " grains, " + std::to_string(result->frames.size()) + " frames";
    m.interpolation = vis::Interpolation::None;
    m.computedPrecision = "double";
    m.provenance = vis::Provenance::Computed;
    m.declareUnknown("uncertainty", "one stochastic realization (a stated seed): no statistical uncertainty of single positions");
    m.assumptions = result->assumptions;
    m.assumptions.insert(m.assumptions.begin(), result->fidelity);
    const auto owner = std::static_pointer_cast<const void>(result);
    vis::ParticleAttribute state;
    state.quantity = {"grain_state", "grain state", "1"};
    state.categories = {"hopping", "at rest (below one g)", "lost over the edge"};
    vis::ParticleAttribute gamma;
    gamma.quantity = {"peak_acceleration_ratio", "local peak acceleration of the plate / g", "1"};
    for (const ChladniFrame& f : result->frames) {
        vis::ParticleFrame frame;
        frame.time = f.time;
        frame.count = f.position.size();
        for (size_t k = 0; k < 3; ++k)
            frame.position[k] = vis::ValueView::wrap(owner, f.position.data()->data() + k, frame.count, sizeof(Vec3));
        d.frames.push_back(std::move(frame));
        state.frames.push_back({vis::ValueView::wrap(owner, f.state.data(), f.state.size())});
        gamma.frames.push_back({vis::ValueView::wrap(owner, f.gamma.data(), f.gamma.size())});
    }
    d.attributes = {std::move(state), std::move(gamma)};
    if (Status s = d.validate(); !s)
        return Result<vis::ParticleDataset>::failure(s.message());
    return d;
}

}  // namespace resonant::coupling
