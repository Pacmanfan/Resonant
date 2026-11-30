#include "coupling/AdaptiveStudies.h"

#include "coupling/AdaptiveStudySupport.h"

#include "simulation/Job.h"

#include <algorithm>
#include <cmath>

namespace resonant::coupling {

using nlohmann::json;
using RJ = Result<json>;

namespace {

using namespace adaptive;

int fromIndex(const oscillators::NonlinearNetwork& net, const json& element, const char* what)
{
    if (!element.contains("from") || element.at("from").is_null())
        throw std::runtime_error(std::string(what) + " needs a 'from' coordinate");
    return coordinateIndex(net, element.at("from"), what);
}

std::vector<dynamics::SchedulePoint> schedule(const json& v, const char* what)
{
    std::vector<dynamics::SchedulePoint> out;
    if (v.is_number()) {
        out.push_back({0.0, v.get<double>()});
        return out;
    }
    if (!v.is_array())
        throw std::runtime_error(std::string("the ") + what + " of an excitation is a number or a list of [time, value] pairs");
    for (const json& p : v) {
        if (!p.is_array() || p.size() != 2 || !p[0].is_number() || !p[1].is_number())
            throw std::runtime_error(std::string("the ") + what + " schedule of an excitation is a list of [time, value] pairs");
        out.push_back({p[0].get<double>(), p[1].get<double>()});
    }
    return out;
}

json scheduleJson(const std::vector<dynamics::SchedulePoint>& s)
{
    json out = json::array();
    for (const auto& p : s)
        out.push_back({p.time, p.value});
    return out;
}

// --- nonlinear-transient -------------------------------------------------------------------

using TransientStudy = adaptive::TransientSetup;

Result<TransientStudy> parseTransient(const json& study)
{
    return parseTransientSetup(study, "nonlinear-transient", "Nonlinear transient", {});
}

RJ runTransient(const json& study, JobContext* context)
{
    auto parsed = parseTransient(study);
    if (!parsed)
        return RJ::failure(parsed.message());
    TransientStudy t = parsed.take();
    const int n = t.network.linear.size();
    const dynamics::Excitation& ex = t.excitation;
    const int coordinate = t.coordinate;
    if (!ex.empty())
        t.options.force = [&ex, coordinate, n](double time) {
            std::vector<double> f(static_cast<size_t>(n), 0.0);
            f[static_cast<size_t>(coordinate)] = ex.value(time);
            return f;
        };
    auto run = oscillators::integrate(t.network, t.options, context);
    if (!run)
        return RJ::failure(run.message());
    const oscillators::NonlinearRecord& r = run.value();
    const auto& names = t.network.linear.names;

    json series = {{"time", r.time}, {"supplied", r.supplied}, {"dissipated", r.dissipated}, {"kinetic", r.kinetic}, {"potential", r.potential},
                   {"couplingEnergy", r.couplingEnergy}, {"displacement", json::object()}, {"velocity", json::object()}, {"energy", json::object()}};
    std::vector<double> excitation;
    for (double time : r.time)
        excitation.push_back(ex.value(time));
    series["excitation"] = excitation;
    json metrics = json::object();
    for (int i = 0; i < n; ++i) {
        const auto& x = r.displacement[static_cast<size_t>(i)];
        series["displacement"][names[static_cast<size_t>(i)]] = x;
        series["velocity"][names[static_cast<size_t>(i)]] = r.velocity[static_cast<size_t>(i)];
        series["energy"][names[static_cast<size_t>(i)]] = r.energy[static_cast<size_t>(i)];
        double peak = 0.0;
        for (double v : x)
            peak = std::max(peak, std::abs(v));
        metrics["peakDisplacement." + names[static_cast<size_t>(i)]] = peak;
    }
    json elements = json::array();
    for (const auto& e : r.elements)
        elements.push_back({{"name", e.name}, {"kind", e.kind}, {"conservative", e.conservative}, {"work", e.work}, {"stored", e.stored}, {"force", e.force}});
    metrics["suppliedEnergy"] = r.supplied.back();
    metrics["dissipatedEnergy"] = r.dissipated.back();
    metrics["storedEnergy"] = r.kinetic.back() + r.potential.back();
    metrics["initialStoredEnergy"] = r.kinetic.front() + r.potential.front();
    metrics["energyResidual"] = r.residual;
    metrics["energyResidualAbsolute"] = r.residualAbsolute;
    metrics["elementEnergyResidual"] = r.elementResidual;

    json out = {{"format", kAdaptiveResultFormat},
                {"version", kAdaptiveResultVersion},
                {"kind", "nonlinear-transient"},
                {"study", t.normalized},
                {"provenance", "computed (simulation of a lumped model; no measurement)"},
                {"units", {{"time", "s"}, {"displacement", t.network.coordinateUnit}, {"velocity", t.network.coordinateUnit + "/s"}, {"energy", "J"},
                           {"excitation", t.network.forceUnit}}},
                {"series", series},
                {"elements", elements},
                {"metrics", metrics},
                {"dissipatedByMechanism", r.dissipatedByMechanism},
                {"diagnostics", toJson(r.diagnostics)},
                {"warnings", r.diagnostics.warnings}};
    out["diagnostics"]["step"] = r.step;
    out["study"]["solver"]["step"] = r.step > 0.0 ? r.step : t.options.solver.step;  // the step actually used
    if (auto model = oscillators::stateModel(t.network))
        out["model"] = toJson(model.value());

    if (t.poincare) {
        // The state at whole drive periods: a second integration whose samples are the period ends.
        const double period = 1.0 / t.excitation.frequencyHz.front().value;
        const int periods = static_cast<int>(std::floor(t.options.duration / period + 1e-9));
        oscillators::NonlinearOptions po = t.options;
        po.duration = periods * period;
        po.samples = periods;
        po.solver.step = r.step > 0.0 ? r.step : po.solver.step;
        auto section = oscillators::integrate(t.network, po, context);
        if (!section)
            return RJ::failure("the Poincare section failed: " + section.message());
        // The first half is left out as transient.
        const size_t first = static_cast<size_t>(periods / 2);
        json displacement = json::object(), velocity = json::object();
        for (int i = 0; i < n; ++i) {
            const auto& x = section.value().displacement[static_cast<size_t>(i)];
            const auto& v = section.value().velocity[static_cast<size_t>(i)];
            displacement[names[static_cast<size_t>(i)]] = std::vector<double>(x.begin() + static_cast<long>(first), x.end());
            velocity[names[static_cast<size_t>(i)]] = std::vector<double>(v.begin() + static_cast<long>(first), v.end());
        }
        out["poincare"] = {{"period", period}, {"points", periods + 1 - static_cast<int>(first)}, {"displacement", displacement}, {"velocity", velocity},
                           {"note", "the state at whole drive periods, the first half of the run left out as transient: one point is a response periodic with the drive, "
                                    "k points a subharmonic of order k, a closed curve a quasi-periodic response, a scatter no periodic response within the run"}};
    }
    if (t.convergence) {
        const std::vector<std::string> quantities = {"peak displacement of " + names[static_cast<size_t>(coordinate)], "supplied energy", "dissipated energy",
                                                     "stored energy at the end"};
        oscillators::NonlinearOptions base = t.options;
        const auto at = [&](double step) -> Result<std::vector<double>> {
            oscillators::NonlinearOptions o = base;
            o.solver.step = step;
            auto rr = oscillators::integrate(t.network, o, context);
            if (!rr)
                return Result<std::vector<double>>::failure(rr.message());
            double peak = 0.0;
            for (double v : rr.value().displacement[static_cast<size_t>(coordinate)])
                peak = std::max(peak, std::abs(v));
            return std::vector<double>{peak, rr.value().supplied.back(), rr.value().dissipated.back(), rr.value().kinetic.back() + rr.value().potential.back()};
        };
        auto conv = dynamics::stepConvergence(at, quantities, r.step, t.levels, t.tolerance);
        if (!conv)
            return RJ::failure(conv.message());
        out["convergence"] = toJson(conv.value());
        if (!conv.value().converged)
            out["warnings"].push_back("the step-convergence study did not meet its tolerance: the results still depend on the step");
    }
    return out;
}

std::vector<AdaptiveStudyKind> buildKinds()
{
    std::vector<AdaptiveStudyKind> kinds;
    kinds.push_back({"nonlinear-transient", "Nonlinear transient",
                     "Integrates a nonlinear lumped network (a Duffing oscillator, a pendulum, or resonators with nonlinear elements) from an initial "
                     "state under an excitation, with the energy ledger by mechanism and by element, the solver's diagnostics and an optional "
                     "step-convergence study.",
                     {{"model", "duffing, pendulum or network (see the components)"},
                      {"initial", "displacement and velocity per coordinate (default zero)"},
                      {"excitation", "a force on one coordinate: carrier schedules, tones, a seeded broadband component"},
                      {"duration", "s"},
                      {"samples", "stored samples (default 400)"},
                      {"solver", "method rk4 (step; 0: 1/200 of the shortest linearized period) or dopri45 (tolerances)"},
                      {"convergence", "levels and tolerance of the step-halving study (rk4)"},
                      {"escapeDisplacement", "fail when a coordinate exceeds it (default: 1.5 hilltops of a softening Duffing oscillator)"}},
                     "the exact elliptic-integral periods of the free Duffing oscillator and of the pendulum; the closed-form linear response",
                     [](const json& study) -> RJ {
                         auto t = parseTransient(study);
                         if (!t)
                             return RJ::failure(t.message());
                         return t.value().normalized;
                     },
                     runTransient});
    registerResponseStudyKinds(kinds);
    registerCouplingStudyKinds(kinds);
    registerTrackingStudyKinds(kinds);
    registerControlStudyKinds(kinds);
    registerSystemStudyKinds(kinds);
    registerHarvesterStudyKinds(kinds);
    registerReferenceStudyKinds(kinds);
    return kinds;
}

}  // namespace

namespace adaptive {

Result<TransientSetup> parseTransientSetup(const json& study, const char* kind, const char* defaultName, const std::vector<std::string>& extraKeys)
{
    using R = Result<TransientSetup>;
    try {
        if (!study.is_object())
            return R::failure("a study is a JSON object");
        for (const auto& [key, value] : study.items()) {
            static const std::vector<std::string> own = {"kind", "name", "id", "model", "initial", "excitation", "duration", "samples", "solver", "convergence", "escapeDisplacement",
                                                         "poincare"};
            if (std::find(own.begin(), own.end(), key) == own.end() && std::find(extraKeys.begin(), extraKeys.end(), key) == extraKeys.end())
                return R::failure(std::string("a ") + kind + " study has no field '" + key + "'");
        }
        TransientSetup t;
        if (!study.contains("model"))
            return R::failure(std::string("a ") + kind + " study needs a model");
        auto net = nonlinearNetworkFromJson(study.at("model"));
        if (!net)
            return R::failure(net.message());
        t.network = net.take();
        const int n = t.network.linear.size();
        const json initial = study.value("initial", json::object());
        onlyKeys(initial, {"displacement", "velocity"}, "the initial state");
        t.options.x0 = initial.value("displacement", std::vector<double>(static_cast<size_t>(n), 0.0));
        t.options.v0 = initial.value("velocity", std::vector<double>(static_cast<size_t>(n), 0.0));
        if (static_cast<int>(t.options.x0.size()) != n || static_cast<int>(t.options.v0.size()) != n)
            return R::failure("the initial state needs one displacement and one velocity per coordinate");
        t.options.duration = required(study, "duration", "the study");
        t.options.samples = study.value("samples", 400);
        if (!(t.options.duration > 0.0) || t.options.samples < 1 || t.options.samples > 20000)
            return R::failure("the duration must be positive and the samples between 1 and 20000");
        auto solver = solverFromJson(study.value("solver", json::object()));
        if (!solver)
            return R::failure(solver.message());
        t.options.solver = solver.value();
        const json excitation = study.value("excitation", json::object());
        auto ex = excitationFromJson(excitation);
        if (!ex)
            return R::failure(ex.message());
        t.excitation = ex.take();
        t.coordinate = excitation.contains("coordinate") ? coordinateIndex(t.network, excitation.at("coordinate"), "the excitation") : 0;
        if (t.coordinate < 0)
            return R::failure("the excitation acts on a coordinate, not on the ground");
        // A softening Duffing oscillator: beyond one and a half times its hilltop the motion has escaped.
        double escape = 0.0;
        const json model = study.at("model");
        if (model.value("type", std::string()) == "duffing" && model.value("cubic", 0.0) < 0.0)
            escape = 1.5 * std::sqrt(model.value("stiffness", 1.0) / -model.value("cubic", 0.0));
        t.options.escapeDisplacement = numberAt(study, "escapeDisplacement", escape);
        if (t.options.escapeDisplacement < 0.0)
            return R::failure("the escape displacement must not be negative");
        if (study.contains("convergence")) {
            const json c = study.at("convergence");
            onlyKeys(c, {"levels", "tolerance"}, "the convergence study");
            t.convergence = true;
            t.levels = c.value("levels", 3);
            t.tolerance = numberAt(c, "tolerance", 1e-3);
            if (t.options.solver.method != dynamics::Method::RungeKutta4)
                return R::failure("the step-convergence study halves a fixed step: it needs the method rk4");
            if (t.levels < 2 || t.levels > 5 || !(t.tolerance > 0.0))
                return R::failure("a convergence study has 2 to 5 levels and a positive tolerance");
        }
        t.normalized = {{"kind", kind},
                        {"name", study.value("name", std::string(defaultName))},
                        {"model", toJson(t.network)},
                        {"initial", {{"displacement", t.options.x0}, {"velocity", t.options.v0}}},
                        {"excitation", toJson(t.excitation)},
                        {"duration", t.options.duration},
                        {"samples", t.options.samples},
                        {"solver", toJson(t.options.solver)},
                        {"escapeDisplacement", t.options.escapeDisplacement}};
        t.normalized["excitation"]["coordinate"] = coordinateName(t.network, t.coordinate);
        if (t.convergence)
            t.normalized["convergence"] = {{"levels", t.levels}, {"tolerance", t.tolerance}};
        t.poincare = study.value("poincare", false);
        if (t.poincare) {
            // A Poincare section samples the state once per drive period: the drive must have one period.
            if (t.excitation.frequencyHz.size() != 1 || !t.excitation.tones.empty() || t.excitation.noiseRms > 0.0)
                return R::failure("a Poincare section needs an excitation with one carrier of constant frequency (no schedule, tones or broadband component)");
            if (t.options.duration * t.excitation.frequencyHz.front().value < 8.0)
                return R::failure("a Poincare section needs at least eight drive periods");
            t.normalized["poincare"] = true;
        }
        if (study.contains("id"))
            t.normalized["id"] = study.at("id");
        return t;
    } catch (const std::exception& e) {
        return R::failure(e.what());
    }
}

int coordinateIndex(const oscillators::NonlinearNetwork& net, const json& ref, const char* what)
{
    if (ref.is_null())
        return -1;
    if (ref.is_number_integer()) {
        const int i = ref.get<int>();
        if (i < 0 || i >= net.linear.size())
            throw std::runtime_error(std::string(what) + " names the coordinate " + std::to_string(i) + ", which does not exist");
        return i;
    }
    if (ref.is_string()) {
        const auto it = std::find(net.linear.names.begin(), net.linear.names.end(), ref.get<std::string>());
        if (it == net.linear.names.end())
            throw std::runtime_error(std::string(what) + " names the coordinate '" + ref.get<std::string>() + "', which does not exist");
        return static_cast<int>(it - net.linear.names.begin());
    }
    throw std::runtime_error(std::string(what) + ": a coordinate is given by its name or index");
}

json coordinateName(const oscillators::NonlinearNetwork& net, int i)
{
    if (i < 0)
        return nullptr;
    return net.linear.names[static_cast<size_t>(i)];
}

}  // namespace adaptive

const std::vector<AdaptiveStudyKind>& adaptiveStudyKinds()
{
    static const std::vector<AdaptiveStudyKind> kinds = buildKinds();
    return kinds;
}

const AdaptiveStudyKind* findAdaptiveStudyKind(std::string_view id)
{
    for (const auto& k : adaptiveStudyKinds())
        if (k.id == id)
            return &k;
    return nullptr;
}

json adaptiveCatalog()
{
    json kinds = json::array();
    for (const auto& k : adaptiveStudyKinds())
        kinds.push_back({{"id", k.id}, {"title", k.title}, {"description", k.description}, {"fields", k.fields}, {"reference", k.reference},
                         {"example", adaptiveStudyTemplate(k.id)}});
    json components = json::array();
    for (const auto& c : oscillators::nonlinearComponents()) {
        json parameters = json::array();
        for (const auto& p : c.parameters)
            parameters.push_back({{"name", p.name}, {"unit", p.unit}, {"meaning", p.meaning}, {"required", p.required}, {"default", p.required ? json(nullptr) : json(p.fallback)}});
        components.push_back({{"kind", c.kind}, {"title", c.title}, {"definition", c.definition}, {"energy", c.energy},
                              {"nature", c.conservative ? "conservative" : "dissipative"}, {"parameters", parameters}, {"range", c.range},
                              {"limitations", c.limitations}});
    }
    return {{"format", "resonant.adaptive-catalog"},
            {"version", 1},
            {"studyKinds", kinds},
            {"nonlinearComponents", components},
            {"integrationMethods",
             json::array({{{"id", "rk4"}, {"title", "Runge-Kutta 4, fixed step"}, {"order", 4}, {"use", "oscillators at a fixed number of steps per period; energies integrated with the same stages"}},
                          {{"id", "dopri45"}, {"title", "Dormand-Prince 5(4), adaptive step"}, {"order", 5}, {"use", "transients whose time scales change; error control by relative and absolute tolerance"}}})},
            {"notImplemented", json::array({"implicit methods for stiff systems (a stiff system is reported)", "Newmark and generalized-alpha methods", "symplectic methods",
                                            "hysteretic elements with internal state in the lumped networks"})},
            {"safety", "studies act on models only: no study drives a hardware output"}};
}

Status validateAdaptiveStudy(const json& study)
{
    if (!study.is_object())
        return Status::failure("a study is a JSON object");
    const std::string kind = study.value("kind", std::string());
    const AdaptiveStudyKind* k = findAdaptiveStudyKind(kind);
    if (!k) {
        std::string known;
        for (const auto& x : adaptiveStudyKinds())
            known += (known.empty() ? "" : ", ") + x.id;
        return Status::failure("unknown study kind '" + kind + "' (known: " + known + ")");
    }
    auto n = k->normalize(study);
    return n ? Status::success() : Status::failure(n.message());
}

RJ runAdaptiveStudy(const json& study, JobContext* context)
{
    if (Status s = validateAdaptiveStudy(study); !s)
        return RJ::failure(s.message());
    try {
        return findAdaptiveStudyKind(study.value("kind", std::string()))->run(study, context);
    } catch (const std::exception& e) {
        return RJ::failure(std::string("the study failed: ") + e.what());
    }
}

// --- shared pieces ----------------------------------------------------------------------------

Result<oscillators::NonlinearNetwork> nonlinearNetworkFromJson(const json& model)
{
    using R = Result<oscillators::NonlinearNetwork>;
    try {
        if (!model.is_object())
            return R::failure("a model is an object with a type (duffing, pendulum or network)");
        const std::string type = model.value("type", std::string());
        oscillators::NonlinearNetwork net;
        if (type == "duffing") {
            onlyKeys(model, {"type", "mass", "damping", "stiffness", "cubic"}, "a duffing model");
            oscillators::DuffingOscillator d{numberAt(model, "mass", 1.0), numberAt(model, "damping", 0.0), numberAt(model, "stiffness", 1.0), numberAt(model, "cubic", 0.0)};
            if (Status s = d.validate(); !s)
                return R::failure(s.message());
            net = oscillators::duffingNetwork(d);
        } else if (type == "pendulum") {
            onlyKeys(model, {"type", "mass", "length", "gravity", "damping"}, "a pendulum model");
            oscillators::Pendulum p;
            p.mass = numberAt(model, "mass", p.mass);
            p.length = numberAt(model, "length", p.length);
            p.gravity = numberAt(model, "gravity", p.gravity);
            p.damping = numberAt(model, "damping", 0.0);
            if (!(p.mass > 0.0) || !(p.length > 0.0) || !(p.gravity > 0.0) || p.damping < 0.0)
                return R::failure("a pendulum needs a positive mass, length and gravity and non-negative damping");
            net = oscillators::pendulumNetwork(p);
        } else if (type == "network") {
            onlyKeys(model, {"type", "coordinates", "springs", "dampers", "elements", "coordinateUnit", "forceUnit"}, "a network model");
            for (const json& c : model.value("coordinates", json::array())) {
                onlyKeys(c, {"name", "mass"}, "a coordinate");
                net.linear.names.push_back(c.value("name", std::string()));
                net.linear.masses.push_back(required(c, "mass", "a coordinate"));
                if (net.linear.names.back().empty())
                    return R::failure("every coordinate needs a name");
            }
            for (size_t a = 0; a < net.linear.names.size(); ++a)
                for (size_t b = a + 1; b < net.linear.names.size(); ++b)
                    if (net.linear.names[a] == net.linear.names[b])
                        return R::failure("the coordinate name '" + net.linear.names[a] + "' is used twice");
            for (const json& s : model.value("springs", json::array())) {
                onlyKeys(s, {"name", "from", "to", "stiffness"}, "a spring");
                net.linear.springs.push_back({s.value("name", std::string("spring")), fromIndex(net, s, "a spring"),
                                              coordinateIndex(net, s.value("to", json(nullptr)), "a spring"), required(s, "stiffness", "a spring")});
            }
            for (const json& d : model.value("dampers", json::array())) {
                onlyKeys(d, {"mechanism", "from", "to", "coefficient"}, "a damper");
                net.linear.dampers.push_back({d.value("mechanism", std::string("viscous")), fromIndex(net, d, "a damper"),
                                              coordinateIndex(net, d.value("to", json(nullptr)), "a damper"), required(d, "coefficient", "a damper")});
            }
            for (const json& e : model.value("elements", json::array())) {
                onlyKeys(e, {"kind", "name", "from", "to", "parameters"}, "an element");
                oscillators::NonlinearElement el;
                el.kind = e.value("kind", std::string());
                el.name = e.value("name", el.kind);
                el.i = fromIndex(net, e, "an element");
                el.j = coordinateIndex(net, e.value("to", json(nullptr)), "an element");
                const json parameters = e.value("parameters", json::object());
                for (const auto& [key, value] : parameters.items()) {
                    if (!value.is_number())
                        return R::failure("the parameter '" + key + "' of the element '" + el.name + "' must be a number (expressions are not accepted)");
                    el.parameters[key] = value.get<double>();
                }
                net.elements.push_back(std::move(el));
            }
            net.coordinateUnit = model.value("coordinateUnit", std::string("m"));
            net.forceUnit = model.value("forceUnit", std::string("N"));
        } else {
            return R::failure("unknown model type '" + type + "' (duffing, pendulum or network)");
        }
        if (Status s = net.validate(); !s)
            return R::failure(s.message());
        return net;
    } catch (const std::exception& e) {
        return R::failure(e.what());
    }
}

json toJson(const oscillators::NonlinearNetwork& net)
{
    json out = {{"type", "network"}, {"coordinateUnit", net.coordinateUnit}, {"forceUnit", net.forceUnit}, {"coordinates", json::array()},
                {"springs", json::array()}, {"dampers", json::array()}, {"elements", json::array()}};
    for (size_t i = 0; i < net.linear.names.size(); ++i)
        out["coordinates"].push_back({{"name", net.linear.names[i]}, {"mass", net.linear.masses[i]}});
    for (const auto& s : net.linear.springs)
        out["springs"].push_back({{"name", s.name}, {"from", coordinateName(net, s.i)}, {"to", coordinateName(net, s.j)}, {"stiffness", s.k}});
    for (const auto& d : net.linear.dampers)
        out["dampers"].push_back({{"mechanism", d.mechanism}, {"from", coordinateName(net, d.i)}, {"to", coordinateName(net, d.j)}, {"coefficient", d.c}});
    for (const auto& e : net.elements) {
        // Every parameter, defaults included.
        json parameters = json::object();
        if (const auto* c = oscillators::findNonlinearComponent(e.kind))
            for (const auto& p : c->parameters)
                if (e.parameters.count(p.name) || !p.required)
                    parameters[p.name] = e.parameters.count(p.name) ? e.parameters.at(p.name) : p.fallback;
        out["elements"].push_back({{"kind", e.kind}, {"name", e.name}, {"from", coordinateName(net, e.i)}, {"to", coordinateName(net, e.j)}, {"parameters", parameters}});
    }
    return out;
}

Result<dynamics::IntegrationOptions> solverFromJson(const json& solver)
{
    using R = Result<dynamics::IntegrationOptions>;
    try {
        onlyKeys(solver, {"method", "step", "relativeTolerance", "absoluteTolerance", "minimumStep", "maximumStep"}, "the solver");
        dynamics::IntegrationOptions o;
        auto method = dynamics::methodFromString(solver.value("method", std::string("rk4")));
        if (!method)
            return R::failure(method.message());
        o.method = method.value();
        o.step = numberAt(solver, "step", 0.0);
        o.relativeTolerance = numberAt(solver, "relativeTolerance", o.relativeTolerance);
        o.absoluteTolerance = numberAt(solver, "absoluteTolerance", o.absoluteTolerance);
        o.minimumStep = numberAt(solver, "minimumStep", 0.0);
        o.maximumStep = numberAt(solver, "maximumStep", 0.0);
        if (o.step < 0.0 || !(o.relativeTolerance > 0.0) || !(o.absoluteTolerance > 0.0) || o.minimumStep < 0.0 || o.maximumStep < 0.0)
            return R::failure("the solver's steps must not be negative and its tolerances must be positive");
        return o;
    } catch (const std::exception& e) {
        return R::failure(e.what());
    }
}

json toJson(const dynamics::IntegrationOptions& o)
{
    json out = {{"method", std::string(dynamics::toString(o.method))}, {"step", o.step}};
    if (o.method == dynamics::Method::DormandPrince45) {
        out["relativeTolerance"] = o.relativeTolerance;
        out["absoluteTolerance"] = o.absoluteTolerance;
        out["minimumStep"] = o.minimumStep;
        out["maximumStep"] = o.maximumStep;
    }
    return out;
}

json toJson(const dynamics::Diagnostics& d)
{
    return {{"method", d.method},
            {"steps", d.steps},
            {"rejectedSteps", d.rejected},
            {"evaluations", d.evaluations},
            {"restarts", d.restarts},
            {"smallestStep", d.smallestStep},
            {"largestStep", d.largestStep},
            {"relativeTolerance", d.relativeTolerance},
            {"absoluteTolerance", d.absoluteTolerance},
            {"runtimeSeconds", d.runtimeSeconds},
            {"failed", d.failed},
            {"failure", d.failure},
            {"warnings", d.warnings}};
}

json toJson(const dynamics::ConvergenceStudy& s)
{
    json q = json::array();
    for (const auto& x : s.quantities)
        q.push_back({{"name", x.name}, {"values", x.values}, {"observedOrder", number(x.observedOrder)}, {"estimatedError", x.estimatedError},
                     {"relativeChange", x.relativeChange}, {"converged", x.converged}});
    return {{"steps", s.steps}, {"quantities", q}, {"tolerance", s.tolerance}, {"converged", s.converged}};
}

json toJson(const dynamics::StateModel& m)
{
    const auto list = [](const std::vector<dynamics::Variable>& vars, bool values) {
        json out = json::array();
        for (const auto& v : vars) {
            json j = {{"name", v.name}, {"unit", v.unit}, {"role", std::string(dynamics::toString(v.role))}, {"description", v.description}};
            if (values)
                j["value"] = v.value;
            out.push_back(std::move(j));
        }
        return out;
    };
    return {{"id", m.id}, {"title", m.title}, {"form", "dx/dt = f(x, u, p, t), y = g(x, u, p, t)"}, {"states", list(m.states, false)}, {"inputs", list(m.inputs, false)},
            {"parameters", list(m.parameters, true)}, {"outputs", list(m.outputs, false)}, {"assumptions", m.assumptions}, {"validity", m.validity}};
}

Result<dynamics::Excitation> excitationFromJson(const json& ex)
{
    using R = Result<dynamics::Excitation>;
    try {
        onlyKeys(ex, {"coordinate", "frequencyHz", "amplitude", "phase", "tones", "noise"}, "an excitation");
        dynamics::Excitation e;
        if (ex.contains("frequencyHz") || ex.contains("amplitude")) {
            if (!ex.contains("frequencyHz") || !ex.contains("amplitude"))
                return R::failure("an excitation's carrier needs both frequencyHz and amplitude");
            e.frequencyHz = schedule(ex.at("frequencyHz"), "frequency");
            e.amplitude = schedule(ex.at("amplitude"), "amplitude");
        }
        e.phase = numberAt(ex, "phase", 0.0);
        for (const json& t : ex.value("tones", json::array())) {
            onlyKeys(t, {"frequencyHz", "amplitude", "phase"}, "a tone");
            e.tones.push_back({required(t, "frequencyHz", "a tone"), required(t, "amplitude", "a tone"), numberAt(t, "phase", 0.0)});
        }
        if (ex.contains("noise")) {
            const json nz = ex.at("noise");
            onlyKeys(nz, {"rms", "lowHz", "highHz", "lines", "seed"}, "the broadband component");
            e.noiseRms = required(nz, "rms", "the broadband component");
            e.noiseLowHz = numberAt(nz, "lowHz", 0.0);
            e.noiseHighHz = numberAt(nz, "highHz", 0.0);
            e.noiseLines = nz.value("lines", 64);
            e.seed = nz.value("seed", static_cast<std::uint64_t>(1));
        }
        if (Status s = e.prepare(); !s)
            return R::failure(s.message());
        return e;
    } catch (const std::exception& x) {
        return R::failure(x.what());
    }
}

json toJson(const dynamics::Excitation& e)
{
    json out = json::object();
    if (!e.frequencyHz.empty()) {
        out["frequencyHz"] = scheduleJson(e.frequencyHz);
        out["amplitude"] = scheduleJson(e.amplitude);
        out["phase"] = e.phase;
    }
    if (!e.tones.empty()) {
        out["tones"] = json::array();
        for (const auto& t : e.tones)
            out["tones"].push_back({{"frequencyHz", t.frequencyHz}, {"amplitude", t.amplitude}, {"phase", t.phase}});
    }
    if (e.noiseRms > 0.0)
        out["noise"] = {{"rms", e.noiseRms}, {"lowHz", e.noiseLowHz}, {"highHz", e.noiseHighHz}, {"lines", e.noiseLines}, {"seed", e.seed}};
    return out;
}

}  // namespace resonant::coupling
