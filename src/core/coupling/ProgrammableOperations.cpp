#include "coupling/ProgrammableOperations.h"

#include "accounting/Conservation.h"
#include "accounting/ControlVolume.h"
#include "coupling/ProgrammableControl.h"
#include "coupling/ProgrammableEnergy.h"
#include "coupling/ProgrammableManufacturing.h"
#include "coupling/ProgrammableMechanics.h"
#include "coupling/ProgrammableTransitions.h"
#include "coupling/ProgrammableVisualization.h"
#include "coupling/ProgrammableWaves.h"
#include "coupling/Pws1.h"
#include "programmable/ConfigurationCheck.h"
#include "programmable/Configurations.h"
#include "programmable/Connectivity.h"
#include "programmable/Interference.h"
#include "programmable/Serialization.h"
#include "programmable/StructureDesign.h"
#include "programmable/TransitionPlanning.h"
#include "project/Project.h"

namespace resonant::coupling {

using namespace programmable;
using nlohmann::json;

namespace {

Vec3 vec(const json& j, const Vec3& fallback = Vec3::Zero())
{
    if (!j.is_array() || j.size() != 3)
        return fallback;
    return {j[0].get<double>(), j[1].get<double>(), j[2].get<double>()};
}

json vecJson(const Vec3& v) { return json::array({v.x(), v.y(), v.z()}); }

Result<Structure> structureOf(const json& request, const Project* project)
{
    if (request.contains("inline"))
        return structureFromJson(request.at("inline"));
    const std::string id = request.value("structure", std::string());
    if (id.empty())
        return Result<Structure>::failure("name the structure (\"structure\": id) or give it (\"inline\": document)");
    if (!project)
        return Result<Structure>::failure("no project to read the structure " + id + " from");
    auto all = structuresOf(*project);
    if (!all)
        return Result<Structure>::failure(all.message());
    for (Structure& s : all.value())
        if (s.id == id)
            return std::move(s);
    return Result<Structure>::failure("the project has no programmable structure " + id);
}

// A state from {"state": {...}} or {"configuration": "<id>"} (or the current state).
Result<ConfigurationState> stateOf(const Structure& s, const json& request, const std::string& key = "")
{
    const json& source = key.empty() ? request : request.value(key, json());
    if (source.is_string()) {
        const Configuration* c = s.configuration(source.get<std::string>());
        if (!c)
            return Result<ConfigurationState>::failure(source.get<std::string>() + " is not a configuration");
        return c->state;
    }
    if (source.is_object()) {
        if (source.contains("state"))
            return stateFromJson(source.at("state"));
        if (source.contains("configuration"))
            return stateOf(s, source.at("configuration"));
        if (source.contains("joints") || source.contains("connections"))
            return stateFromJson(source);
    }
    return s.current;
}

WaveSettings waveSettingsOf(const json& request)
{
    WaveSettings w;
    w.wallLosses = request.value("wallLosses", true);
    for (const json& p : request.value("ports", json::array()))
        w.ports.push_back({p.value("id", std::string()), p.value("channel", std::string()), p.value("end", 0), p.value("kind", std::string("anechoic")),
                           p.value("amplitude", 1.0)});
    return w;
}

LoadCase loadOf(const json& j)
{
    LoadCase load;
    load.name = j.value("name", std::string("load"));
    load.gravity = vec(j.value("gravity", json()));
    for (const json& p : j.value("loads", json::array()))
        load.loads.push_back({p.value("component", std::string()), vec(p.value("point", json())), vec(p.value("force", json()))});
    return load;
}

StructuralSettings structuralSettingsOf(const json& r)
{
    StructuralSettings s;
    s.frame.planar = r.value("planar", false);
    s.frame.elementsPerBeam = r.value("elementsPerBeam", 8);
    s.modes = r.value("modes", 6);
    s.buckling = r.value("buckling", true);
    if (r.contains("monitor")) {
        const json m = r.at("monitor");
        s.monitor = Monitor{m.value("component", std::string()), vec(m.value("point", json())), vec(m.value("direction", json()), Vec3::UnitX())};
    }
    return s;
}

json reportJson(const ValidationReport& r)
{
    json e = json::array();
    for (const Issue& i : r.errors)
        e.push_back({{"item", i.item}, {"message", i.message}});
    return {{"valid", r.valid()}, {"errors", e}};
}

const MaterialLibrary* libraryOf(const Project* project) { return project ? &project->materials : nullptr; }

}  // namespace

json programmableCatalog()
{
    return {{"format", kFormat},
            {"schemaVersion", kSchemaVersion},
            {"componentKinds", {"rigid-body", "beam", "point-mass", "resonator", "unit-cell", "boundary", "aperture", "channel"}},
            {"shapes", {"none", "box", "sphere", "capsule", "cylinder"}},
            {"joints", {"fixed", "revolute", "prismatic"}},
            {"engagements", {"disconnected", "contact", "compliant", "rigid", "controlled"}},
            {"mechanisms", {"actuator", "manual", "material"}},
            {"actuatorModels", {"linear", "rotary", "switch"}},
            {"constraints", {"coincident", "distance", "point-on-line", "angle", "contact"}},
            {"transitionFidelity", {"idealized", "kinematic", "quasi-static", "dynamic"}},
            {"evaluations", {"describe", "check", "compare", "kinematics", "connectivity", "path", "plan", "transition", "sequence", "structural",
                             "loadPaths", "ports", "wave", "waveCompare", "cell", "ledger", "holding", "economics", "manufacturing", "export", "scene", "referenceStudy"}},
            {"edits", {"addComponent", "replaceComponent", "addJoint", "replaceJoint", "addConnection", "replaceConnection", "addMechanism", "addSensor",
                       "addConstraint", "addAllowance", "setEnvelope", "remove"}},
            {"stateChanges", {"save", "define", "remove", "restore", "setState"}},
            {"fidelity",
             {{"geometry", "configuration geometry and kinematics of the joint tree, constraints solved by Gauss-Newton"},
              {"transition", "dynamic (rigid bodies): Lagrange's equations along the commanded motion"},
              {"structural", "finite-element frame (Euler-Bernoulli) of one configuration: linear static, modal, buckling"},
              {"wave", "plane-wave network of one configuration (frequency domain)"},
              {"cell", "infinite periodic approximation of one cell"}}},
            // Section 23 of the milestone (REQ-CHAT-20261128-142, RES-PGM-045): every capability's
            // class in one vocabulary, and the classes no capability claims.
            {"fidelityVocabulary",
             {"geometric configuration only", "kinematic transition", "dynamic mechanical transition", "quasi-static reconfiguration",
              "fully simulated transition", "static wave analysis", "configuration-dependent wave analysis", "time-dependent wave analysis",
              "homogenized material model", "explicit unit-cell model", "finite-structure model", "experimentally calibrated",
              "independently validated", "graph-level connection change", "idealized switch"}},
            {"fidelityClasses",
             {{"configuration",
               {{"classes", {"geometric configuration only"}},
                {"model", "joint tree kinematics, closed loops by Gauss-Newton, exact convex distances; no forces"}}},
              {"designerStateChange",
               {{"classes", {"geometric configuration only"}},
                {"model", "the designer sets or restores a state (recorded as idealized): no path, force or energy"}}},
              {"connectionSwitch",
               {{"classes", {"graph-level connection change", "idealized switch"}},
                {"model", "a connection's state changes at an instant: the graph's edge, the mechanical element of the state, the "
                          "stored energy, impulse and plastic-impact loss of the switch and the mechanism's stated switch time and "
                          "energy; the contact itself is not modelled"}}},
              {"manualTransition", {{"classes", {"kinematic transition"}}, {"model", "kinematic: the path only, no force, work or energy"}}},
              {"actuatedTransition",
               {{"classes", {"dynamic mechanical transition"}},
                {"model", "dynamic (rigid bodies): Lagrange's equations along the commanded motion within the actuators' limits; "
                          "flexible members, contact forces and the wave field during the motion are not simulated"}}},
              {"structural", {{"classes", {"finite-structure model"}}, {"model", StructuralResult{}.fidelity}}},
              {"wave",
               {{"classes", {"static wave analysis", "configuration-dependent wave analysis", "finite-structure model"}},
                {"model", WaveResponse{}.fidelity}}},
              {"cell", {{"classes", {"explicit unit-cell model"}}, {"model", CellDispersion{}.approximation}}},
              {"laboratory",
               {{"classes", {"configuration-dependent wave analysis", "dynamic mechanical transition"}},
                {"model", "the wave and transition models compared with a measurement recorded in the same state; nothing is "
                          "calibrated or called validated without independent measurements"}}}}},
            {"notClaimed",
             {"quasi-static reconfiguration", "fully simulated transition", "time-dependent wave analysis", "homogenized material model",
              "experimentally calibrated", "independently validated"}}};
}

Result<json> evaluateProgrammable(const json& request, const Project* project)
{
    using R = Result<json>;
    const std::string op = request.value("operation", std::string());
    auto sr = structureOf(request, project);
    if (!sr)
        return R::failure(sr.message());
    const Structure& s = sr.value();
    json out{{"operation", op}, {"structure", s.id}, {"revision", s.revision}};
    if (op == "describe") {
        json stale = json::array();
        for (const Issue& i : staleConfigurations(s))
            stale.push_back({{"configuration", i.item}, {"reason", i.message}});
        out["validation"] = reportJson(validateDesign(s));
        out["stale"] = stale;
        out["designKey"] = designKey(s);
        out["document"] = toJson(s);
        return out;
    }
    if (op == "check") {
        auto st = stateOf(s, request);
        if (!st)
            return R::failure(st.message());
        CheckSettings settings;
        settings.interference.clearance = request.value("clearance", 0.0);
        out["result"] = checkConfiguration(s, st.value(), settings).toJson();
        return out;
    }
    if (op == "compare") {
        auto a = stateOf(s, request, "a"), b = stateOf(s, request, "b");
        if (!a || !b)
            return R::failure(a ? b.message() : a.message());
        auto c = compareStates(s, a.value(), b.value(), request.value("a", json("a")).is_string() ? request.at("a").get<std::string>() : "a",
                               request.value("b", json("b")).is_string() ? request.at("b").get<std::string>() : "b");
        if (!c)
            return R::failure(c.message());
        out["result"] = toJson(c.value());
        return out;
    }
    if (op == "kinematics") {
        auto st = stateOf(s, request);
        if (!st)
            return R::failure(st.message());
        auto poses = worldPoses(s, st.value());
        if (!poses)
            return R::failure(poses.message());
        json p = json::object();
        for (const auto& [id, m] : poses.value()) {
            const Mat3 r = m.topLeftCorner<3, 3>();
            p[id] = {{"position", vecJson(m.topRightCorner<3, 1>())}, {"axes", {vecJson(r.col(0)), vecJson(r.col(1)), vecJson(r.col(2))}}};
        }
        out["result"] = {{"poses", p}, {"geometryRevision", geometryRevision(s, st.value())}};
        return out;
    }
    if (op == "connectivity") {
        auto st = stateOf(s, request);
        if (!st)
            return R::failure(st.message());
        auto g = connectivity(s, st.value());
        if (!g)
            return R::failure(g.message());
        out["result"] = {{"graph", toJson(g.value())}, {"active", toJson(analyzeTopology(g.value()))},
                         {"bonded", toJson(analyzeTopology(g.value(), EdgeSet::Bonded))}};
        return out;
    }
    if (op == "path") {
        std::vector<ConfigurationState> waypoints;
        for (const json& w : request.value("waypoints", json::array())) {
            auto st = stateOf(s, w.is_string() ? w : json{{"state", w}});
            if (!st)
                return R::failure(st.message());
            waypoints.push_back(st.take());
        }
        InterferenceSettings settings;
        settings.continuous = request.value("continuous", true);
        settings.clearance = request.value("clearance", 0.0);
        out["result"] = checkPath(s, waypoints, settings).toJson();
        return out;
    }
    if (op == "plan" || op == "transition" || op == "ledger") {
        auto plan = planTransition(s, request.value("from", std::string()), request.value("to", std::string()));
        if (!plan)
            return R::failure(plan.message());
        if (op == "plan") {
            out["result"] = plan.value().toJson();
            return out;
        }
        auto t = simulateTransition(s, plan.value());
        if (!t)
            return R::failure(t.message());
        if (op == "transition") {
            out["result"] = t.value().toJson(request.value("histories", false));
            if (request.value("states", false)) {
                // The modelled motion, for playback: up to 60 of its sampled states on simulated time.
                json states = json::array();
                const std::size_t K = t.value().states.size();
                const std::size_t stride = std::max<std::size_t>(1, K / 60);
                for (std::size_t k = 0; k < K; k += stride)
                    states.push_back({{"time", t.value().time[k] - t.value().time.front()}, {"state", toJson(t.value().states[k])}});
                if (K > 0 && (K - 1) % stride != 0)
                    states.push_back({{"time", t.value().time.back() - t.value().time.front()}, {"state", toJson(t.value().states.back())}});
                out["result"]["states"] = states;
            }
            return out;
        }
        const accounting::Ledger l = transitionLedger(s, t.value());
        const accounting::Report report = accounting::evaluate(l, accounting::wholeSystem(l), accounting::Tolerances{1e-3, 1e-2, 1e-12});
        out["result"] = {{"ledger", l.toJson()}, {"check", report.checks.empty() ? json() : report.checks.front().toJson()},
                         {"boundary", kProgrammableBoundary}};
        return out;
    }
    if (op == "sequence") {
        auto plan = planSequence(s, request.value("from", std::string()), request.value("to", std::string()), transitionEvaluator(s),
                                 request.value("criterion", std::string("energy")));
        if (!plan)
            return R::failure(plan.message());
        out["result"] = plan.value().toJson();
        return out;
    }
    if (op == "structural" || op == "loadPaths") {
        const MaterialLibrary* lib = libraryOf(project);
        if (!lib)
            return R::failure("the structural analyses need the project's material library");
        const LoadCase load = loadOf(request.value("load", json::object()));
        const StructuralSettings settings = structuralSettingsOf(request);
        if (op == "structural") {
            auto st = stateOf(s, request);
            if (!st)
                return R::failure(st.message());
            auto r = analyzeConfiguration(s, st.value(), *lib, load, settings);
            if (!r)
                return R::failure(r.message());
            out["result"] = r.value().toJson();
            return out;
        }
        auto r = compareLoadPaths(s, request.value("configurations", std::vector<std::string>{}), *lib, load,
                                  request.value("criterion", std::string("stiffness")), settings);
        if (!r)
            return R::failure(r.message());
        out["result"] = r.value().toJson();
        return out;
    }
    if (op == "wave") {
        auto st = stateOf(s, request);
        if (!st)
            return R::failure(st.message());
        auto r = waveResponse(s, st.value(), waveSettingsOf(request), request.value("frequencies", std::vector<double>{}));
        if (!r)
            return R::failure(r.message());
        out["result"] = r.value().toJson();
        return out;
    }
    if (op == "ports") {
        auto st = stateOf(s, request);
        if (!st)
            return R::failure(st.message());
        const WaveSettings w = suggestedPorts(s, st.value());
        json ports = json::array();
        for (const WavePort& p : w.ports)
            ports.push_back({{"id", p.id}, {"channel", p.channel}, {"end", p.end}, {"kind", p.kind}, {"amplitude", p.amplitude}});
        json result{{"ports", ports}};
        if (!w.ports.empty()) {
            auto model = waveModel(s, st.value(), w);
            if (model) {
                const double top = std::min(2000.0, 0.9 * model.value().cutoffHz);
                std::vector<double> f;
                for (int i = 0; i < 60; ++i)
                    f.push_back(100.0 + (top - 100.0) * i / 59.0);
                result["frequencies"] = f;
                result["band"] = {100.0, top};
            }
        }
        out["result"] = result;
        return out;
    }
    if (op == "waveCompare") {
        const std::vector<double> band = request.value("band", std::vector<double>{});
        if (band.size() != 2)
            return R::failure("waveCompare needs a band [low, high]");
        auto r = compareWaveResponses(s, request.value("configurations", std::vector<std::string>{}), waveSettingsOf(request),
                                      request.value("frequencies", std::vector<double>{}), band[0], band[1]);
        if (!r)
            return R::failure(r.message());
        out["result"] = r.value().toJson();
        return out;
    }
    if (op == "cell") {
        auto st = stateOf(s, request);
        if (!st)
            return R::failure(st.message());
        auto r = cellDispersion(s, st.value(), {request.value("resonator", std::string()), request.value("channel", std::string()), request.value("spacing", 0.0)},
                                waveSettingsOf(request), request.value("frequencies", std::vector<double>{}), request.value("gapSearchMaxHz", 2000.0));
        if (!r)
            return R::failure(r.message());
        out["result"] = r.value().toJson();
        return out;
    }
    if (op == "holding") {
        auto st = stateOf(s, request);
        if (!st)
            return R::failure(st.message());
        const HoldingCost h = holdingCost(s, st.value());
        json terms = json::array();
        for (const auto& [m, w] : h.terms)
            terms.push_back({{"mechanism", m}, {"power", w}});
        out["result"] = {{"holding", h.holding}, {"standby", h.standby}, {"total", h.total()}, {"terms", terms}};
        return out;
    }
    if (op == "economics") {
        EconomicsInput in;
        in.usefulA1 = request.value("usefulA1", 0.0);
        in.usefulA2 = request.value("usefulA2", 0.0);
        in.usefulB2 = request.value("usefulB2", 0.0);
        in.holdingA = request.value("holdingA", 0.0);
        in.holdingB = request.value("holdingB", 0.0);
        in.energyAB = request.value("energyAB", 0.0);
        in.energyBA = request.value("energyBA", 0.0);
        in.timeAB = request.value("timeAB", 0.0);
        in.timeBA = request.value("timeBA", 0.0);
        in.dwell = request.value("dwell", 0.0);
        in.cycles = request.value("cycles", 1);
        out["result"] = reconfigurationEconomics(in).toJson();
        return out;
    }
    if (op == "manufacturing") {
        ManufacturingSpec spec;
        spec.process = request.value("process", std::string());
        if (request.contains("minimumFeature"))
            spec.minimumFeature = request.at("minimumFeature").get<double>();
        if (request.contains("minimumClearance"))
            spec.minimumClearance = request.at("minimumClearance").get<double>();
        if (request.contains("jointTolerance"))
            spec.jointTolerance = request.at("jointTolerance").get<double>();
        out["result"] = manufacturingReport(s, spec).toJson();
        return out;
    }
    if (op == "export") {
        auto r = exportConfiguration(s, request.value("configuration", std::string()), request.value("format", std::string("step")));
        if (!r)
            return R::failure(r.message());
        out["result"] = {{"cad", r.value().cad}, {"assembly", r.value().assembly}, {"lost", r.value().lost}};
        return out;
    }
    if (op == "scene") {
        ProgrammableSceneOptions o;
        o.configurations = request.value("configurations", std::vector<std::string>{});
        if (request.contains("transition") && request.at("transition").is_array() && request.at("transition").size() == 2)
            o.transition = std::make_pair(request.at("transition")[0].get<std::string>(), request.at("transition")[1].get<std::string>());
        if (request.contains("ports")) {
            o.wave = waveSettingsOf(request);
            o.frequencyHz = request.value("frequencyHz", 0.0);
        }
        if (request.contains("load") && project) {
            o.load = loadOf(request.at("load"));
            o.materials = &project->materials;
            o.frame.planar = request.value("planar", false);
        }
        auto scene = programmableScene(s, o);
        if (!scene)
            return R::failure(scene.message());
        out["result"] = scene.value().toJson(request.value("values", false));
        return out;
    }
    if (op == "referenceStudy") {
        // PWS-1's reproducible reconfiguration study (REQ-CHAT-20261128-141): its three
        // configurations and the transitions between them, every number computed here.
        if (s.id != kPws1Id)
            return R::failure("the reference study is PWS-1's: '" + s.id + "' is another structure");
        if (!project)
            return R::failure("the reference study needs the project's material library");
        Pws1Settings settings;
        const json given = request.value("settings", json::object());
        settings.sourceAmplitude = given.value("sourceAmplitude", settings.sourceAmplitude);
        settings.bandLowHz = given.value("bandLowHz", settings.bandLowHz);
        settings.bandHighHz = given.value("bandHighHz", settings.bandHighHz);
        settings.frequencies = given.value("frequencies", settings.frequencies);
        settings.operatingSeconds = given.value("operatingSeconds", settings.operatingSeconds);
        auto study = pws1Study(s, project->materials, settings);
        if (!study)
            return R::failure(study.message());
        out["result"] = study.take();
        return out;
    }
    return R::failure("unknown operation \"" + op + "\" (see the catalog)");
}

Result<Structure> editProgrammable(const Structure& structure, const json& edit)
{
    using R = Result<Structure>;
    Structure s = structure;
    const std::string op = edit.value("operation", std::string());
    const json item = edit.value("item", json::object());
    auto done = [&](Status st) -> R {
        if (!st)
            return R::failure(st.message());
        return s;
    };
    auto added = [&](const Result<std::string>& r) -> R {
        if (!r)
            return R::failure(r.message());
        return s;
    };
    if (op == "addComponent" || op == "replaceComponent") {
        auto c = componentFromJson(item);
        if (!c)
            return R::failure(c.message());
        return op == "addComponent" ? added(addComponent(s, c.take())) : done(replaceComponent(s, c.value()));
    }
    if (op == "addJoint" || op == "replaceJoint") {
        auto j = jointFromJson(item);
        if (!j)
            return R::failure(j.message());
        return op == "addJoint" ? added(addJoint(s, j.take())) : done(replaceJoint(s, j.value()));
    }
    if (op == "addConnection" || op == "replaceConnection") {
        auto c = connectionFromJson(item);
        if (!c)
            return R::failure(c.message());
        return op == "addConnection" ? added(addConnection(s, c.take())) : done(replaceConnection(s, c.value()));
    }
    if (op == "addMechanism") {
        auto m = mechanismFromJson(item);
        return m ? added(addMechanism(s, m.take())) : R::failure(m.message());
    }
    if (op == "addSensor") {
        auto x = sensorFromJson(item);
        return x ? added(addSensor(s, x.take())) : R::failure(x.message());
    }
    if (op == "addConstraint") {
        auto c = constraintFromJson(item);
        return c ? added(addConstraint(s, c.take())) : R::failure(c.message());
    }
    if (op == "addAllowance")
        return done(addAllowance(s, {item.value("a", std::string()), item.value("b", std::string()), item.value("reason", std::string())}));
    if (op == "setEnvelope") {
        if (item.is_null() || item.empty())
            return done(setEnvelope(s, std::nullopt));
        return done(setEnvelope(s, Envelope{vec(item.value("lower", json())), vec(item.value("upper", json()))}));
    }
    if (op == "remove")
        return done(removeItem(s, edit.value("id", std::string())));
    return R::failure("unknown edit \"" + op + "\" (see the catalog)");
}

Result<Structure> configureProgrammable(const Structure& structure, const json& request)
{
    using R = Result<Structure>;
    Structure s = structure;
    const std::string op = request.value("operation", std::string());
    auto done = [&](Status st) -> R {
        if (!st)
            return R::failure(st.message());
        return s;
    };
    if (op == "save")
        return done(saveConfiguration(s, request.value("id", std::string()), request.value("name", std::string()), request.value("intent", std::string())));
    if (op == "define") {
        auto st = stateFromJson(request.value("state", json::object()));
        if (!st)
            return R::failure(st.message());
        return done(defineConfiguration(s, {request.value("id", std::string()), request.value("name", std::string()), request.value("intent", std::string()),
                                            st.take(), 0}));
    }
    if (op == "remove")
        return done(removeConfiguration(s, request.value("id", std::string())));
    if (op == "restore")
        return done(restoreConfiguration(s, request.value("id", std::string())));
    if (op == "setState") {
        auto st = stateFromJson(request.value("state", json::object()));
        if (!st)
            return R::failure(st.message());
        return done(setCurrentState(s, st.value()));
    }
    return R::failure("unknown state change \"" + op + "\" (see the catalog)");
}

Result<std::pair<Structure, json>> performProgrammable(const Structure& structure, const json& request)
{
    using R = Result<std::pair<Structure, json>>;
    Structure s = structure;
    const std::string from = request.value("from", s.currentConfiguration), to = request.value("to", std::string());
    auto plan = planTransition(s, from, to);
    if (!plan)
        return R::failure(plan.message());
    auto t = simulateTransition(s, plan.value());
    if (!t)
        return R::failure(t.message());
    if (Status st = performTransition(s, t.value(), request.value("cause", std::string("automation"))); !st)
        return R::failure(st.message());
    return std::make_pair(std::move(s), t.value().toJson(false));
}

}  // namespace resonant::coupling
