#include "coupling/TrappingOptimization.h"

#include "coupling/AcousticAssembly.h"
#include "foundation/Units.h"
#include "optimization/Problem.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <sstream>

namespace resonant::coupling {

namespace opt = optimization;
using nlohmann::json;

namespace {

constexpr double kPi = units::pi;
constexpr double kNoTrap = 1.0;  // m: the position error reported when a target has no trap near it

std::string number(double x, int precision = 4)
{
    std::ostringstream s;
    s.precision(precision);
    s << x;
    return s.str();
}

json vec(const Vec3& x)
{
    return json::array({x.x(), x.y(), x.z()});
}

Result<std::vector<Vec3>> points(const json& a, const std::string& what)
{
    using R = Result<std::vector<Vec3>>;
    if (!a.is_array())
        return R::failure(what + " must be a list of [x, y, z]");
    std::vector<Vec3> out;
    for (const auto& p : a) {
        if (!p.is_array() || p.size() != 3 || !p[0].is_number() || !p[1].is_number() || !p[2].is_number())
            return R::failure(what + " must be a list of [x, y, z] in metres");
        out.emplace_back(p[0].get<double>(), p[1].get<double>(), p[2].get<double>());
    }
    return out;
}

// The trap of `field` nearest `target` within a sixth of a wavelength (searched at a twentieth).
std::optional<Trap> trapNear(const RadiationForceModel& model, const acoustics::FieldEvaluator& field, const Vec3& target, const Vec3& gravity)
{
    const double wavelength = 2.0 * kPi / model.wavenumber();
    TrapSearchRegion region;
    region.lower = target - Vec3::Constant(wavelength / 6.0);
    region.upper = target + Vec3::Constant(wavelength / 6.0);
    region.spacing = wavelength / 20.0;
    auto search = findTraps(model, field, region, gravity);
    if (!search)
        return std::nullopt;
    std::optional<Trap> best;
    for (const Trap& t : search.value().traps)
        if (!best || (t.position - target).norm() < (best->position - target).norm())
            best = t;
    return best;
}

// The region the radiation model is checked over: each target and the points an eighth of a wavelength from
// it along every axis, where the trapped particle moves (at the trap itself the gradient force is only the
// weight it balances).
std::vector<Vec3> neighbourhood(const std::vector<Vec3>& targets, double wavelength)
{
    std::vector<Vec3> region;
    for (const Vec3& x : targets) {
        region.push_back(x);
        for (int axis = 0; axis < 3; ++axis)
            for (double sign : {-1.0, 1.0}) {
                Vec3 y = x;
                y[axis] += sign * wavelength / 8.0;
                region.push_back(y);
            }
    }
    return region;
}

TrappingSetup setupAt(const TrappingDesignProblem& p, const std::map<std::string, double, std::less<>>& bindings, std::string* error)
{
    TrappingSetup s = p.setup;
    for (const auto& [key, value] : bindings) {
        if (key == "frequency" && p.frequencyRange) {
            s.frequencyHz = value;
            continue;
        }
        const std::string prefix = "array/";
        if (key.rfind(prefix, 0) == 0 && key.size() > prefix.size()) {
            const auto slash = key.find('/', prefix.size());
            const std::string index = key.substr(prefix.size(), slash - prefix.size());
            const std::string what = slash == std::string::npos ? "" : key.substr(slash + 1);
            const size_t i = static_cast<size_t>(std::atoi(index.c_str()));
            if (what == "amplitude" && i < s.arrays.size() && index == std::to_string(i)) {
                s.arrays[i].amplitudePa = value;
                continue;
            }
        }
        if (error)
            *error = "the trapping adapter has no binding '" + key + "'";
    }
    return s;
}

}  // namespace

// --- the problem ---------------------------------------------------------------------------------

Result<TrappingDesignProblem> TrappingDesignProblem::fromConfiguration(const json& c)
{
    using R = Result<TrappingDesignProblem>;
    try {
        TrappingDesignProblem p;
        const std::string medium = c.value("medium", "air");
        if (medium == "air")
            p.fluid = airCarrier();
        else if (medium == "water")
            p.fluid = waterCarrier();
        else
            return R::failure("the medium '" + medium + "' is neither air nor water");
        const json a = c.value("arrays", json::object());
        const double f = a.value("frequency", 40e3), separation = a.value("separation", 0.06), pitch = a.value("pitch", 0.0105);
        const int n = a.value("elementsPerSide", 6);
        const double amplitude = a.value("amplitude", 1.5);
        p.maxAmplitude = a.value("maxAmplitude", amplitude);
        if (!(f > 0.0) || !(separation > 0.0) || !(pitch > 0.0) || n < 1 || !(amplitude > 0.0) || !(p.maxAmplitude >= amplitude))
            return R::failure("the arrays need a positive frequency, separation, pitch, element count and amplitude, and a rated "
                              "amplitude no lower than the nominal one");
        p.setup = opposedArrays(f, p.fluid.medium, separation, n, pitch, amplitude);
        if (Status s = p.setup.validate(); !s)
            return R::failure(s.message());
        if (c.contains("frequencyRange")) {
            const json r = c.at("frequencyRange");
            if (!r.is_array() || r.size() != 2 || !(r[0].get<double>() > 0.0) || !(r[1].get<double>() > r[0].get<double>()))
                return R::failure("the frequency range is [lower, upper] in Hz, lower below upper");
            p.frequencyRange = std::make_pair(r[0].get<double>(), r[1].get<double>());
            if (f < p.frequencyRange->first || f > p.frequencyRange->second)
                return R::failure("the nominal frequency lies outside the frequency range");
        }
        const json particle = c.value("particle", json::object());
        const std::string material = particle.value("material", "expanded polystyrene");
        const double radius = particle.value("radius", 0.5e-3);
        if (!(radius > 0.0))
            return R::failure("the particle's radius must be greater than zero");
        if (material == "expanded polystyrene") {
            p.particle = expandedPolystyreneBead(radius);
            p.material = expandedPolystyreneContact();
        } else if (material == "polystyrene") {
            p.particle = polystyreneParticle(radius);
            p.material = polystyreneContact();
        } else if (material == "silica") {
            p.particle = silicaParticle(radius);
            p.material = silicaContact();
        } else {
            return R::failure("the particle material '" + material + "' is none of expanded polystyrene, polystyrene, silica");
        }
        auto targets = points(c.value("targets", json::array()), "the targets");
        if (!targets)
            return R::failure(targets.message());
        p.targets = targets.value();
        if (p.targets.empty())
            return R::failure("there are no targets");
        p.tolerance = c.value("tolerance", radius);
        if (!(p.tolerance > 0.0))
            return R::failure("the tolerance must be greater than zero");
        const double wavelength = p.fluid.medium.soundSpeed / f;
        if (c.contains("start")) {
            auto start = points(c.at("start"), "the start");
            if (!start)
                return R::failure(start.message());
            p.start = start.value();
            if (p.start.size() != p.targets.size())
                return R::failure("the start has " + std::to_string(p.start.size()) + " particles for " + std::to_string(p.targets.size()) +
                                  " targets");
        } else {
            for (const Vec3& t : p.targets)
                p.start.push_back(t + Vec3(0.25 * wavelength, 0.0, 0.0));
        }
        const json program = c.value("program", json::object());
        p.captureTime = program.value("captureTime", p.captureTime);
        p.moveTime = program.value("moveTime", p.moveTime);
        p.holdTime = program.value("holdTime", p.holdTime);
        p.updateRate = program.value("updateRate", p.updateRate);
        if (!(p.captureTime > 0.0) || !(p.moveTime > 0.0) || !(p.holdTime > 0.0) || !(p.updateRate > 0.0))
            return R::failure("the program's capture, move and hold times and its update rate must be greater than zero");
        return p;
    } catch (const std::exception& e) {
        return R::failure(std::string("invalid trapping configuration: ") + e.what());
    }
}

json BindingLimit::toJson() const
{
    return {{"limit", limit}, {"targets", targets}, {"value", value}, {"bound", bound}, {"unit", unit}, {"statement", statement}};
}

json TrappingFeasibility::toJson() const
{
    json l = json::array();
    for (const BindingLimit& b : limits)
        l.push_back(b.toJson());
    return {{"feasible", feasible}, {"limits", l}};
}

TrappingFeasibility trappingFeasibility(const TrappingDesignProblem& p)
{
    TrappingFeasibility out;
    const auto add = [&](BindingLimit b) {
        out.feasible = false;
        out.limits.push_back(std::move(b));
    };
    const double c = p.fluid.medium.soundSpeed;
    const double fHigh = p.frequencyRange ? p.frequencyRange->second : p.setup.frequencyHz;
    const double fLow = p.frequencyRange ? p.frequencyRange->first : p.setup.frequencyHz;
    // Resolution.
    const double resolution = 0.5 * c / fHigh;
    for (size_t i = 0; i < p.targets.size(); ++i)
        for (size_t j = i + 1; j < p.targets.size(); ++j) {
            const double d = (p.targets[i] - p.targets[j]).norm();
            if (d < resolution)
                add({"resolution", {static_cast<int>(i), static_cast<int>(j)}, d, resolution, "m",
                     "targets " + std::to_string(i + 1) + " and " + std::to_string(j + 1) + " are " + number(d * 1e3) +
                         " mm apart, closer than half the shortest wavelength (" + number(resolution * 1e3) +
                         " mm, the spacing of a standing wave's nodes): one field cannot hold both"});
        }
    // Region: on the radiating side of every array by half a wavelength, and within its aperture.
    const double halfWave = 0.5 * c / fLow;
    for (size_t i = 0; i < p.targets.size(); ++i)
        for (const PhasedArray& a : p.setup.arrays) {
            const Vec3 r = p.targets[i] - a.centre;
            const double ahead = r.dot(a.facing);
            const double beside = (r - ahead * a.facing).cwiseAbs().maxCoeff();
            const double aperture = 0.5 * (std::max(a.rows, a.columns) - 1) * a.pitch;
            if (ahead < halfWave)
                add({"region", {static_cast<int>(i)}, ahead, halfWave, "m",
                     "target " + std::to_string(i + 1) + " is " + number(ahead * 1e3) + " mm in front of " + a.name +
                         ", nearer than half a wavelength (" + number(halfWave * 1e3) + " mm): outside the space the arrays trap in"});
            else if (beside > aperture)
                add({"region", {static_cast<int>(i)}, beside, aperture, "m",
                     "target " + std::to_string(i + 1) + " is " + number(beside * 1e3) + " mm beside the axis of " + a.name +
                         ", beyond its aperture (" + number(aperture * 1e3) + " mm)"});
        }
    // Validity, at the frequencies the problem can take.
    for (double f : {fLow, fHigh}) {
        auto model = RadiationForceModel::create(p.particle, p.fluid, f);
        if (!model) {
            add({"validity", {}, p.particle.radius, 0.0, "m",
                 "the particle is outside the radiation model's validity at " + number(f / 1e3) + " kHz: " + model.message()});
            return out;
        }
    }
    // Trap force: each target alone, its drive designed at the rated amplitude.
    auto model = RadiationForceModel::create(p.particle, p.fluid, p.setup.frequencyHz);
    TrappingSetup rated = p.setup;
    for (PhasedArray& a : rated.arrays)
        a.amplitudePa = p.maxAmplitude;
    const double weight = std::abs(p.particle.mass() - p.fluid.medium.density * p.particle.volume()) * p.gravity.norm();
    for (size_t i = 0; i < p.targets.size(); ++i) {
        bool outside = false;
        for (const BindingLimit& b : out.limits)
            outside = outside || (b.limit == "region" && b.targets.front() == static_cast<int>(i));
        if (outside)
            continue;
        // The trap designed without the weight, and its holding force (the largest upward radiation force
        // within half a wavelength below it), against the weight.
        auto design = designDrive(rated, model.value(), {p.targets[i]}, Vec3::Zero());
        if (!design)
            continue;
        auto field = trappingField(rated, design.value().drive);
        if (!field)
            continue;
        if (Status s = model.value().checkRegion(*field.value(), neighbourhood({p.targets[i]}, p.fluid.medium.soundSpeed / p.setup.frequencyHz)); !s) {
            add({"validity", {static_cast<int>(i)}, 0.0, 0.0, "", "target " + std::to_string(i + 1) + ": " + s.message()});
            continue;
        }
        const std::optional<Trap> t = trapNear(model.value(), *field.value(), p.targets[i], Vec3::Zero());
        double holding = 0.0;
        if (t) {
            const Vec3 up = p.gravity.norm() > 0.0 ? Vec3(-p.gravity.normalized()) : Vec3(Vec3::UnitZ());
            const double wavelength = 2.0 * kPi / model.value().wavenumber();
            for (int k = 1; k <= 40; ++k)
                holding = std::max(holding, model.value().force(*field.value(), t->position - (0.5 * wavelength * k / 40.0) * up).dot(up));
        }
        if (holding < weight) {
            const double needed = holding > 0.0 ? p.maxAmplitude * std::sqrt(weight / holding) : 0.0;
            add({"trap force", {static_cast<int>(i)}, weight, holding, "N",
                 "target " + std::to_string(i + 1) + ": the buoyant weight " + number(weight) + " N exceeds the largest holding force " +
                     number(holding) + " N of a trap designed there alone at the elements' rated " + number(p.maxAmplitude) +
                     " Pa at 1 m" + (needed > 0.0 ? "; it would need about " + number(needed) + " Pa at 1 m" : "; no trap forms there")});
        }
    }
    return out;
}

// --- the adapter -----------------------------------------------------------------------------------

namespace {

class TrappingAdapter final : public opt::DesignEvaluator {
public:
    TrappingAdapter(TrappingDesignProblem problem, json configuration)
        : p_(std::move(problem)), config_(std::move(configuration)), feasibility_(trappingFeasibility(p_))
    {
        key_ = opt::contentKey(json{{"adapter", kTrappingAdapterId}, {"configuration", config_}});
        opt::Capabilities& c = capabilities_;
        c.adapterId = kTrappingAdapterId;
        c.domain = "acoustic";
        c.version = "1";
        c.threadSafe = true;
        for (size_t i = 0; i < p_.setup.arrays.size(); ++i) {
            opt::DesignVariable v;
            v.id = v.binding = "array/" + std::to_string(i) + "/amplitude";
            v.label = p_.setup.arrays[i].name + ": element amplitude";
            v.unit = "Pa";
            v.role = opt::VariableRole::Amplitude;
            v.lower = 0.0;
            v.upper = p_.maxAmplitude;
            v.initial = p_.setup.arrays[i].amplitudePa;
            c.variables.push_back(v);
        }
        if (p_.frequencyRange) {
            opt::DesignVariable v;
            v.id = v.binding = "frequency";
            v.label = "frequency";
            v.unit = "Hz";
            v.role = opt::VariableRole::Frequency;
            v.lower = p_.frequencyRange->first;
            v.upper = p_.frequencyRange->second;
            v.initial = p_.setup.frequencyHz;
            c.variables.push_back(v);
        }
        const std::vector<std::string> both = {kTrappingGorkovModel, kTrappingAssemblyModel}, assembly = {kTrappingAssemblyModel};
        const auto q = [&](std::string key, std::string label, std::string unit, std::string definition, const std::vector<std::string>& models) {
            c.quantities.push_back({std::move(key), std::move(label), std::move(unit), std::move(definition), "", models, false});
        };
        q("targets.feasible", "Targets feasible", "", "1 when the targets violate no binding limit (resolution, region, validity, trap force)", both);
        q("trap.held", "Every target held", "", "1 when every target has a trap within the tolerance whose holding force exceeds the weight", both);
        q("trap.positionError", "Trap position error", "m", "the largest distance from a target to the nearest trap of the designed field", both);
        q("trap.offset", "Equilibrium offset", "m", "the design's largest |F + W| / k_min over the targets", both);
        q("trap.stiffness", "Weakest trap stiffness", "N/m", "the smallest stiffness eigenvalue of the traps at the targets", both);
        q("trap.holdingRatio", "Smallest holding ratio", "", "the smallest holding force over the buoyant weight", both);
        q("trap.depth", "Smallest trap depth", "J", "the lowest barrier of the traps at the targets", both);
        q("trap.sideTraps", "Side traps", "", "traps within a quarter wavelength of the targets' box that are at no target", both);
        q("field.peakPressure", "Peak pressure at the targets", "Pa", "the largest pressure amplitude at a target", both);
        q("power.radiated", "Radiated acoustic power", "W", "(2 pi / (rho c)) sum Re(A_i A_j*) sinc(k d_ij) over the elements", both);
        q("assembly.positionError", "Assembly position error", "m", "the largest target error at the end of the hold", assembly);
        q("assembly.meanError", "Assembly mean error", "m", "the mean target error at the end of the hold", assembly);
        q("assembly.time", "Assembly time", "s", "the last particle's arrival within the tolerance (the capture, move and hold time when one never arrives)", assembly);
        q("assembly.placed", "Particles placed", "", "particles within the tolerance at the end of the hold", assembly);
        q("assembly.lost", "Particles lost", "", "particles that left the region", assembly);
        q("assembly.collisions", "Collisions", "", "contacts between particles and with walls", assembly);
        q("assembly.energy", "Control energy", "J", "the radiated acoustic power over the program", assembly);
        q("assembly.stiffness", "Holding stiffness", "N/m", "the holding field's weakest trap at the targets", assembly);
        c.models.push_back({kTrappingGorkovModel, "Designed drive and Gor'kov traps", "1", opt::Fidelity::Analytical,
                            {"free-field point sources", "Gor'kov's potential on small spheres", "the drive's phases designed for the targets"},
                            true, "", 0.5});
        c.models.push_back({kTrappingAssemblyModel, "Designed drives and the particle dynamics", "1", opt::Fidelity::Reduced,
                            {"free-field point sources", "Gor'kov's force, Schiller-Naumann drag, Hertz contact",
                             "the drive designed at every update of the program"},
                            true, "", 5.0});
        const double wavelength = p_.fluid.medium.soundSpeed / p_.setup.frequencyHz;
        c.constants = {{"wavelength", wavelength}, {"tolerance", p_.tolerance}, {"maxAmplitude", p_.maxAmplitude}};
        opt::DesignConstraint feasible;
        feasible.id = "targets-feasible";
        feasible.label = "the targets violate no binding limit";
        feasible.quantity = "targets.feasible";
        feasible.relation = opt::Relation::AtLeast;
        feasible.limit = 1.0;
        c.requiredConstraints.push_back({feasible, "targets that violate a binding limit have no drive that traps them"});
        opt::DesignConstraint held;
        held.id = "trap-held";
        held.label = "every target holds its particle";
        held.quantity = "trap.held";
        held.relation = opt::Relation::AtLeast;
        held.limit = 1.0;
        c.requiredConstraints.push_back({held, "a drive that does not hold a particle at every target is not a solution"});
        c.limitations = {"the phases are designed inside each evaluation (phase-only, at the bound amplitudes): they are not variables of the search",
                         "no binding is a particle position: the traps are found in the computed field and the particles integrated",
                         "free-field point sources: no transducer directivity or crosstalk; Gor'kov's small-sphere force (Level 2)",
                         "a simulation: a design has not been built or measured"};
        for (const BindingLimit& b : feasibility_.limits)
            c.limitations.push_back("infeasible targets (" + b.limit + "): " + b.statement);
    }

    const opt::Capabilities& capabilities() const override { return capabilities_; }
    const std::string& snapshotKey() const override { return key_; }

    opt::Evaluation evaluate(const std::map<std::string, double, std::less<>>& bindings, const std::string& modelId, JobContext* context) const override
    {
        const auto started = std::chrono::steady_clock::now();
        opt::Evaluation e;
        e.model.modelId = modelId;
        e.model.version = "1";
        e.model.adapterId = kTrappingAdapterId;
        e.model.adapterVersion = "1";
        e.model.snapshotKey = key_;
        const auto finish = [&](opt::Evaluation::Status status, const std::string& message) {
            e.status = status;
            e.message = message;
            e.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
            return e;
        };
        if (modelId != kTrappingGorkovModel && modelId != kTrappingAssemblyModel)
            return finish(opt::Evaluation::Status::Refused, "the trapping adapter evaluates with trapping.gorkov or trapping.assembly, not '" + modelId + "'");
        const opt::ModelInfo* info = capabilities_.model(modelId);
        e.model.modelName = info->name;
        e.model.fidelity = info->fidelity;
        e.model.assumptions = info->assumptions;
        std::string error;
        const TrappingSetup setup = setupAt(p_, bindings, &error);
        if (!error.empty())
            return finish(opt::Evaluation::Status::InvalidDesign, error);
        if (Status s = setup.validate(); !s)
            return finish(opt::Evaluation::Status::InvalidDesign, s.message());
        e.model.settings = {{"frequency", setup.frequencyHz}, {"elements", setup.elementCount()}};
        e.details["limits"] = feasibility_.toJson();
        e.quantities["targets.feasible"] = feasibility_.feasible ? 1.0 : 0.0;
        for (const BindingLimit& b : feasibility_.limits)
            e.notes.push_back("infeasible targets (" + b.limit + "): " + b.statement);
        auto model = RadiationForceModel::create(p_.particle, p_.fluid, setup.frequencyHz);
        if (!model)
            return finish(opt::Evaluation::Status::Refused, "refused: " + model.message());
        // The drive designed for the targets.
        auto design = designDrive(setup, model.value(), p_.targets, p_.gravity);
        if (!design)
            return finish(opt::Evaluation::Status::Failed, design.message());
        const DriveDesign& d = design.value();
        auto field = trappingField(setup, d.drive);
        if (!field)
            return finish(opt::Evaluation::Status::Failed, field.message());
        const acoustics::FieldEvaluator& F = *field.value();
        if (Status s = model.value().checkRegion(F, neighbourhood(p_.targets, setup.medium.soundSpeed / setup.frequencyHz)); !s)
            return finish(opt::Evaluation::Status::Refused, "refused: " + s.message());
        double positionError = 0.0, offset = 0.0, stiffness = std::numeric_limits<double>::infinity();
        double holding = std::numeric_limits<double>::infinity(), depth = std::numeric_limits<double>::infinity(), peak = 0.0;
        bool held = true;
        json traps = json::array();
        for (size_t t = 0; t < p_.targets.size(); ++t) {
            offset = std::max(offset, d.netForce[t].norm() / std::max(d.stiffness[t].minCoeff(), 1e-300));
            peak = std::max(peak, std::abs(F.pressure(p_.targets[t])));
            const std::optional<Trap> trap = trapNear(model.value(), F, p_.targets[t], p_.gravity);
            const double err = trap ? (trap->position - p_.targets[t]).norm() : kNoTrap;
            positionError = std::max(positionError, err);
            if (!trap) {
                held = false;
                stiffness = holding = depth = 0.0;
                traps.push_back({{"target", vec(p_.targets[t])}, {"trap", nullptr}});
                continue;
            }
            held = held && err <= p_.tolerance && trap->holdingRatio >= 1.0 && trap->stiffnessValues.minCoeff() > 0.0;
            stiffness = std::min(stiffness, trap->stiffnessValues.minCoeff());
            holding = std::min(holding, trap->holdingRatio);
            depth = std::min(depth, trap->depth);
            traps.push_back({{"target", vec(p_.targets[t])}, {"trap", vec(trap->position)}, {"error", err}, {"stiffness", vec(trap->stiffnessValues)},
                             {"holdingRatio", trap->holdingRatio}, {"depth", trap->depth}});
        }
        // Side traps around the targets.
        const double wavelength = 2.0 * kPi / model.value().wavenumber();
        TrapSearchRegion box;
        box.lower = box.upper = p_.targets.front();
        for (const Vec3& x : p_.targets) {
            box.lower = box.lower.cwiseMin(x);
            box.upper = box.upper.cwiseMax(x);
        }
        box.lower -= Vec3::Constant(0.25 * wavelength);
        box.upper += Vec3::Constant(0.25 * wavelength);
        box.spacing = wavelength / 12.0;
        int side = 0;
        if (auto search = findTraps(model.value(), F, box, p_.gravity, 293.15, context))
            for (const Trap& t : search.value().traps) {
                bool atTarget = false;
                for (const Vec3& x : p_.targets)
                    atTarget = atTarget || (t.position - x).norm() <= std::max(p_.tolerance, wavelength / 8.0);
                side += atTarget ? 0 : 1;
            }
        std::vector<Vec3> positions;
        for (const auto& s : F.sources())
            positions.push_back(s.position);
        std::vector<Complex> amplitudes;
        for (const auto& s : F.sources())
            amplitudes.push_back(s.amplitude);
        const double power = radiatedPower(positions, amplitudes, setup.frequencyHz, setup.medium) * (setup.wall ? 0.5 : 1.0);
        e.quantities["trap.held"] = held ? 1.0 : 0.0;
        e.quantities["trap.positionError"] = positionError;
        e.quantities["trap.offset"] = offset;
        e.quantities["trap.stiffness"] = stiffness;
        e.quantities["trap.holdingRatio"] = holding;
        e.quantities["trap.depth"] = depth;
        e.quantities["trap.sideTraps"] = side;
        e.quantities["field.peakPressure"] = peak;
        e.quantities["power.radiated"] = power;
        json drive = json::array();
        for (const Complex& z : d.drive)
            drive.push_back({z.real(), z.imag()});
        e.details["traps"] = traps;
        e.details["drive"] = drive;
        e.details["design"] = {{"objective", d.objective}, {"startObjective", d.startObjective}, {"iterations", d.iterations}, {"converged", d.converged}};
        if (!held)
            e.notes.push_back("not every target holds its particle: the largest position error is " + number(positionError * 1e3) +
                              " mm and the smallest holding ratio " + number(holding));
        if (modelId == kTrappingAssemblyModel) {
            AssemblySettings a;
            a.setup = setup;
            a.particle = p_.particle;
            a.material = p_.material;
            a.fluid = p_.fluid;
            a.gravity = p_.gravity;
            a.target = objectTarget("targets", p_.targets, p_.tolerance);
            a.initialPositions = p_.start;
            a.reconfigured.reset();
            a.captureTime = p_.captureTime;
            a.moveTime = p_.moveTime;
            a.holdTime = p_.holdTime;
            a.rampDownTime = 0.0;
            a.offTime = 0.0;
            a.updateRate = p_.updateRate;
            a.framesPerSecond = 1000;  // arrival times to a millisecond
            // The region: the arrays' aperture across, and up to two element radii from their planes (the
            // point sources' near-source limit).
            double lateral = 0.0, axial = 0.5 * (setup.arrays.front().centre - setup.arrays.back().centre).norm();
            for (const PhasedArray& arr : setup.arrays) {
                lateral = std::max(lateral, 0.5 * std::max(arr.rows, arr.columns) * arr.pitch);
                axial = std::min(axial, 0.5 * (setup.arrays.front().centre - setup.arrays.back().centre).norm() - 2.0 * arr.elementRadius);
            }
            a.regionLower = -Vec3(lateral, lateral, axial);
            a.regionUpper = Vec3(lateral, lateral, axial);
            auto run = runAssembly(a, context);
            if (!run)
                return finish(opt::Evaluation::Status::Failed, "the assembly: " + run.message());
            const AssemblyMetrics& m = run.value().metrics;
            const double program = p_.captureTime + p_.moveTime + p_.holdTime;
            e.quantities["assembly.positionError"] = m.largestError;
            e.quantities["assembly.meanError"] = m.meanError;
            e.quantities["assembly.time"] = m.placed == m.particles && m.assemblyTime >= 0.0 ? m.assemblyTime : program;
            e.quantities["assembly.placed"] = m.placed;
            e.quantities["assembly.lost"] = m.lost;
            e.quantities["assembly.collisions"] = static_cast<double>(m.collisions + m.wallCollisions);
            e.quantities["assembly.energy"] = m.controlEnergy;
            e.quantities["assembly.stiffness"] = m.weakestStiffness;
            e.details["assembly"] = {{"verdict", run.value().verdict}, {"arrivalTimes", m.arrivalTimes}, {"designs", run.value().designs}};
            if (!run.value().assembled)
                e.notes.push_back(run.value().verdict);
        }
        return finish(opt::Evaluation::Status::Ok, "");
    }

    Status apply(const std::map<std::string, double, std::less<>>&, Project&) const override
    {
        return Status::failure("the trapping adapter designs the drive of a configuration, not of a project: there is nothing to write into "
                               "one (the drive is in the evaluation's details)");
    }

private:
    TrappingDesignProblem p_;
    json config_;
    TrappingFeasibility feasibility_;
    opt::Capabilities capabilities_;
    std::string key_;
};

}  // namespace

Result<std::shared_ptr<const opt::DesignEvaluator>> bindTrappingAdapter(const json&, const json& configuration)
{
    using R = Result<std::shared_ptr<const opt::DesignEvaluator>>;
    auto problem = TrappingDesignProblem::fromConfiguration(configuration);
    if (!problem)
        return R::failure(problem.message());
    return R(std::shared_ptr<const opt::DesignEvaluator>(std::make_shared<TrappingAdapter>(std::move(problem.value()), configuration)));
}

json trappingTemplateConfiguration()
{
    return {{"arrays", {{"frequency", 40e3}, {"separation", 0.06}, {"elementsPerSide", 6}, {"pitch", 0.0105}, {"amplitude", 1.5}, {"maxAmplitude", 3.0}}},
            {"medium", "air"},
            {"particle", {{"material", "expanded polystyrene"}, {"radius", 0.5e-3}}},
            {"targets", {{-0.003, 0.0, 0.001}, {0.003, 0.0, -0.001}}},
            {"tolerance", 0.5e-3}};
}

void registerTrappingOptimization(opt::AdapterRegistry& registry)
{
    registry.add(kTrappingAdapterId, "Trapping fields (designed drives, Gor'kov traps, the particle assembly)", bindTrappingAdapter);
    registry.addTemplate(
        {"acoustic.trapping.amplitudes", "Trapping field: the arrays' drive for target traps",
         "Trade the arrays' radiated power against the weakest trap's stiffness for traps at two targets of the reference levitator: "
         "each array's element amplitude is a variable, the phases are designed for the targets in every evaluation, and the "
         "Pareto front is checked by the particle assembly. No particle position is a variable.",
         kTrappingAdapterId, [](const Project&) -> Result<json> {
             using R = Result<json>;
             const json config = trappingTemplateConfiguration();
             auto ev = bindTrappingAdapter(json::object(), config);
             if (!ev)
                 return R::failure(ev.message());
             opt::OptimizationProblem p;
             p.id = "trapping-amplitudes";
             p.name = "The arrays' drive for two traps";
             p.adapterId = kTrappingAdapterId;
             p.adapterConfig = config;
             p.modelId = kTrappingGorkovModel;
             p.validationModelId = kTrappingAssemblyModel;
             for (const opt::DesignVariable& v : ev.value()->capabilities().variables) {
                 opt::DesignVariable x = v;
                 x.lower = 0.25 * v.upper;
                 p.space.variables.push_back(x);
             }
             opt::Objective power;
             power.id = "power";
             power.label = "Radiated acoustic power";
             power.quantity = "power.radiated";
             power.sense = opt::Sense::Minimize;
             power.scale = 0.01;
             power.unit = "W";
             opt::Objective stiffness;
             stiffness.id = "stiffness";
             stiffness.label = "Weakest trap stiffness";
             stiffness.quantity = "trap.stiffness";
             stiffness.sense = opt::Sense::Maximize;
             stiffness.scale = 1e-3;
             stiffness.unit = "N/m";
             p.objectives = {power, stiffness};
             p.algorithm.algorithm = "nsga2";
             p.algorithm.maxEvaluations = 48;
             return R(opt::toJson(p));
         }});
}

}  // namespace resonant::coupling
